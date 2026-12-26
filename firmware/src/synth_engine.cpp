#include "synth_engine.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace {

constexpr float SR = SynthEngine::SAMPLE_RATE;
constexpr float PI_F = 3.14159265f;
constexpr uint32_t WT_BITS = 9U;
constexpr uint32_t WT_SIZE = 1U << WT_BITS;
constexpr uint32_t WT_FRAC_BITS = 32U - WT_BITS;
constexpr float WT_FRAC_SCALE = 1.0f / static_cast<float>(1U << WT_FRAC_BITS);
constexpr float PHASE_PER_HZ = 4294967296.0f / SR;

constexpr uint32_t frames(float ms) {
    return static_cast<uint32_t>(ms * SR / 1000.0f);
}

// How the four Buddies sound. Same loudness, same notes, a different instrument.
struct Timbre {
    float bright[4]; // partials 1f..4f right after the pluck
    float mellow[4]; // ... and while it rings
    float strumMs;   // delay between the strings of a chord
    float attackMs;
    float ring;      // decay time relative to the kalimba
    float gain;      // makes the four equally loud over a melody note (checked by a test)
};
constexpr Timbre TIMBRES[4] = {
    {{0.90f, 0.48f, 0.20f, 0.06f}, {0.92f, 0.32f, 0.06f, 0.00f}, 11.0f, 5.0f, 1.16f, 0.98f}, // kalimba
    {{0.82f, 0.60f, 0.26f, 0.08f}, {0.86f, 0.46f, 0.12f, 0.02f}, 4.0f, 9.0f, 1.12f, 0.99f},  // velvet piano
    {{0.80f, 0.34f, 0.46f, 0.08f}, {0.88f, 0.22f, 0.24f, 0.02f}, 14.0f, 5.0f, 1.14f, 1.02f}, // wooden harp
    {{0.74f, 0.50f, 0.18f, 0.32f}, {0.86f, 0.36f, 0.08f, 0.12f}, 8.0f, 4.0f, 1.12f, 1.02f},  // celesta
};

constexpr float LEVEL_LIMIT = 0.90f; // total level of everything that sounds together

float *gSine = nullptr;
float *gTable[4] = {}; // interleaved bright, mellow
bool gReady = false;

inline float sine(uint32_t ph) {
    const uint32_t i = ph >> WT_FRAC_BITS;
    const float frac = static_cast<float>(ph & ((1U << WT_FRAC_BITS) - 1U)) * WT_FRAC_SCALE;
    return gSine[i] + (gSine[i + 1U] - gSine[i]) * frac;
}

float midiHz(uint8_t note) {
    return 440.0f * std::pow(2.0f, (static_cast<float>(note) - 69.0f) / 12.0f);
}

struct Volume {
    float drive;
    float swing;
    float i2sPeak;
};

Volume volumeFor(uint8_t mode) {
    switch (mode) {
    case 1: // soft
        return {1.20f, 470.0f, 4200.0f};
    case 2: // silent
        return {1.00f, 0.0f, 0.0f};
    case 3: // loud
        return {2.95f, 940.0f, 16000.0f};
    default:
        return {2.20f, 940.0f, 12000.0f}; // more only adds edges to the chords (see test_sound)
    }
}

constexpr int32_t DUTY_MIN = 80; // 3.9 %..96.1 %: every pulse is >= 1 us, so the transistor switches cleanly
constexpr int32_t DUTY_MAX = 1968;

inline float softLimit(float v, bool &limited) {
    const float a = std::fabs(v);
    if (a <= 0.80f) {
        return v;
    }
    limited = true;
    const float y = 0.80f + 0.20f * std::tanh((a - 0.80f) * 5.0f);
    return (v < 0.0f) ? -y : y;
}

} // namespace

