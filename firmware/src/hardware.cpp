#include "hardware.h"

#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>
#include <Arduino.h>
#include <SPI.h>

#include "pixel_art.h"

namespace {

// Native ESP32 Hardware VSPI (40MHz IOMUX on SCLK=18, MOSI=23, CS=5)
Adafruit_ST7735 gTft(&SPI, PIN_TFT_CS, PIN_TFT_DC, PIN_TFT_RST);
GFXcanvas16 gCanvas(SCREEN_W, SCREEN_H);
uint16_t gSentFrame[SCREEN_W * SCREEN_H] = {};
bool gForceFullPush = true;
uint32_t gLastFrameUs = 0;

struct ButtonPinDef {
    uint8_t pin;
    bool internalPullUp;
};

constexpr ButtonPinDef BUTTON_PINS[6] = {
    {PIN_BTN_UP, true},
    {PIN_BTN_DOWN, true},
    {PIN_BTN_LEFT, true},
    {PIN_BTN_RIGHT, false},
    {PIN_BTN_A, false},
    {PIN_BTN_B, true},
};

constexpr uint32_t DEBOUNCE_MS = 10U;

bool gStableDown[6] = {};
bool gRawLast[6] = {};
bool gLatchedPress[6] = {};
uint32_t gDebounceStartMs[6] = {};

} // namespace

void hardwareInit() {
    for (int i = 0; i < 6; ++i) {
        pinMode(BUTTON_PINS[i].pin, BUTTON_PINS[i].internalPullUp ? INPUT_PULLUP : INPUT);
        const bool down = (digitalRead(BUTTON_PINS[i].pin) == LOW);
        gRawLast[i] = down;
        gStableDown[i] = down;
        gLatchedPress[i] = false;
    }

    SPI.begin(PIN_TFT_SCLK, -1, PIN_TFT_MOSI, PIN_TFT_CS);
    gTft.initR(INITR_BLACKTAB);
    gTft.setSPISpeed(40000000);
    gTft.setRotation(3);
    gTft.fillScreen(ST77XX_BLACK);
    if (gCanvas.getBuffer() == nullptr) {
        Serial.println("[hw] FATAL: 40KB screen canvas allocation failed (static DRAM too large)");
    }
    gCanvas.fillScreen(ST77XX_BLACK);
    gCanvas.setTextWrap(false);
    gForceFullPush = true;
}

void hardwarePollButtons(uint32_t nowMs) {
    for (int i = 0; i < 6; ++i) {
        const bool rawDown = (digitalRead(BUTTON_PINS[i].pin) == LOW);
        if (rawDown != gRawLast[i]) {
            gRawLast[i] = rawDown;
            gDebounceStartMs[i] = nowMs;
        }
        if ((nowMs - gDebounceStartMs[i]) >= DEBOUNCE_MS && rawDown != gStableDown[i]) {
            gStableDown[i] = rawDown;
            if (rawDown) {
                gLatchedPress[i] = true;
            }
        }
    }
}

bool hardwareHasPendingPress() {
    for (int i = 0; i < 6; ++i) {
        if (gLatchedPress[i]) {
            return true;
        }
    }
    return false;
}

ButtonInput hardwareReadButtons(uint32_t nowMs) {
    hardwarePollButtons(nowMs);

    ButtonInput out{};
    out.up = gStableDown[0];
    out.down = gStableDown[1];
    out.left = gStableDown[2];
    out.right = gStableDown[3];
    out.a = gStableDown[4];
    out.b = gStableDown[5];

    out.upPressed = gLatchedPress[0];
    out.downPressed = gLatchedPress[1];
    out.leftPressed = gLatchedPress[2];
    out.rightPressed = gLatchedPress[3];
    out.aPressed = gLatchedPress[4];
    out.bPressed = gLatchedPress[5];

    for (int i = 0; i < 6; ++i) {
        gLatchedPress[i] = false;
    }
    return out;
}

uint32_t hardwareLastFrameUs() {
    return gLastFrameUs;
}

void hardwareRenderAndPresent(
    const PetWorld &world,
    const PersistentSave &save,
    const SensorSnapshot &sensors,
    bool radarNearby,
    uint8_t closePeerCount,
    uint32_t nowMs,
    uint32_t syncedClockMs) {
    const uint32_t t0 = micros();

    renderBuddyWorld(
        gCanvas, world, save, sensors, radarNearby, closePeerCount, nowMs, syncedClockMs);

    // Fast 32-bit dual-pixel endian swap + dirty scanline band detection.
    // Pure 0x0000 black + high-contrast 1px/ASCII strokes avoid mid-gray TN polarizer inversion.
    const uint32_t *src32 = reinterpret_cast<const uint32_t *>(gCanvas.getBuffer());
    uint32_t *dst32 = reinterpret_cast<uint32_t *>(gSentFrame);
    constexpr int kWordsPerRow = SCREEN_W / 2;

    int firstDirtyY = SCREEN_H;
    int lastDirtyY = -1;

    for (int y = 0; y < SCREEN_H; ++y) {
        const int base = y * kWordsPerRow;
        bool rowDirty = false;
        for (int w = 0; w < kWordsPerRow; ++w) {
            const uint32_t v = src32[base + w];
            const uint32_t swapped = ((v & 0x00FF00FFU) << 8) | ((v >> 8) & 0x00FF00FFU);
            if (swapped != dst32[base + w]) {
                dst32[base + w] = swapped;
                rowDirty = true;
            }
        }
        if (rowDirty) {
            if (y < firstDirtyY) firstDirtyY = y;
            lastDirtyY = y;
        }
    }

    if (gForceFullPush) {
        firstDirtyY = 0;
        lastDirtyY = SCREEN_H - 1;
        gForceFullPush = false;
    }

    if (firstDirtyY <= lastDirtyY) {
        const int dirtyH = lastDirtyY - firstDirtyY + 1;
        gTft.startWrite();
        gTft.setAddrWindow(0, firstDirtyY, SCREEN_W, dirtyH);
        gTft.writePixels(
            &gSentFrame[static_cast<size_t>(firstDirtyY) * static_cast<size_t>(SCREEN_W)],
            static_cast<uint32_t>(SCREEN_W) * static_cast<uint32_t>(dirtyH),
            true,
            true);
        gTft.endWrite();
    }

    gLastFrameUs = micros() - t0;
}
