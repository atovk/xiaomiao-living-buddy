// Listens to the synthesizer with numbers: loudness, purity, clicks, polyphony, headroom.

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <memory>
#include <vector>

#include "check.h"
#include "secrets.h"
#include "sound_score.h"
#include "synth_engine.h"

namespace {

constexpr double FS = SynthEngine::SAMPLE_RATE;
constexpr int CENTER = SynthEngine::PWM_CENTER;

struct Event {
    double atMs;
    SoundEffect effect;
    float pitch = 1.0f;
    uint8_t timbre = 0;
    bool fromFriend = false;
};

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
            engine->play(e.effect, e.pitch, e.timbre, e.fromFriend);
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

const SoundEffect NOTES[] = {
    SoundEffect::NoteDo, SoundEffect::NoteRe, SoundEffect::NoteMi, SoundEffect::NoteFa,
    SoundEffect::NoteSol, SoundEffect::NoteLa, SoundEffect::NoteHighDo,
};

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
        if (s.layer == Score::Note) {
            CHECK_EQ(s.count, 1);
            CHECK_EQ(s.notes[0].atMs, 0);
        }
    }
    // Whatever children play together is in C major.
    for (SoundEffect fx : NOTES) {
        const ScoreNote &n = scoreFor(fx).notes[0];
        for (int note : {int(n.root), int(n.mid), int(n.top)}) {
            const int pc = note % 12;
            CHECK(pc == 0 || pc == 2 || pc == 4 || pc == 5 || pc == 7 || pc == 9 || pc == 11);
        }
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
            const double limited = double(t.stats.limitedFrames) / t.stats.frames;
            const bool ok = limited < (volume == 3 ? 0.10 : 0.05);
            if (!ok) std::printf("  effect %d volume %u: %.3f of the frames limited\n", fx, volume, limited);
            CHECK(ok);
        }
    }
}

void notes_are_pure_and_equally_loud() {
    double perTimbre[4] = {};
    double worst = 1.0;
    for (uint8_t timbre = 0; timbre < 4; ++timbre) {
        double sum = 0.0;
        for (SoundEffect fx : NOTES) {
            const Take t = record({{0, fx, 1.0f, timbre}});
            const ScoreNote &n = scoreFor(fx).notes[0];
            worst = std::min(worst, purity(spectrum(t.pwm, 2000, 4096), 4096, {n.root, n.mid, n.top}));
            const double level = rms(t.pwm, 0, 270);
            sum += level * level;
        }
        perTimbre[timbre] = std::sqrt(sum / 7.0);
    }
    const double mean = (perTimbre[0] + perTimbre[1] + perTimbre[2] + perTimbre[3]) / 4.0;
    std::printf("  rms kalimba %.1f piano %.1f harp %.1f celesta %.1f, worst purity %.4f\n", perTimbre[0], perTimbre[1],
                perTimbre[2], perTimbre[3], worst);
    for (double level : perTimbre) CHECK(std::fabs(db(level / mean)) < 0.35);
    CHECK(worst > 0.985);
    // The monophonic engine before this one measured 285: neither quieter nor noticeably louder.
    CHECK(mean > 270.0 && mean < 340.0);
}

void notes_ring_into_each_other() {
    // Do, and Sol 250 ms later: the Do must still be there underneath (it used to be cut off).
    const Take t = record({{0, SoundEffect::NoteDo}, {250, SoundEffect::NoteSol}});
    const auto p = spectrum(t.pwm, at(330), 8192);
    auto power = [&](int note) {
        double s = 0.0;
        const long c = std::lround(midiHz(note) / FS * 8192);
        for (long b = c - 2; b <= c + 2; ++b) s += p[b];
        return s;
    };
    CHECK(power(64) > 0.02 * power(67)); // E4 is only in the Do chord
    CHECK(power(79) > power(64));        // and the new melody note leads
    CHECK(record({{0, SoundEffect::NoteDo}}).ms() > 800.0);
}

