#pragma once

#include <cstdint>

#include "buddy_dna.h"
#include "ui_icons.h"

// The drawings of all kinds of Buddy: 11 x 5 characters each, 22 frames per kind. Data only; buddy_sprites.cpp
// decides which frame is shown and how it moves.
//
// A new kind: append it to BuddySpecies (never insert: the number is saved in every pet) and to SPECIES_ART.
//  - Eyes are 'o' in the frames where the DNA may choose their shape, 'O' in EatOpen.
//  - It must be recognisable from its outline alone; `python3 tools/preview.py` draws sheets of all of them.

constexpr int SPRITE_ROWS = 5;
constexpr int SPRITE_COLS = 11;
using Sprite = const char *const *; // SPRITE_ROWS strings

enum class BuddyFrame : uint8_t {
    Rest, LookLeft, LookRight, Blink,
    Quirk1, Quirk2, Quirk3, Quirk4, // two little habits of the kind, two frames each
    SleepA, SleepB, HappyA, HappyB, Hide, EatOpen, ChewA, ChewB, DizzyA, DizzyB, SingA, SingB, Warm, Shiver,
    Count
};

constexpr int8_t NO_HAT = -128;

struct SpeciesArt {
    const char *badge; // 5-character face for walls and crowds
    // Where things attach, in unscaled px and character cells, measured on the Rest frame.
    int8_t hatBottomY; // lowest pixel row a head ornament may use, from the sprite top
    int8_t hatDx;      // ornament right of the middle: animals seen from the side
    uint8_t eyeRow;
    uint8_t eyeColL; // same column twice: only one eye to be seen
    uint8_t eyeColR;
    bool profile; // drawn from the side, facing left; mirrored when there is something to see on the right
    // The body has the DNA colour. These parts have a colour of their own:
    const char *tintA; // characters that always get accentA...
    const char *tintB; // ...or accentB
    uint16_t accentA;
    uint16_t accentB;
    const char *paint[SPRITE_ROWS]; // and places: 'a' or 'b'
    const char *frames[static_cast<int>(BuddyFrame::Count)][SPRITE_ROWS];

    Sprite frame(BuddyFrame f) const { return frames[static_cast<int>(f)]; }
};

extern const SpeciesArt SPECIES_ART[BUDDY_SPECIES_COUNT];

const Mini *artGlyph(char code); // null: the character is drawn with the font