bool SynthEngine::init() {
    if (gReady) {
        return true;
    }
    if (gSine == nullptr) {
        gSine = static_cast<float *>(std::malloc(sizeof(float) * (WT_SIZE + 1U)));
    }
    if (gSine == nullptr) {
        return false;
    }
    for (uint32_t i = 0; i <= WT_SIZE; ++i) {
        gSine[i] = std::sin(2.0f * PI_F * static_cast<float>(i % WT_SIZE) / static_cast<float>(WT_SIZE));
    }
    for (uint32_t t = 0; t < 4U; ++t) {
        if (gTable[t] == nullptr) {
            gTable[t] = static_cast<float *>(std::malloc(sizeof(float) * 2U * (WT_SIZE + 1U)));
        }
        if (gTable[t] == nullptr) {
            return false;
        }
        for (uint32_t side = 0; side < 2U; ++side) {
            const float *h = side == 0U ? TIMBRES[t].bright : TIMBRES[t].mellow;
            float peak = 0.0f;
            for (uint32_t i = 0; i < WT_SIZE; ++i) {
                const float x = 2.0f * PI_F * static_cast<float>(i) / static_cast<float>(WT_SIZE);
                const float y = h[0] * std::sin(x) + h[1] * std::sin(2.0f * x + 0.45f) + h[2] * std::sin(3.0f * x + 0.90f) +
                                h[3] * std::sin(4.0f * x + 1.35f);
                gTable[t][2U * i + side] = y;
                peak = std::max(peak, std::fabs(y));
            }
            for (uint32_t i = 0; i < WT_SIZE; ++i) {
                gTable[t][2U * i + side] /= peak;
            }
            gTable[t][2U * WT_SIZE + side] = gTable[t][side];
        }
    }
    gReady = true;
    return true;
}

float SynthEngine::raisedCos(float x) {
    if (x <= 0.0f) return 0.0f;
    if (x >= 1.0f) return 1.0f;
    return 0.5f - 0.5f * std::cos(PI_F * x);
}

bool SynthEngine::idle() const {
    for (const Track &t : tracks_) {
        if (t.score != nullptr) return false;
    }
    for (const Cue &q : cues_) {
        if (q.waiting) return false;
    }
    for (const Voice &v : voices_) {
        if (v.active) return false;
    }
    return true;
}

void SynthEngine::fadeOut(Voice &v, uint32_t ms) {
    const float step = static_cast<float>(BLOCK) / static_cast<float>(frames(static_cast<float>(ms)));
    if (!v.fading || step > v.fadeStep) {
        v.fadeStep = step;
    }
    v.fading = true;
}

SynthEngine::Voice *SynthEngine::freeVoice() {
    uint8_t sounding = 0;
    Voice *quietest = nullptr;
    for (Voice &v : voices_) {
        if (v.active && !v.fading) {
            ++sounding;
            // A voice that has only just begun has no envelope yet, but it is not a quiet one.
            const bool candidate = v.age > frames(30.0f);
            if (candidate && (quietest == nullptr || v.envelope < quietest->envelope)) {
                quietest = &v;
            }
        }
    }
    if (sounding >= MAX_SOUNDING && quietest != nullptr) {
        fadeOut(*quietest, 12);
    }
    Voice *best = nullptr;
    for (Voice &v : voices_) {
        if (!v.active) {
            return &v;
        }
        if (v.fading && (best == nullptr || v.envelope < best->envelope)) {
            best = &v;
        }
    }
    if (best != nullptr && best->envelope > 0.02f) {
        ++stats_.stolenLoud;
    }
    return best;
}

void SynthEngine::startVoice(const ScoreNote &n, Score::Layer layer, float pitch, float gain, uint8_t timbre, bool lead) {
    Voice *slot = freeVoice();
    if (slot == nullptr) {
        return;
    }
    const Timbre &t = TIMBRES[timbre & 3U];
    Voice v;
    v.active = true;
    v.layer = layer;
    v.lead = lead;
    v.kind = n.kind;
    v.timbre = timbre & 3U;
    v.bend = n.bend;
    v.level = (0.10f + 0.01f * static_cast<float>(n.level)) * gain * t.gain;
    v.length = std::max<uint32_t>(frames(n.durMs), 4U * BLOCK);

    float tau1 = 320.0f * t.ring, tau2 = 1100.0f * t.ring;
    float attackMs = t.attackMs;
    switch (n.kind) {
    case ScoreNote::Tick:
        tau1 = 14.0f;
        tau2 = 22.0f;
        attackMs = 1.5f;
        break;
    case ScoreNote::Sing:
        tau1 = 4000.0f;
        tau2 = 4000.0f;
        attackMs = std::min(28.0f, 0.25f * n.durMs);
        break;
    default:
        tau1 = std::min(tau1, 0.45f * n.durMs);
        tau2 = std::min(tau2, 1.10f * n.durMs);
        break;
    }
    v.attack = std::max<uint32_t>(frames(attackMs), 1U);
    v.tail = static_cast<uint32_t>(static_cast<float>(v.length) * (n.kind == ScoreNote::Sing ? 0.42f : 0.30f));
    const float blockMs = 1000.0f * static_cast<float>(BLOCK) / SR;
    v.k1 = std::exp(-blockMs / tau1);
    v.k2 = std::exp(-blockMs / tau2);

    const float strum = std::min(t.strumMs, 0.06f * n.durMs);
    auto add = [&](uint8_t note, float weight, float detune, float string) {
        Osc &o = v.osc[v.oscCount++];
        o.hz = midiHz(note) * pitch * detune;
        o.weight = weight;
        o.onset = frames(strum * string);
    };
    if (n.mid == 0U) {
        add(n.root, 0.62f, 1.0f, 0.0f); // as loud as a chord
    } else if (n.top == 0U) {
        add(n.root, 0.44f, 1.0f, 0.0f);
        add(n.mid, 0.44f, 1.0f, 1.0f);
    } else { // the melody is on top and sings out; a slightly detuned twin makes it shimmer
        // The tiny speaker hardly moves below 500 Hz: the lower strings colour the sound, but swing spent on
        // them is loudness lost.
        add(n.root, 0.21f, 1.0f, 0.0f);
        add(n.mid, 0.21f, 1.0f, 1.0f);
        add(n.top, 0.42f, 1.0f, 2.0f);
        add(n.top, 0.14f, 1.0017f, 2.0f);
    }
    *slot = v;
}

