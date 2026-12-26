#include "ui_draw.h"

#include <Adafruit_GFX.h>

#include <cstring>

void drawText(Adafruit_GFX &g, int leftX, int y, const char *s, uint16_t col, uint8_t scale) {
    const int step = 6 * static_cast<int>(scale);
    for (int i = 0; s[i] != '\0'; ++i) {
        const int px = leftX + i * step;
        if (s[i] != ' ' && px > -step && px < 160) {
            g.drawChar(px, y, static_cast<unsigned char>(s[i]), col, col, scale);
        }
    }
}

void drawTextCentered(Adafruit_GFX &g, int cx, int y, const char *s, uint16_t col, uint8_t scale) {
    drawText(g, cx - static_cast<int>(std::strlen(s)) * 3 * static_cast<int>(scale), y, s, col, scale);
}

void drawDigit(Adafruit_GFX &g, int cx, int y, uint8_t digit, uint16_t col, uint8_t scale) {
    const char s[2] = {static_cast<char>('0' + digit % 10U), 0};
    drawText(g, cx - (5 * scale) / 2, y, s, col, scale);
}

void eraseRect(Adafruit_GFX &g, int x, int y, int w, int h) {
    for (int r = 0; r < h; ++r) {
        g.drawFastHLine(x, y + r, w, INK_BG);
    }
}

namespace {

void plot(Adafruit_GFX &g, int x, int y, uint16_t c, uint8_t scale) {
    if (scale <= 1) {
        g.drawPixel(x, y, c);
        return;
    }
    for (int r = 0; r < scale; ++r) {
        g.drawFastHLine(x, y + r, scale, c);
    }
}

} // namespace

void drawMini(Adafruit_GFX &g, int x, int y, const Mini &ic, uint16_t c, uint8_t scale) {
    for (int r = 0; r < 7; ++r) {
        for (int k = 0; k < 7; ++k) {
            if (ic.rows[r] & (1U << k)) plot(g, x + k * scale, y + r * scale, c, scale);
        }
    }
}

void drawIcon(Adafruit_GFX &g, int x, int y, const Icon &ic, uint16_t c, uint8_t scale) {
    for (int r = 0; r < 12; ++r) {
        for (int k = 0; k < 12; ++k) {
            if (ic.rows[r] & (1U << k)) plot(g, x + k * scale, y + r * scale, c, scale);
        }
    }
}

void drawIconRows(Adafruit_GFX &g, int x, int y, const Icon &ic, uint16_t c, int visibleRows) {
    for (int r = 0; r < 12 && r < visibleRows; ++r) {
        for (int k = 0; k < 12; ++k) {
            if (ic.rows[r] & (1U << k)) g.drawPixel(x + k, y + r, c);
        }
    }
}

void drawPip(Adafruit_GFX &g, int cx, int cy, bool on, uint16_t c) {
    g.drawCircle(cx, cy, 2, on ? c : INK_FAINT);
    if (on) {
        g.drawCircle(cx, cy, 1, c);
        g.drawPixel(cx, cy, c);
    }
}

void drawPipRow(Adafruit_GFX &g, int cx, int cy, int step, int count, int lit, uint16_t c) {
    const int x0 = cx - ((count - 1) * step) / 2;
    for (int i = 0; i < count; ++i) {
        drawPip(g, x0 + i * step, cy, i < lit, c);
    }
}

void drawHeart(Adafruit_GFX &g, int cx, int cy, uint16_t col) {
    g.drawFastHLine(cx - 2, cy - 2, 2, col);
    g.drawFastHLine(cx + 1, cy - 2, 2, col);
    g.drawPixel(cx, cy - 1, col);
    g.drawFastVLine(cx - 3, cy - 1, 2, col);
    g.drawFastVLine(cx + 3, cy - 1, 2, col);
    g.drawLine(cx - 2, cy + 1, cx, cy + 3, col);
    g.drawLine(cx + 2, cy + 1, cx, cy + 3, col);
}

