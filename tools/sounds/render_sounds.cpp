// Writes every sound of the console as a WAV file, exactly as the speaker gets it, and a few songs played by
// the real game: buttons in, sound out.
// usage: render_sounds <out-dir>        (build and run it with tools/preview.py)

#include <algorithm>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

#include "sim.h"
#include "sound_score.h"
#include "synth_engine.h"

namespace {

// In SoundEffect order.
const char *const NAMES[] = {
    "none", "ui_move", "ui_confirm", "ui_cancel", "egg_heartbeat", "egg_crack", "hatch", "happy_coo", "curious", "munch_1", "munch_2",
    "munch_3", "munch_4", "munch_5", "belly_full", "peek_hide", "peek_pop", "yawn", "dizzy", "purr", "evolve", "maraca",
    "friend_hello", "gift_roll", "secret_01_tiger", "secret_02_lamb", "secret_03_meteor", "secret_04_firefly", "secret_05_shades",
    "secret_06_supernova", "secret_07_snow", "secret_08_mole", "secret_09_peek", "secret_10_whale", "secret_11_golden",
    "secret_12_fireworks",
};
static_assert(sizeof(NAMES) / sizeof(NAMES[0]) == static_cast<size_t>(SoundEffect::Count), "one name per effect");
const char *const INSTRUMENTS[] = {"kalimba", "piano", "harp", "celesta"};
const char *const SONGS[] = {"twinkle", "ode_to_joy", "little_lamb", "jasmine", "two_tigers"};
static_assert(sizeof(SONGS) / sizeof(SONGS[0]) == SONG_COUNT, "one name per song");

// Samples of one speaker around zero, from a list of tones or a single effect.
using Audio = std::vector<int>;

void renderBlock(SynthEngine &engine, Audio &out) {
    int16_t mono[SynthEngine::BLOCK];
    uint16_t duty[SynthEngine::BLOCK];
    engine.render(mono, duty);
    for (uint16_t d : duty) out.push_back(static_cast<int>(d) - SynthEngine::PWM_CENTER);
}

Audio effectAlone(SoundEffect effect) {
    auto engine = std::make_unique<SynthEngine>();
    Audio out;
    for (engine->play(effect, 1.0f, 0); !engine->idle();) renderBlock(*engine, out);
    return out;
}

Audio speakerOf(const Console &c, uint32_t fromMs) {
    std::vector<Heard> notes = c.notes;
    std::stable_sort(notes.begin(), notes.end(), [](const Heard &a, const Heard &b) { return a.atMs < b.atMs; });
    auto engine = std::make_unique<SynthEngine>();
    Audio out;
    size_t next = 0;
    while (next < notes.size() || !engine->idle()) {
        while (next < notes.size() && (notes[next].atMs - fromMs) * 39.0625 <= static_cast<double>(out.size())) {
            engine->playTone(notes[next++].tone);
        }
        renderBlock(*engine, out);
    }
    return out;
}

void put(std::vector<uint8_t> &b, uint32_t v, int bytes) {
    for (int i = 0; i < bytes; ++i) b.push_back(static_cast<uint8_t>(v >> (8 * i)));
}

// Several speakers on one table just add up.
bool writeWav(const std::string &path, const std::vector<Audio> &speakers) {
    size_t frames = 0;
    for (const Audio &a : speakers) frames = std::max(frames, a.size());
    const int gain = speakers.size() > 1 ? 13 : 30;
    std::vector<uint8_t> wav{'R', 'I', 'F', 'F'};
    const uint32_t bytes = static_cast<uint32_t>(frames * 2U);
    put(wav, 36U + bytes, 4);
    for (char c : std::string("WAVEfmt ")) wav.push_back(static_cast<uint8_t>(c));
    put(wav, 16, 4);
    put(wav, 1, 2);
    put(wav, 1, 2);
    put(wav, 39062, 4);
    put(wav, 39062 * 2, 4);
    put(wav, 2, 2);
    put(wav, 16, 2);
    for (char c : std::string("data")) wav.push_back(static_cast<uint8_t>(c));
    put(wav, bytes, 4);
    for (size_t i = 0; i < frames; ++i) {
        int sum = 0;
        for (const Audio &a : speakers) sum += i < a.size() ? a[i] : 0;
        put(wav, static_cast<uint16_t>(std::clamp(sum * gain, -32767, 32767)), 2);
    }
    FILE *f = std::fopen(path.c_str(), "wb");
    if (f == nullptr) return false;
    const bool ok = std::fwrite(wav.data(), 1, wav.size(), f) == wav.size();
    return std::fclose(f) == 0 && ok;
}

constexpr uint8_t DOCK_OF_MUSIC = 1;

// One child, one song, pressing A every `gapMs`.
Audio soloSong(uint8_t song, uint8_t timbre, uint32_t gapMs, uint32_t durationMs) {
    Console c = Console::adopted();
    while (buddyChordTimbre(c.save.dna) != timbre) c.save.dna = generateBuddyDna(packBuddyDna(c.save.dna) * 31U + 7U);
    c.w.bandInviteUntilMs = c.now + 1000;
    c.w.bandInviteSong = song;
    c.w.dockIdx = DOCK_OF_MUSIC;
    c.tap(Btn::A);
    c.notes.clear();
    const uint32_t from = c.now;
    for (uint32_t t = 0; t < durationMs; t += gapMs) c.tap(Btn::A, gapMs - 80U);
    return speakerOf(c, from);
}

// Three consoles on a table, one child presses.
std::vector<Audio> band(uint8_t song) {
    Table table;
    for (uint32_t i = 0; i < 3; ++i) table.sit(0x111111U * (i + 1U), 11U * (i + 1U), i * 1300U);
    table.meet();
    for (auto &s : table.seats) {
        s->w.dockIdx = DOCK_OF_MUSIC;
        s->w.bandInviteUntilMs = s->now + 1000;
        s->w.bandInviteSong = song;
        s->down(Btn::A);
    }
    table.step();
    for (auto &s : table.seats) s->release(Btn::A);
    table.run(4000);
    for (auto &s : table.seats) s->notes.clear();
    const uint32_t from = table.seats[0]->now;
    for (uint32_t t = 0; t + 2400U < bandSongEnd(song) * EIGHTH_MS; t += 600U) table.tap(*table.seats[0], Btn::A, 520);
    table.run(4000);
    std::vector<Audio> speakers;
    for (auto &s : table.seats) speakers.push_back(speakerOf(*s, from));
    return speakers;
}

} // namespace