void SynthEngine::play(SoundEffect effect, float pitchMul, uint8_t timbre, bool fromFriend) {
    const Score &score = scoreFor(effect);
    if (score.count == 0U || !gReady) {
        return;
    }
    const Score::Layer layer = (fromFriend && score.layer == Score::Fx) ? Score::Friend : score.layer;
    for (Voice &v : voices_) {
        if (v.active && v.layer == layer) {
            fadeOut(v, layer == Score::Tune ? 60 : 30);
        }
    }
    Track &tr = tracks_[layer];
    tr.score = &score;
    tr.next = 0;
    tr.pos = 0;
    tr.pitch = score.voiced ? std::min(1.70f, std::max(0.70f, pitchMul)) : 1.0f;
    tr.gain = layer == Score::Friend ? 0.8f : 1.0f;
    tr.timbre = timbre;
}

void SynthEngine::startTone(const Tone &tone) {
    if (tone.lead) {
        for (Voice &v : voices_) { // the note just played leads, the ones before it accompany
            if (v.active && v.lead) {
                v.duckTarget = 0.62f;
            }
        }
    }
    const ScoreNote n{0, tone.durMs, tone.root, tone.mid, tone.top, tone.level, ScoreNote::Pluck, 0};
    startVoice(n, Score::Song, 1.0f, 1.0f, tone.timbre, tone.lead);
}

void SynthEngine::playTone(const Tone &tone, uint32_t delayFrames) {
    if (!gReady || tone.root == 0U || tone.level == 0U) {
        return;
    }
    if (delayFrames >= BLOCK) {
        for (Cue &q : cues_) {
            if (!q.waiting) {
                q = Cue{tone, delayFrames, true};
                return;
            }
        }
    }
    startTone(tone);
}

// Advances a voice by one block; v.envelope becomes its level at the end of the block.
void SynthEngine::stepEnvelope(Voice &v) {
    v.age += BLOCK;
    if (v.age >= v.length) {
        v.envelope = 0.0f;
        return;
    }
    v.e1 *= v.k1;
    v.e2 *= v.k2;
    float env = 0.68f * v.e1 + 0.32f * v.e2;
    env = env * (2.0f - env); // fuller body
    const uint32_t left = v.length - v.age;
    if (left < v.tail) {
        env *= raisedCos(static_cast<float>(left) / static_cast<float>(v.tail));
    }
    v.duck += (v.duckTarget - v.duck) * 0.03f;
    if (v.fading) {
        v.fade = std::max(0.0f, v.fade - v.fadeStep);
    }
    v.bright = v.kind == ScoreNote::Pluck ? v.e1 : (v.kind == ScoreNote::Tick ? 1.0f : 0.15f);
    v.envelope = env * v.level * v.duck * (v.fading ? raisedCos(v.fade) : 1.0f);
}

