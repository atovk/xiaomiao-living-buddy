#pragma once

#include <cstddef>
#include <cstdint>

// Sound in three layers:
//   sound_score.*   what is played: every effect as a little piece of music (data only)
//   synth_engine.*  how it sounds: polyphonic wavetable chords, mixing, headroom (portable C++)
//   sound_synth.*   how it gets out: queue, worker task and the speaker drivers of the ESP32

enum class SoundEffect : uint8_t {
    None = 0,
    // Menus
    UiMove, // pitch multiplier picks the step of the scale
    UiConfirm,
    UiCancel,
    // Egg
    EggHeartbeat,
    EggCrackTap,
    HatchBloom,
    // The Buddy's own voice and body
    PetHappyCoo,
    PetCuriousTilt,
    PetMunchStep1,
    PetMunchStep2,
    PetMunchStep3,
    PetMunchStep4,
    PetMunchStep5,
    PetBellyFull,
    PetPeekabooHide,
    PetPeekabooPop,
    PetSleepYawn,
    PetDizzyWobble,
    PetWarmPurr,
    PetEvolveStar,
    MaracaShake,
    // Friends
    PeerHelloHarmony,
    PeerGiftRoll,
    // One tune per secret, in SecretId order
    SecretTiger,
    SecretLamb,
    SecretMeteor,
    SecretFirefly,
    SecretShades,
    SecretSupernova,
    SecretSnow,
    SecretMole,
    SecretPeek,
    SecretWhale,
    SecretGolden,
    SecretFireworks,
    Count
};

// One note or chord of a song: the music screen writes its own score while the child plays.
struct Tone {
    uint8_t root = 0, mid = 0, top = 0; // MIDI; mid == 0: single note, top == 0: two notes
    uint8_t level = 0;                  // 0..100
    uint16_t durMs = 0;                 // until it is completely gone
    uint16_t delayMs = 0;               // from now on; lets a band play closer together than one frame
    uint8_t timbre = 0;
    bool lead = false; // melody: the lead notes before it step back
};

void soundInit();
void soundSetVolumeMode(uint8_t mode); // 0 = standard, 1 = soft, 3 = loud (2 = silent, not offered in the UI)
uint8_t soundGetVolumeMode();
bool soundQuiet(uint32_t nowMs); // nothing has sounded for a moment
uint32_t soundLateChunks(); // how often the speaker ran dry since power-on: must stay 0, each one is a click
void soundSetTimbre(uint8_t timbreIdx); // 0 = kalimba, 1 = velvet piano, 2 = wooden harp, 3 = celesta
// Sounds layer: a tune keeps going under menu clicks, the notes of a song ring into each other. A new menu/pet sound replaces the previous one, a new tune replaces the previous tune.
void soundPlay(SoundEffect effect, float pitchMul = 1.0f);
// The same sound coming from a friend: in the friend's instrument, a little softer, never cutting off
// our own sounds.
void soundPlayFriend(SoundEffect effect, float pitchMul, uint8_t timbreIdx);
void soundPlayTone(const Tone &tone, uint32_t nowMs); // concert pitch: everybody nearby is in tune
