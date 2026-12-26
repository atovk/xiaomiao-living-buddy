#pragma once

#include <cstddef>
#include <cstdint>

#include "sound_score.h"

// The band inside the console. Portable C++: the ESP32 worker task and the unit tests run the same code.
//
//  * Polyphonic: chords ring into each other. Melody notes overlap like on a real kalimba, friends
//    join in without cutting anybody off, and a tune keeps playing under menu clicks.
//  * Headroom is computed, not hoped for: every block the total level is derived from the envelopes
//    and the mix is scaled so that many voices are as loud as one, never louder and never clipped.
//  * No noise generator and no hard edges: only chords from wavetables, every voice starts and ends
//    at exactly zero, gain and pitch are interpolated.
//  * No sinf/expf/powf per sample; those run once per 32-frame block (0.8 ms).
class SynthEngine {
public:
    static constexpr size_t BLOCK = 32;
    static constexpr float SAMPLE_RATE = 39062.5f; // 80 MHz / 2048: one sample per PWM period
    static constexpr int32_t PWM_CENTER = 1024;    // 11 bit
    static constexpr uint8_t MAX_SOUNDING = 7;
    static constexpr uint8_t MAX_VOICES = MAX_SOUNDING + 3; // the rest are fading out
    static constexpr uint8_t MAX_CUES = 12;

    struct Stats {
        uint32_t frames = 0;
        uint32_t limitedFrames = 0; // frames that touched the soft limiter
        uint8_t maxVoices = 0;
        uint32_t stolenLoud = 0; // voices that had to be cut off while audible (should stay 0)
    };

    // Allocates the wavetables on the heap (a larger .bss would starve the screen canvas).
    static bool init();
    // 0.5 - 0.5 cos(pi x), also used for the wake / sleep ramps of the output stage.
    static float raisedCos(float x);

    void setVolumeMode(uint8_t mode) { volumeMode_ = mode; }
    void play(SoundEffect effect, float pitchMul, uint8_t timbre, bool fromFriend = false);
    void playTone(const Tone &tone, uint32_t delayFrames = 0);
    // Renders BLOCK frames: mono samples for I2S and duty values for the PWM speaker.
    void render(int16_t *i2s, uint16_t *duty);
    bool idle() const;
    const Stats &stats() const { return stats_; }

private:
    struct Osc {
        uint32_t phase = 0;
        float hz = 0.0f;
        float weight = 0.0f;
        float gain = 0.0f; // at the end of the previous block
        uint32_t onset = 0;
    };
    struct Voice {
        bool active = false;
        bool fading = false;
        bool lead = false;
        Score::Layer layer = Score::Song;
        ScoreNote::Kind kind = ScoreNote::Pluck;
        uint8_t timbre = 0;
        uint8_t oscCount = 0;
        int8_t bend = 0;
        float level = 0.0f;
        float bright = 0.0f; // share of the bright table
        float duck = 1.0f;
        float duckTarget = 1.0f;
        float fade = 1.0f;
        float fadeStep = 0.0f;
        float e1 = 1.0f, e2 = 1.0f, k1 = 1.0f, k2 = 1.0f;
        uint32_t age = 0; // frames
        uint32_t length = 0;
        uint32_t tail = 0;
        uint32_t attack = 0;
        uint32_t vibPhase = 0;
        float envelope = 0.0f; // at the end of the current block
        Osc osc[4];
    };
    struct Track {
        const Score *score = nullptr;
        uint8_t next = 0;
        uint32_t pos = 0;
        float pitch = 1.0f;
        float gain = 1.0f;
        uint8_t timbre = 0;
    };

    struct Cue { // a tone that is still to come
        Tone tone;
        uint32_t frames = 0;
        bool waiting = false;
    };

    void startTone(const Tone &tone);
    void startVoice(const ScoreNote &n, Score::Layer layer, float pitch, float gain, uint8_t timbre, bool lead = false);
    void fadeOut(Voice &v, uint32_t ms);
    Voice *freeVoice();
    void stepEnvelope(Voice &v);
    void mixVoice(Voice &v, float master, float *mix);

    Voice voices_[MAX_VOICES];
    Track tracks_[Score::Song]; // Fx, Tune, Friend
    Cue cues_[MAX_CUES];
    uint8_t volumeMode_ = 0;
    float drive_ = -1.0f;
    float swing_ = 0.0f;
    float i2sPeak_ = 0.0f;
    float lp_ = 0.0f;
    Stats stats_;
};