int main(int argc, char **argv) {
    if (argc != 2 || !SynthEngine::init()) {
        std::fprintf(stderr, "usage: render_sounds <out-dir>\n");
        return 2;
    }
    const std::string dir = std::string(argv[1]) + "/";
    bool ok = true;
    for (int fx = 1; fx < static_cast<int>(SoundEffect::Count); ++fx) {
        ok &= writeWav(dir + NAMES[fx] + ".wav", {effectAlone(static_cast<SoundEffect>(fx))});
    }
    for (uint8_t t = 0; t < 4; ++t) {
        ok &= writeWav(dir + "song_twinkle_" + INSTRUMENTS[t] + ".wav", {soloSong(0, t, 600, 9600)});
    }
    ok &= writeWav(dir + "song_twinkle_pressed_like_mad.wav", {soloSong(0, 0, 200, 9600)});
    for (uint8_t s = 0; s < SONG_COUNT; ++s) {
        ok &= writeWav(dir + "song_" + SONGS[s] + "_alone.wav", {soloSong(s, static_cast<uint8_t>(s % 4U), 600, songEighths(s) * EIGHTH_MS)});
        ok &= writeWav(dir + "song_" + SONGS[s] + "_band_of_three.wav", band(s));
    }
    return ok ? 0 : 1;
}
