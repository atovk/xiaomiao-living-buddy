#pragma once

#include <cstdint>

#include "sound_synth.h"

// One chord of a piece. There is no noise generator on purpose: even the maraca and the fireworks are
// made of notes, so nothing ever hisses on the small speaker. Pitches are MIDI note numbers: 60 = C4, 72 = C5.
struct ScoreNote {
    enum Kind : uint8_t {
        Pluck, // struck like a kalimba tine, rings out
        Sing,  // blown / sung: soft start, held, gentle vibrato
        Tick   // little wooden bead, 40 ms
    };
    uint16_t atMs;
    uint16_t durMs; // until it is completely gone
    uint8_t root, mid, top; // mid == 0: single note, top == 0: two notes
    uint8_t level;          // 0..100
    Kind kind;
    int8_t bend;            // semitones it glides over its length
};

struct Score {
    enum Layer : uint8_t {
        Fx,     // menu, pet: a new one replaces the previous one
        Tune,   // jingles and secrets: likewise, but keeps playing under the effects
        Friend, // what a friend's Buddy says (chosen by the player, not by the score)
        Song    // the notes of the music screen, all ring together (see Tone)
    };
    const ScoreNote *notes;
    uint8_t count;
    Layer layer;
    bool voiced; // follows the pitch multiplier (the Buddy's own voice)
};

const Score &scoreFor(SoundEffect effect);
