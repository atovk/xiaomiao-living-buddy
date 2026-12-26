#pragma once

#include <cstdint>

#include "ui_icons.h"
#include "ui_theme.h"

class Adafruit_GFX;

// Stroke-only drawing helpers shared by every scene.

// Text: transparent background, spaces skipped, scale 1..3.
void drawText(Adafruit_GFX &g, int leftX, int y, const char *s, uint16_t col, uint8_t scale = 1);
void drawTextCentered(Adafruit_GFX &g, int cx, int y, const char *s, uint16_t col, uint8_t scale = 1);
void drawDigit(Adafruit_GFX &g, int cx, int y, uint8_t digit, uint16_t col, uint8_t scale = 1);

// Knocks a region back to pure black so things in front hide what is behind them.
void eraseRect(Adafruit_GFX &g, int x, int y, int w, int h);

void drawMini(Adafruit_GFX &g, int x, int y, const Mini &ic, uint16_t c, uint8_t scale = 1);
void drawIcon(Adafruit_GFX &g, int x, int y, const Icon &ic, uint16_t c, uint8_t scale = 1);
// Same, but only rows [0, visibleRows): lets things rise out of the ground.
void drawIconRows(Adafruit_GFX &g, int x, int y, const Icon &ic, uint16_t c, int visibleRows);

// Counter dot: hollow when off, concentric rings when on (never a solid disc).
void drawPip(Adafruit_GFX &g, int cx, int cy, bool on, uint16_t c);
void drawPipRow(Adafruit_GFX &g, int cx, int cy, int step, int count, int lit, uint16_t c);
void drawHeart(Adafruit_GFX &g, int cx, int cy, uint16_t col);
void drawSpark(Adafruit_GFX &g, int cx, int cy, int r, uint16_t col); // 4-point twinkle
void drawButtonRing(Adafruit_GFX &g, int cx, int cy, char letter, uint16_t col, int r = 6);
void drawArrow(Adafruit_GFX &g, int cx, int cy, uint8_t pad, int r, uint16_t col); // pad: see songbook.h

// Feeding tokens: 0 = circle, 1 = triangle, 2 = square.
uint16_t tokenInk(uint8_t kind);
void drawToken(Adafruit_GFX &g, int cx, int cy, uint8_t kind, int r);
void drawTokenOutline(Adafruit_GFX &g, int cx, int cy, uint8_t kind, int r, uint16_t col);

// Twinkles on the shared clock: every console nearby sparkles in the same order.
void drawTwinkles(Adafruit_GFX &g, uint32_t syncMs, int count, uint16_t c1, uint16_t c2);

int easeOut(int from, int to, uint32_t elapsed, uint32_t dur);
// 0..1 progress of an animation that began at startMs (clamped); 1 when it never started.
float progress01(uint32_t nowMs, uint32_t startMs, uint32_t durMs);
inline bool within(uint32_t nowMs, uint32_t startMs, uint32_t durMs) {
    return startMs != 0 && nowMs >= startMs && nowMs - startMs < durMs;
}
