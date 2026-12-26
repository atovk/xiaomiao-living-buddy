// Writes every sound of the console as a WAV file, exactly as the speaker gets it.
// usage: render_sounds <out-dir>        (build and run it with tools/preview.sh)

#include <cstdio>
#include <memory>
#include <string>
#include <vector>

#include "sound_score.h"
#include "synth_engine.h"

namespace {

struct Event {
    uint32_t atMs;
    SoundEffect effect;
    uint8_t timbre;
    bool fromFriend;
};

// In SoundEffect order.
const char *const NAMES[] = {
    "none", "ui_move", "ui_confirm", "ui_cancel", "egg_heartbeat", "egg_crack", "hatch", "happy_coo", "curious", "munch_1", "munch_2",
    "munch_3", "munch_4", "munch_5", "belly_full", "peek_hide", "peek_pop", "yawn", "dizzy", "purr", "evolve", "maraca",
    "friend_hello", "gift_roll", "note_do", "note_re", "note_mi", "note_fa", "note_sol", "note_la", "note_high_do", "note_do_hold",
    "note_re_hold", "note_mi_hold", "note_sol_hold", "secret_01_tiger", "secret_02_lamb", "secret_03_meteor", "secret_04_firefly",
    "secret_05_shades", "secret_06_supernova", "secret_07_snow", "secret_08_mole", "secret_09_peek", "secret_10_whale",
    "secret_11_golden", "secret_12_fireworks",
};
static_assert(sizeof(NAMES) / sizeof(NAMES[0]) == static_cast<size_t>(SoundEffect::Count), "one name per effect");

void put(std::vector<uint8_t> &b, uint32_t v, int bytes) {
    for (int i = 0; i < bytes; ++i) b.push_back(static_cast<uint8_t>(v >> (8 * i)));
}

bool writeWav(const std::string &path, const std::vector<Event> &events) {
    auto engine = std::make_unique<SynthEngine>();
    std::vector<uint8_t> pcm;
    int16_t mono[SynthEngine::BLOCK];
    uint16_t duty[SynthEngine::BLOCK];
    size_t next = 0, frames = 0;
    while (next < events.size() || !engine->idle()) {
        while (next < events.size() && events[next].atMs * 39.0625 <= static_cast<double>(frames)) {
            const Event &e = events[next++];
            engine->play(e.effect, 1.0f, e.timbre, e.fromFriend);
        }
        engine->render(mono, duty);
        for (uint16_t d : duty) {
            put(pcm, static_cast<uint16_t>((static_cast<int>(d) - SynthEngine::PWM_CENTER) * 30), 2);
        }
        frames += SynthEngine::BLOCK;
    }
    std::vector<uint8_t> wav{'R', 'I', 'F', 'F'};
    put(wav, static_cast<uint32_t>(36 + pcm.size()), 4);
    for (char c : std::string("WAVEfmt ")) wav.push_back(static_cast<uint8_t>(c));
    put(wav, 16, 4);
    put(wav, 1, 2);
    put(wav, 1, 2);
    put(wav, 39062, 4);
    put(wav, 39062 * 2, 4);
    put(wav, 2, 2);
    put(wav, 16, 2);
    for (char c : std::string("data")) wav.push_back(static_cast<uint8_t>(c));
    put(wav, static_cast<uint32_t>(pcm.size()), 4);
    wav.insert(wav.end(), pcm.begin(), pcm.end());
    FILE *f = std::fopen(path.c_str(), "wb");
    if (f == nullptr) return false;
    const bool ok = std::fwrite(wav.data(), 1, wav.size(), f) == wav.size();
    return std::fclose(f) == 0 && ok;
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
        ok &= writeWav(dir + NAMES[fx] + ".wav", {{0, static_cast<SoundEffect>(fx), 0, false}});
    }
    const SoundEffect twinkle[] = {SoundEffect::NoteDo, SoundEffect::NoteDo, SoundEffect::NoteSol, SoundEffect::NoteSol,
                                   SoundEffect::NoteLa, SoundEffect::NoteLa, SoundEffect::NoteSolHold};
    const char *const instruments[] = {"kalimba", "piano", "harp", "celesta"};
    for (uint8_t t = 0; t < 4; ++t) {
        std::vector<Event> song;
        for (uint32_t i = 0; i < 7; ++i) song.push_back({i * 380U, twinkle[i], t, false});
        ok &= writeWav(dir + "song_" + instruments[t] + ".wav", song);
    }
    // Two children: one plays the song, the other one answers from her console.
    std::vector<Event> duet;
    for (uint32_t i = 0; i < 7; ++i) {
        duet.push_back({i * 480U, twinkle[i], 0, false});
        duet.push_back({i * 480U + 240U, twinkle[i], 3, true});
    }
    ok &= writeWav(dir + "song_duet.wav", duet);
    return ok ? 0 : 1;
}
