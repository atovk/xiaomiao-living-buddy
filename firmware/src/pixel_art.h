#pragma once

#include <cstdint>

#include "ble_proximity.h"
#include "buddy_dna.h"
#include "pet_world.h"
#include "sensors.h"

class Adafruit_GFX;

constexpr int STAGE_SCREEN_W = 160;
constexpr int STAGE_SCREEN_H = 128;

void renderBuddyWorld(
    Adafruit_GFX &canvas,
    const PetWorld &world,
    const PersistentSave &save,
    const SensorSnapshot &sensors,
    bool radarNearby,
    uint8_t closePeerCount,
    uint32_t nowMs,
    uint32_t syncedClockMs);
