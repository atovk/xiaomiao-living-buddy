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
    // Melody notes, each with its own chord underneath. Hold = end of a phrase.
    NoteDo,
    NoteRe,
    NoteMi,
    NoteFa,
    NoteSol,
    NoteLa,
    NoteHighDo,
    NoteDoHold,
    NoteReHold,
    NoteMiHold,
    NoteSolHold,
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

void soundInit();
void soundSetVolumeMode(uint8_t mode); // 0 = standard, 1 = soft, 3 = loud (2 = silent, not offered in the UI)
uint8_t soundGetVolumeMode();
void soundSetTimbre(uint8_t timbreIdx); // 0 = kalimba, 1 = velvet piano, 2 = wooden harp, 3 = celesta
// Sounds layer: a tune keeps going under menu clicks, notes ring into each other and into the notes
// of a friend. A new menu/pet sound replaces the previous one, a new tune replaces the previous tune.
void soundPlay(SoundEffect effect, float pitchMul = 1.0f);
// The same sound coming from a friend: in the friend's instrument, a little softer, never cutting off
// our own sounds. Melody notes answer one octave higher where that still sounds round.
void soundPlayFriend(SoundEffect effect, float pitchMul, uint8_t timbreIdx);
