#pragma once

#include <cstdint>

#include "sound_synth.h"

// Melodies the A button plays note by note, and the mapping between arrows and scale degrees.

// Arrow pads, also used on the BLE wire and for code sequences.
constexpr uint8_t PAD_LEFT = 0;  // 2 / Re
constexpr uint8_t PAD_DOWN = 1;  // 1 / Do
constexpr uint8_t PAD_RIGHT = 2; // 3 / Mi
constexpr uint8_t PAD_UP = 3;    // 5 / Sol
constexpr uint8_t PAD_NONE = 0xFF;

constexpr uint8_t SONG_COUNT = 4; // Twinkle Star, Ode to Joy, Little Lamb, Jasmine Flower

struct SongNote {
    uint8_t degree = 0;     // 1..7 (7 = high Do); 0 = past the end
    bool phraseEnd = false; // held cadence note
};

uint8_t songLength(uint8_t songIdx);
SongNote songNoteAt(uint8_t songIdx, uint8_t step);
uint8_t songPhraseCount(uint8_t songIdx);
uint8_t songPhrasesDone(uint8_t songIdx, uint8_t step);

uint8_t padToDegree(uint8_t pad);
uint8_t degreeToPad(uint8_t degree);
SoundEffect degreeSound(uint8_t degree, bool held);