void crowds_stay_as_loud_as_one() {
    const double one = rms(record({{0, SoundEffect::NoteSol}}).pwm, 0, 300);
    // Three children hammering, a secret tune underneath, menu clicks on top.
    std::vector<Event> crowd{{0, SoundEffect::SecretFireworks}};
    for (int i = 0; i < 40; ++i) {
        const double t = 60.0 * i;
        crowd.push_back({t, NOTES[(i * 3) % 7], 1.0f, 0, false});
        crowd.push_back({t + 20, NOTES[(i * 5) % 7], 1.0f, 2, true});
        crowd.push_back({t + 40, i % 3 ? NOTES[i % 7] : SoundEffect::UiMove, 1.0f, 3, i % 3 != 0});
    }
    for (uint8_t volume : {0, 1, 3}) {
        const Take t = record(crowd, volume);
        const double limited = double(t.stats.limitedFrames) / t.stats.frames;
        CHECK(limited < (volume == 3 ? 0.12 : 0.06));
        CHECK(t.stats.maxVoices <= SynthEngine::MAX_VOICES);
        CHECK(t.dutyMin >= 80 && t.dutyMax <= 1968);
        // Cut-off voices, steps in gain or phase would all splash energy above 10 kHz.
        const auto p = spectrum(t.pwm, at(800), 16384);
        double low = 0.0, high = 0.0;
        for (size_t k = 3; k < p.size(); ++k) (k * FS / 16384 > 10000.0 ? high : low) += p[k];
        std::printf("  volume %u: %u voices, limited %.3f, splash %.1f dB, stolen %u\n", volume, t.stats.maxVoices, limited,
                    10.0 * std::log10(high / low), t.stats.stolenLoud);
        CHECK(high / low < 2e-4);
        if (volume == 0) {
            const double together = db(rms(t.pwm, 200, 2300) / one);
            std::printf("  crowd against a single note: %+.1f dB\n", together);
            CHECK(together > -2.0 && together < 1.5);
        }
    }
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
    const Take t = record({{0, SoundEffect::NoteDo}, {10, SoundEffect::NoteMi, 1.0f, 2, true}, {20, SoundEffect::PetHappyCoo},
                           {30, SoundEffect::PetHappyCoo, 1.1f, 1, true}});
    CHECK(t.stats.maxVoices >= 4);
    // The echo is softer than the note itself.
    const double own = rms(record({{0, SoundEffect::NoteMi}}).pwm, 0, 300);
    const double echo = rms(record({{0, SoundEffect::NoteMi, 1.0f, 0, true}}).pwm, 0, 300);
    CHECK(db(echo / own) < -2.0 && db(echo / own) > -6.0);
}

void volume_steps_are_steps() {
    const double soft = rms(record({{0, SoundEffect::NoteSol}}, 1).pwm, 0, 300);
    const double standard = rms(record({{0, SoundEffect::NoteSol}}, 0).pwm, 0, 300);
    const double loud = rms(record({{0, SoundEffect::NoteSol}}, 3).pwm, 0, 300);
    std::printf("  soft %.1f dB, loud %+.1f dB\n", db(soft / standard), db(loud / standard));
    CHECK(db(soft / standard) < -8.0);
    CHECK(db(loud / standard) > 1.0);
    CHECK(rms(record({{0, SoundEffect::NoteSol}}, 2).pwm, 0, 300) == 0.0);
}

} // namespace

int main() {
    RUN(scores_are_playable_music);
    RUN(every_secret_has_its_own_tune);
    RUN(every_effect_is_clean_at_every_volume);
    RUN(notes_are_pure_and_equally_loud);
    RUN(notes_ring_into_each_other);
    RUN(crowds_stay_as_loud_as_one);
    RUN(menu_clicks_do_not_stop_a_tune);
    RUN(friends_do_not_interrupt_us);
    RUN(volume_steps_are_steps);
    return finish();
}
