// Listens to the synthesizer with numbers: loudness, purity, clicks, polyphony, headroom.

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <memory>
#include <vector>

#include "check.h"
#include "secrets.h"
#include "sim.h"
#include "sound_score.h"
#include "synth_engine.h"
#include "world_internal.h"

namespace {

constexpr double FS = SynthEngine::SAMPLE_RATE;
constexpr int CENTER = SynthEngine::PWM_CENTER;

struct Event {
    double atMs = 0.0;
    SoundEffect effect = SoundEffect::None;
    float pitch = 1.0f;
    uint8_t timbre = 0;
    bool fromFriend = false;
    Tone tone{}; // instead of an effect
};

// A melody note the way the music screen plays it.
Event note(double atMs, uint8_t degree, uint8_t timbre = 0, uint8_t eighths = 2, Harmony h = Harmony::C) {
    const PartNote p = world::melodyNote(SongNote{degree, eighths, 0, false}, h);
    Event e;
    e.atMs = atMs;
    e.tone = Tone{p.v.root, p.v.mid, p.v.top, p.level, p.durMs, 0, timbre, true};
    return e;
}
// What a console has played, from `fromMs` of its clock on.
std::vector<Event> performance(const Console &c, uint32_t fromMs) {
    std::vector<Event> events;
    for (const Heard &h : c.notes) {
        Event e;
        e.atMs = static_cast<double>(h.atMs - fromMs);
        e.tone = h.tone;
        e.tone.delayMs = 0;
        events.push_back(e);
    }
    std::stable_sort(events.begin(), events.end(), [](const Event &a, const Event &b) { return a.atMs < b.atMs; });
    return events;
}

struct Take {
    std::vector<double> pwm; // around zero
    std::vector<double> i2s;
    int dutyMin = CENTER, dutyMax = CENTER;
    SynthEngine::Stats stats;
    double ms() const { return static_cast<double>(pwm.size()) * 1000.0 / FS; }
};

Take record(std::vector<Event> events, uint8_t volume = 0, double maxMs = 12000.0) {
    CHECK(SynthEngine::init());
    auto engine = std::make_unique<SynthEngine>();
    engine->setVolumeMode(volume);
    Take take;
    size_t next = 0;
    int16_t mono[SynthEngine::BLOCK];
    uint16_t duty[SynthEngine::BLOCK];
    while (take.ms() < maxMs) {
        while (next < events.size() && events[next].atMs <= take.ms()) {
            const Event &e = events[next++];
            if (e.tone.root != 0) {
                engine->playTone(e.tone);
            } else {
                engine->play(e.effect, e.pitch, e.timbre, e.fromFriend);
            }
        }
        if (engine->idle() && next >= events.size()) {
            break;
        }
        engine->render(mono, duty);
        for (size_t i = 0; i < SynthEngine::BLOCK; ++i) {
            take.pwm.push_back(static_cast<double>(duty[i]) - CENTER);
            take.i2s.push_back(mono[i]);
            take.dutyMin = std::min<int>(take.dutyMin, duty[i]);
            take.dutyMax = std::max<int>(take.dutyMax, duty[i]);
        }
    }
    take.stats = engine->stats();
    return take;
}

size_t at(double ms) { return static_cast<size_t>(ms * FS / 1000.0); }

double rms(const std::vector<double> &x, double fromMs, double toMs) {
    double sq = 0.0;
    const size_t a = at(fromMs), b = std::min(x.size(), at(toMs));
    for (size_t i = a; i < b; ++i) sq += x[i] * x[i];
    return b > a ? std::sqrt(sq / static_cast<double>(b - a)) : 0.0;
}

double db(double ratio) { return 20.0 * std::log10(std::max(ratio, 1e-9)); }

double midiHz(int note) { return 440.0 * std::pow(2.0, (note - 69) / 12.0); }

// Power spectrum of a Hann window of n samples.
std::vector<double> spectrum(const std::vector<double> &x, size_t start, size_t n) {
    std::vector<double> w(n), p(n / 2 + 1);
    double mean = 0.0;
    for (size_t i = 0; i < n; ++i) mean += x[start + i];
    mean /= static_cast<double>(n);
    for (size_t i = 0; i < n; ++i) w[i] = (x[start + i] - mean) * (0.5 - 0.5 * std::cos(2.0 * M_PI * i / (n - 1)));
    for (size_t k = 0; k <= n / 2; ++k) {
        const double c = 2.0 * std::cos(2.0 * M_PI * k / n);
        double s1 = 0.0, s2 = 0.0; // Goertzel
        for (size_t i = 0; i < n; ++i) {
            const double s0 = w[i] + c * s1 - s2;
            s2 = s1;
            s1 = s0;
        }
        p[k] = s1 * s1 + s2 * s2 - c * s1 * s2;
    }
    return p;
}

// Share of the energy on partials 1..4 of the notes. Clipping, intermodulation and aliasing land elsewhere.
double purity(const std::vector<double> &p, size_t n, const std::vector<int> &notes) {
    double total = 0.0, on = 0.0;
    std::vector<char> mask(p.size(), 0);
    for (int note : notes) {
        for (int h = 1; h <= 4; ++h) {
            const long c = std::lround(midiHz(note) * h / FS * n);
            for (long b = c - 4; b <= c + 4; ++b) {
                if (b >= 0 && b < static_cast<long>(p.size())) mask[b] = 1;
            }
        }
    }
    for (size_t k = 3; k < p.size(); ++k) {
        total += p[k];
        if (mask[k]) on += p[k];
    }
    return total > 0.0 ? on / total : 1.0;
}

// Loud where it must not be: cut-off voices, steps in gain or phase would all splash energy above 10 kHz.
double splash(const Take &t, double fromMs) {
    const auto p = spectrum(t.pwm, at(fromMs), 16384);
    double low = 0.0, high = 0.0;
    for (size_t k = 3; k < p.size(); ++k) (k * FS / 16384 > 10000.0 ? high : low) += p[k];
    return high / low;
}
double limited(const Take &t) { return double(t.stats.limitedFrames) / t.stats.frames; }

void scores_are_playable_music() {
    for (int fx = 1; fx < static_cast<int>(SoundEffect::Count); ++fx) {
        const Score &s = scoreFor(static_cast<SoundEffect>(fx));
        CHECK(s.count > 0);
        for (uint8_t i = 0; i < s.count; ++i) {
            const ScoreNote &n = s.notes[i];
            CHECK(i == 0 || n.atMs >= s.notes[i - 1].atMs);
            CHECK(n.level > 0 && n.level <= 100);
            CHECK(n.durMs >= 40);
            for (int note : {int(n.root), int(n.mid), int(n.top)}) {
                // Below D4 the coil rattles, above E6 the tiny speaker shrieks.
                CHECK(note == 0 || (note >= 62 && note <= 88));
                CHECK(note == 0 || n.bend >= 0 || note + n.bend >= 59);
            }
        }
        CHECK(s.layer != Score::Song); // songs are played note by note
    }
}

void every_secret_has_its_own_tune() {
    for (uint8_t a = 1; a <= SECRET_COUNT; ++a) {
        const SecretInfo &ia = secretInfo(static_cast<SecretId>(a));
        const Score &sa = scoreFor(ia.sfx);
        CHECK(sa.count >= 3);
        CHECK_EQ(sa.layer, Score::Tune);
        const ScoreNote &last = sa.notes[sa.count - 1];
        CHECK(last.atMs < ia.showMs);
        for (uint8_t b = static_cast<uint8_t>(a + 1); b <= SECRET_COUNT; ++b) {
            CHECK(ia.sfx != secretInfo(static_cast<SecretId>(b)).sfx);
        }
    }
}

void every_effect_is_clean_at_every_volume() {
    for (int fx = 1; fx < static_cast<int>(SoundEffect::Count); ++fx) {
        for (uint8_t volume : {0, 1, 3}) {
            const Take t = record({{0, static_cast<SoundEffect>(fx), 1.0f, static_cast<uint8_t>(fx & 3)}}, volume);
            CHECK(t.ms() > 60.0 && t.ms() < 6500.0);
            CHECK(std::fabs(t.pwm.front()) <= 2.0 && std::fabs(t.pwm.back()) <= 2.0); // no DC step, no click
            CHECK(std::fabs(t.i2s.back()) <= 20.0);
            CHECK(t.dutyMin >= 80 && t.dutyMax <= 1968);
            const bool ok = limited(t) < (volume == 3 ? 0.20 : 0.10); // the soft knee, nothing is ever clipped
            if (!ok) std::printf("  effect %d volume %u: %.3f of the frames limited\n", fx, volume, limited(t));
            CHECK(ok);
        }
    }
}

// Three consoles on a table must be equally loud, whatever their instruments are: both the moment of the
// pluck and the ringing after it count.
void notes_are_pure_and_equally_loud() {
    double pluck[4] = {}, ring[4] = {};
    double worst = 1.0;
    for (uint8_t timbre = 0; timbre < 4; ++timbre) {
        for (uint8_t degree = 1; degree <= DEGREE_MAX; ++degree) {
            const Take t = record({note(0, degree, timbre)});
            const Voicing v = melodyVoicing(degree, Harmony::C);
            std::vector<int> notes;
            for (int n : {int(v.root), int(v.mid), int(v.top)}) {
                if (n) notes.push_back(n);
            }
            worst = std::min(worst, purity(spectrum(t.pwm, 2000, 4096), 4096, notes));
            pluck[timbre] += std::pow(rms(t.pwm, 0, 270), 2) / DEGREE_MAX;
            ring[timbre] += std::pow(rms(t.pwm, 0, 700), 2) / DEGREE_MAX;
        }
        pluck[timbre] = std::sqrt(pluck[timbre]);
        ring[timbre] = std::sqrt(ring[timbre]);
    }
    const auto spreadDb = [](const double *x) { return db(*std::max_element(x, x + 4) / *std::min_element(x, x + 4)); };
    std::printf("  rms kalimba %.0f piano %.0f harp %.0f celesta %.0f, spread %.2f dB, with the ringing %.2f dB, worst purity %.4f\n",
                pluck[0], pluck[1], pluck[2], pluck[3], spreadDb(pluck), spreadDb(ring), worst);
    CHECK(spreadDb(pluck) < 0.8);
    CHECK(spreadDb(ring) < 0.8);
    CHECK(worst > 0.98);
    CHECK(pluck[0] > 420.0); // the first version of this engine measured 300, and was too quiet
}

void notes_ring_into_each_other() {
    // Do, and Sol 250 ms later: the Do must still be there underneath (it used to be cut off).
    const Take t = record({note(0, 1), note(250, 5)});
    const auto p = spectrum(t.pwm, at(330), 8192);
    auto power = [&](int n) {
        double s = 0.0;
        const long c = std::lround(midiHz(n) / FS * 8192);
        for (long b = c - 2; b <= c + 2; ++b) s += p[b];
        return s;
    };
    CHECK(power(72) > 0.02 * power(79)); // the Do itself
    CHECK(power(79) > power(72));        // and the new melody note leads
    CHECK(record({note(0, 1)}).ms() > 800.0);
}

// Notes are ordered a little ahead of time, so that a band is not at the mercy of the 20 ms frames.
void notes_sound_when_they_are_due() {
    CHECK(SynthEngine::init());
    for (uint32_t due : {0U, 40U, 3000U, 3125U}) { // frames: 0, 1, 77 and 80 ms
        auto engine = std::make_unique<SynthEngine>();
        engine->playTone(note(0, 5).tone, due);
        CHECK(!engine->idle());
        int16_t mono[SynthEngine::BLOCK];
        uint16_t duty[SynthEngine::BLOCK];
        uint32_t frames = 0;
        for (bool silent = true; silent && frames < 8000; frames += SynthEngine::BLOCK) {
            engine->render(mono, duty);
            for (int16_t s : mono) silent &= s == 0;
        }
        CHECK(frames >= due && frames <= due + 3 * SynthEngine::BLOCK); // 2.5 ms
    }
}

void crowds_stay_as_loud_as_one() {
    const double one = rms(record({note(0, 5)}).pwm, 0, 300);
    // Three children hammering, a secret tune underneath, menu clicks on top.
    Event firework;
    firework.effect = SoundEffect::SecretFireworks;
    std::vector<Event> crowd{firework};
    for (int i = 0; i < 40; ++i) {
        const double t = 60.0 * i;
        crowd.push_back(note(t, static_cast<uint8_t>(1 + (i * 3) % 7), 0));
        crowd.push_back(note(t + 20, static_cast<uint8_t>(1 + (i * 5) % 7), 2));
        crowd.push_back(note(t + 40, static_cast<uint8_t>(1 + i % 7), 3));
        if (i % 3 == 0) {
            Event click;
            click.atMs = t + 50;
            click.effect = SoundEffect::UiMove;
            crowd.push_back(click);
        }
    }
    for (uint8_t volume : {0, 1, 3}) {
        const Take t = record(crowd, volume);
        std::printf("  volume %u: %u voices, limited %.3f, splash %.1f dB, stolen %u\n", volume, t.stats.maxVoices, limited(t),
                    10.0 * std::log10(splash(t, 800)), t.stats.stolenLoud);
        CHECK(limited(t) < (volume == 3 ? 0.16 : 0.08));
        CHECK(t.stats.maxVoices <= SynthEngine::MAX_VOICES);
        CHECK(t.dutyMin >= 80 && t.dutyMax <= 1968);
        CHECK(splash(t, 800) < 2e-4);
        if (volume == 0) {
            const double together = db(rms(t.pwm, 200, 2300) / one);
            std::printf("  crowd against a single note: %+.1f dB\n", together);
            CHECK(together > -3.5 && together < 1.5);
        }
    }
}

// Real performances, straight from the game: melody, music box and the bells of an impatient child.
void whole_songs_are_clean() {
    for (uint8_t song = 0; song < SONG_COUNT; ++song) {
        for (uint32_t gap : {600U, 200U}) { // along with the beat; like mad
            Console c = Console::adopted();
            c.w.dockIdx = 1;
            c.tap(Btn::A);
            c.w.songIdx = song;
            c.notes.clear();
            const uint32_t from = c.now;
            for (uint32_t t = 0; t < 12000; t += gap) c.tap(Btn::A, gap - 80);
            const Take t = record(performance(c, from));
            const double splashDb = 10.0 * std::log10(splash(t, 5000));
            std::printf("  song %u every %u ms: rms %.0f, %u voices, limited %.4f, splash %.1f dB\n", song, gap, rms(t.pwm, 0, 11000),
                        t.stats.maxVoices, limited(t), splashDb);
            CHECK(limited(t) < 0.10);
            CHECK(splashDb < -37.0);
            CHECK_EQ(t.stats.stolenLoud, 0);
            CHECK(t.dutyMin >= 80 && t.dutyMax <= 1968);
        }
    }
}

// Three consoles play a song: the melody is always the loudest of them, and nobody is hardly heard.
void a_band_is_balanced() {
    Table table;
    for (uint32_t i = 0; i < 3; ++i) {
        table.sit(0x111111 * (i + 1), 11 * (i + 1), i * 1300);
    }
    table.meet();
    for (auto &s : table.seats) {
        s->w.dockIdx = 1;
        s->down(Btn::A);
    }
    table.step();
    for (auto &s : table.seats) s->release(Btn::A);
    table.run(4000);
    for (auto &s : table.seats) s->notes.clear();
    const uint32_t from = table.seats[0]->now;
    for (int i = 0; i < 48; ++i) table.tap(*table.seats[2], Btn::A, 520);
    double level[3] = {};
    std::vector<double> together;
    for (int k = 0; k < 3; ++k) {
        CHECK(!table.seats[k]->notes.empty());
        const Take t = record(performance(*table.seats[k], from), 0, 28000);
        CHECK(limited(t) < 0.10);
        CHECK_EQ(t.stats.stolenLoud, 0);
        level[k] = rms(t.pwm, 1000, 27000);
    }
    std::printf("  over a whole song: %.0f, %.0f and %.0f\n", level[0], level[1], level[2]);
    for (double l : level) CHECK(std::fabs(db(l / level[0])) < 2.5);
}

void menu_clicks_do_not_stop_a_tune() {
    const Take tune = record({{0, SoundEffect::SecretTiger}});
    const Take both = record({{0, SoundEffect::SecretTiger}, {500, SoundEffect::UiMove}, {900, SoundEffect::UiConfirm}});
    CHECK(both.ms() >= tune.ms() - 1.0);
    CHECK(rms(both.pwm, 1800, 2400) > 0.9 * rms(tune.pwm, 1800, 2400));
    // A second tune takes over from the first.
    const Take takeover = record({{0, SoundEffect::SecretSnow}, {500, SoundEffect::UiMove}, {600, SoundEffect::SecretWhale}});
    CHECK(takeover.ms() < 600.0 + record({{0, SoundEffect::SecretWhale}}).ms() + 5.0);
}

void friends_do_not_interrupt_us() {
    std::vector<Event> talk{note(0, 1), note(10, 3, 2)};
    talk.push_back(Event{20, SoundEffect::PetHappyCoo, 1.0f, 0, false, {}});
    talk.push_back(Event{30, SoundEffect::PetHappyCoo, 1.1f, 1, true, {}});
    CHECK(record(talk).stats.maxVoices >= 4);
}

void volume_steps_are_steps() {
    const double soft = rms(record({note(0, 5)}, 1).pwm, 0, 300);
    const double standard = rms(record({note(0, 5)}, 0).pwm, 0, 300);
    const double loud = rms(record({note(0, 5)}, 3).pwm, 0, 300);
    std::printf("  soft %.1f dB, loud %+.1f dB\n", db(soft / standard), db(loud / standard));
    CHECK(db(soft / standard) < -8.0);
    CHECK(db(loud / standard) > 1.0);
    CHECK(rms(record({note(0, 5)}, 2).pwm, 0, 300) == 0.0);
}

} // namespace

int main() {
    RUN(scores_are_playable_music);
    RUN(every_secret_has_its_own_tune);
    RUN(every_effect_is_clean_at_every_volume);
    RUN(notes_are_pure_and_equally_loud);
    RUN(notes_ring_into_each_other);
    RUN(notes_sound_when_they_are_due);
    RUN(crowds_stay_as_loud_as_one);
    RUN(whole_songs_are_clean);
    RUN(a_band_is_balanced);
    RUN(menu_clicks_do_not_stop_a_tune);
    RUN(friends_do_not_interrupt_us);
    RUN(volume_steps_are_steps);
    return finish();
}
