#pragma once

#include <cstdint>

#include "buddy_dna.h"
#include "pet_world.h"
#include "sensors.h"

constexpr uint8_t PIN_TFT_SCLK = 18;
constexpr uint8_t PIN_TFT_MOSI = 23;
constexpr uint8_t PIN_TFT_CS = 5;
constexpr uint8_t PIN_TFT_DC = 4;
constexpr uint8_t PIN_TFT_RST = 19;

constexpr uint8_t PIN_BTN_UP = 2;
constexpr uint8_t PIN_BTN_DOWN = 13;
constexpr uint8_t PIN_BTN_LEFT = 27;
constexpr uint8_t PIN_BTN_RIGHT = 35;
constexpr uint8_t PIN_BTN_A = 34;
constexpr uint8_t PIN_BTN_B = 12;

constexpr uint8_t PIN_BUZZER = 14;
constexpr uint8_t PIN_I2S_BCLK = 25;
constexpr uint8_t PIN_I2S_WS = 32;
constexpr uint8_t PIN_I2S_DOUT = 33;

constexpr int SCREEN_W = 160;
constexpr int SCREEN_H = 128;

void hardwareInit();
void hardwarePollButtons(uint32_t nowMs);
bool hardwareHasPendingPress();
ButtonInput hardwareReadButtons(uint32_t nowMs);
uint32_t hardwareLastFrameUs();
void hardwareRenderAndPresent(
    const PetWorld &world,
    const PersistentSave &save,
    const SensorSnapshot &sensors,
    bool radarNearby,
    uint8_t closePeerCount,
    uint32_t nowMs,
    uint32_t syncedClockMs);