void drawSpark(Adafruit_GFX &g, int cx, int cy, int r, uint16_t col) {
    g.drawFastHLine(cx - r, cy, 2 * r + 1, col);
    g.drawFastVLine(cx, cy - r, 2 * r + 1, col);
}

void drawButtonRing(Adafruit_GFX &g, int cx, int cy, char letter, uint16_t col, int r) {
    const char s[2] = {letter, 0};
    g.drawCircle(cx, cy, r, col);
    drawText(g, cx - 2, cy - 3, s, col);
}

void drawArrow(Adafruit_GFX &g, int cx, int cy, uint8_t pad, int r, uint16_t col) {
    // Open chevron + stem: reads as a direction even at 7 px on an off-axis TN panel.
    static const int8_t kDx[4] = {-1, 0, 1, 0}; // 0=LEFT 1=DOWN 2=RIGHT 3=UP
    static const int8_t kDy[4] = {0, 1, 0, -1};
    const int dx = kDx[pad & 3U], dy = kDy[pad & 3U];
    const int tx = cx + dx * r, ty = cy + dy * r;
    g.drawLine(cx - dx * r, cy - dy * r, tx, ty, col);
    g.drawLine(tx, ty, tx - dx * r - dy * r, ty - dy * r - dx * r, col);
    g.drawLine(tx, ty, tx - dx * r + dy * r, ty - dy * r + dx * r, col);
}

uint16_t tokenInk(uint8_t kind) {
    static const uint16_t kInk[3] = {INK_CIRCLE, INK_TRIANGLE, INK_SQUARE};
    return kInk[kind % 3U];
}

void drawTokenOutline(Adafruit_GFX &g, int cx, int cy, uint8_t kind, int r, uint16_t col) {
    switch (kind % 3U) {
    case 0:
        g.drawCircle(cx, cy, r, col);
        break;
    case 1:
        g.drawTriangle(cx, cy - r, cx - r, cy + r, cx + r, cy + r, col);
        break;
    default:
        g.drawRect(cx - r, cy - r, r * 2 + 1, r * 2 + 1, col);
        break;
    }
}

void drawToken(Adafruit_GFX &g, int cx, int cy, uint8_t kind, int r) {
    const uint16_t c = tokenInk(kind);
    drawTokenOutline(g, cx, cy, kind, r, c);
    if (r >= 5) {
        drawTokenOutline(g, cx, cy, kind, r - 1, c); // 2 px stroke for the falling ones
    }
}

void drawTwinkles(Adafruit_GFX &g, uint32_t syncMs, int count, uint16_t c1, uint16_t c2) {
    static const uint8_t kX[8] = {12, 148, 34, 126, 6, 154, 58, 102};
    static const uint8_t kY[8] = {24, 28, 42, 46, 76, 70, 20, 20};
    const uint32_t beat = syncMs / 300U;
    for (int i = 0; i < count && i < 8; ++i) {
        const uint32_t ph = (beat + static_cast<uint32_t>(i) * 3U) % 4U;
        if (ph == 3U) continue;
        drawSpark(g, kX[i], kY[i], ph == 1U ? 3 : 1, (i & 1) ? c1 : c2);
    }
}

int easeOut(int from, int to, uint32_t elapsed, uint32_t dur) {
    if (elapsed >= dur) return to;
    const float u = 1.0f - static_cast<float>(elapsed) / static_cast<float>(dur);
    return from + static_cast<int>(static_cast<float>(to - from) * (1.0f - u * u));
}

float progress01(uint32_t nowMs, uint32_t startMs, uint32_t durMs) {
    if (startMs == 0 || nowMs < startMs || durMs == 0 || nowMs - startMs >= durMs) {
        return (startMs != 0 && nowMs < startMs) ? 0.0f : 1.0f;
    }
    return static_cast<float>(nowMs - startMs) / static_cast<float>(durMs);
}