void SynthEngine::mixVoice(Voice &v, float master, float *mix) {
    float ratio = 1.0f;
    if (v.bend != 0) {
        const float u = static_cast<float>(v.age) / static_cast<float>(v.length);
        ratio = std::exp2(static_cast<float>(v.bend) * std::min(1.0f, u) / 12.0f);
    }
    if (v.kind == ScoreNote::Sing) {
        v.vibPhase += static_cast<uint32_t>(5.4f * PHASE_PER_HZ) * BLOCK;
        ratio *= 1.0f + 0.006f * sine(v.vibPhase);
    }
    const float *table = gTable[v.timbre];
    const float b = v.bright, m = 1.0f - v.bright;
    for (uint8_t k = 0; k < v.oscCount; ++k) {
        Osc &o = v.osc[k];
        if (v.age <= o.onset) {
            continue;
        }
        const float attack = raisedCos(static_cast<float>(v.age - o.onset) / static_cast<float>(v.attack));
        const float to = v.envelope * o.weight * attack * master;
        const float step = (to - o.gain) / static_cast<float>(BLOCK);
        const uint32_t inc = static_cast<uint32_t>(o.hz * ratio * PHASE_PER_HZ);
        float g = o.gain;
        uint32_t ph = o.phase;
        for (size_t i = 0; i < BLOCK; ++i) {
            g += step;
            const float *p = table + 2U * (ph >> WT_FRAC_BITS);
            const float frac = static_cast<float>(ph & ((1U << WT_FRAC_BITS) - 1U)) * WT_FRAC_SCALE;
            const float now = b * p[0] + m * p[1];
            const float next = b * p[2] + m * p[3];
            mix[i] += g * (now + (next - now) * frac);
            ph += inc;
        }
        o.gain = to;
        o.phase = ph;
    }
}

void SynthEngine::render(int16_t *i2s, uint16_t *duty) {
    for (Cue &q : cues_) {
        if (!q.waiting) {
            continue;
        }
        if (q.frames < BLOCK) {
            q.waiting = false;
            startTone(q.tone);
        } else {
            q.frames -= BLOCK;
        }
    }
    for (uint8_t layer = 0; layer < Score::Song; ++layer) {
        Track &tr = tracks_[layer];
        if (tr.score == nullptr) {
            continue;
        }
        while (tr.next < tr.score->count && tr.pos >= frames(tr.score->notes[tr.next].atMs)) {
            startVoice(tr.score->notes[tr.next], static_cast<Score::Layer>(layer), tr.pitch, tr.gain, tr.timbre);
            ++tr.next;
        }
        tr.pos += BLOCK;
        if (tr.next >= tr.score->count) {
            tr.score = nullptr;
        }
    }

    float sum = 0.0f, power = 0.0f;
    uint8_t count = 0;
    for (Voice &v : voices_) {
        if (!v.active) {
            continue;
        }
        stepEnvelope(v);
        sum += v.envelope;
        power += v.envelope * v.envelope;
        ++count;
    }
    // Between "all peaks meet" (sum) and "they never do" (root of the power): as loud as one chord.
    const float together = 0.28f * sum + 0.72f * std::sqrt(power);
    const float master = together > LEVEL_LIMIT ? LEVEL_LIMIT / together : 1.0f;

    float mix[BLOCK] = {};
    for (Voice &v : voices_) {
        if (!v.active) {
            continue;
        }
        mixVoice(v, master, mix);
        if (v.age >= v.length || (v.fading && v.fade <= 0.0f)) {
            v.active = false;
        }
    }

    const Volume vol = volumeFor(volumeMode_);
    if (drive_ < 0.0f || count == 0U) { // silence: switch at once
        drive_ = vol.drive;
        swing_ = vol.swing;
        i2sPeak_ = vol.i2sPeak;
    }
    const float driveStep = (vol.drive - drive_) * (0.08f / BLOCK);
    const float swingStep = (vol.swing - swing_) * (0.08f / BLOCK);
    const float peakStep = (vol.i2sPeak - i2sPeak_) * (0.08f / BLOCK);
    for (size_t i = 0; i < BLOCK; ++i) {
        drive_ += driveStep;
        swing_ += swingStep;
        i2sPeak_ += peakStep;
        lp_ += 0.42f * (mix[i] - lp_); // the class-D speaker is brighter: round it off
        const float s = std::min(32000.0f, std::max(-32000.0f, lp_ * i2sPeak_));
        i2s[i] = static_cast<int16_t>(s);
        bool limited = false;
        const float dv = softLimit(mix[i] * drive_, limited) * swing_;
        const int32_t d = PWM_CENTER + static_cast<int32_t>(dv + (dv >= 0.0f ? 0.5f : -0.5f));
        duty[i] = static_cast<uint16_t>(std::min(DUTY_MAX, std::max(DUTY_MIN, d)));
        stats_.limitedFrames += limited ? 1U : 0U;
    }
    if (count == 0U) {
        lp_ = 0.0f;
    }
    stats_.frames += BLOCK;
    stats_.maxVoices = std::max(stats_.maxVoices, count);
}
