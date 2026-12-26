#pragma once

#include <cstdint>

#include "buddy_dna.h"
#include "pet_world.h"

class Adafruit_GFX;

// The Buddy: 18 kinds of 11 x 5 character line art (buddy_art.h), drawn by its feet so everybody stands on the ground.
struct BuddyLook {
    int cx = 80;
    int footY = 110;   // lowest pixel row of the feet
    uint8_t scale = 1; // 1 = 66x40, 2 = 132x80, 3 = fills the screen (secret "giant")
    const BuddyDNA *dna = nullptr;
    uint8_t stage = 1;
    BuddyPose pose = BuddyPose::IdleBreathe;
    int8_t gazeX = 0;
    uint32_t clockMs = 0; // pass the BLE-synced clock to dance in step with other consoles
    int lift = 0;         // extra px off the ground
    bool shades = false;  // party sunglasses
    bool rainbow = false; // cycle through all DNA colours
};

void drawBuddy(Adafruit_GFX &g, const BuddyLook &look);

uint16_t buddyInk(const BuddyDNA &dna);
uint16_t paletteInk(uint32_t idx);
uint16_t dimInk(uint16_t c); // ~60 % brightness of the same hue
const char *buddyBadge(const BuddyDNA &dna); // 5-char face for walls and crowds
