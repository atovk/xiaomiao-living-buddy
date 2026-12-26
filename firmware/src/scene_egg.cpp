#include <Adafruit_GFX.h>

#include <cmath>

#include "scenes.h"
#include "ui_draw.h"

namespace {

// Zigzag cracks in shell coordinates (percent of the half axes, y up from the middle).
struct Crack {
    int8_t pts[6][2];
    uint8_t n;
};
constexpr Crack CRACKS[5] = {
    {{{-14, 92}, {-4, 70}, {-20, 52}, {-8, 34}}, 4},
    {{{70, 60}, {44, 48}, {52, 26}, {26, 16}, {34, -4}}, 5},
    {{{-98, 4}, {-70, 14}, {-58, -6}, {-34, 6}, {-22, -14}}, 5},
    {{{-22, -14}, {-4, 4}, {10, -14}, {34, -4}}, 4},
    {{{98, -10}, {76, 0}, {62, -20}, {48, -4}, {34, -4}}, 5},
};

} // namespace

void drawEggShell(Adafruit_GFX &g, int cx, int footY, int halfW, int halfH, float leanRad, uint8_t cracks,
                  uint16_t col) {
    const float c = std::cos(leanRad), s = std::sin(leanRad);
    // Rolls on its base instead of spinning around its middle.
    const auto place = [&](float ux, float uy, int &px, int &py) {
        const float x = ux * static_cast<float>(halfW);
        const float y = (uy + 1.0f) * static_cast<float>(halfH); // height above the ground
        px = cx + static_cast<int>(std::lround(x * c + y * s));
        py = footY - static_cast<int>(std::lround(y * c - x * s * 0.3f));
    };
    constexpr int kSegments = 28;
    int x0 = 0, y0 = 0;
    for (int i = 0; i <= kSegments; ++i) {
        const float a = static_cast<float>(i) * 6.2831853f / kSegments;
        const float uy = std::sin(a);
        const float ux = std::cos(a) * (1.0f - 0.17f * uy); // narrower at the top
        int x1, y1;
        place(ux, uy, x1, y1);
        if (i > 0) {
            g.drawLine(x0, y0, x1, y1, col);
            if (halfH > 24) {
                g.drawLine(x0 + 1, y0, x1 + 1, y1, col);
            }
        }
        x0 = x1;
        y0 = y1;
    }
    for (uint8_t k = 0; k < cracks && k < 5; ++k) {
        for (uint8_t i = 1; i < CRACKS[k].n; ++i) {
            int ax, ay, bx, by;
            place(CRACKS[k].pts[i - 1][0] / 100.0f, CRACKS[k].pts[i - 1][1] / 100.0f, ax, ay);
            place(CRACKS[k].pts[i][0] / 100.0f, CRACKS[k].pts[i][1] / 100.0f, bx, by);
            g.drawLine(ax, ay, bx, by, INK_STAR);
        }
    }
}

void drawEggScene(const Frame &f) {
    Adafruit_GFX &g = f.g;
    const PetWorld &w = f.w;
    constexpr int kCx = 80, kFoot = 103, kHalfW = 32, kHalfH = 42;

    // Rocks by itself, leans with the console, and jumps when it is touched.
    const float jolt = 1.0f - progress01(f.now, w.lastEggTapMs, 420U);
    const float rad = f.sens.rollDeg * 0.006f + std::sin(static_cast<float>(f.now) * 0.0026f) * 0.045f +
                      std::sin(static_cast<float>(f.now) * 0.05f) * 0.13f * jolt;
    drawEggShell(g, kCx, kFoot, kHalfW, kHalfH, rad, w.eggTaps, INK_WHITE);

    // A heartbeat: somebody is in there.
    const int mx = kCx + static_cast<int>(rad * 40.0f);
    const bool beat = (f.now % 1600U) < 220U || ((f.now % 1600U) > 340U && (f.now % 1600U) < 520U);
    if (w.eggTaps < 3) {
        drawHeart(g, mx, kFoot - 38, beat ? INK_HEART : INK_FAINT);
    } else { // through the cracks you can already see its eyes
        const bool shut = (f.now % 2400U) > 2250U;
        for (int side = -1; side <= 1; side += 2) {
            const int ex = mx + side * 9, ey = kFoot - 27;
            if (shut) {
                g.drawFastHLine(ex - 3, ey, 7, INK_WHITE);
            } else {
                g.drawCircle(ex, ey, 4, INK_WHITE);
                g.drawCircle(ex + static_cast<int>(f.w.lean * 2.0f), ey, 1, INK_WHITE);
            }
        }
    }
    if (jolt > 0.0f && w.lastEggTapMs != 0) {
        const int r = 40 + static_cast<int>((1.0f - jolt) * 14.0f);
        for (int i = 0; i < 6; ++i) {
            const float a = 3.4f + static_cast<float>(i) * 0.5f;
            drawSpark(g, kCx + static_cast<int>(std::cos(a) * static_cast<float>(r)),
                      kFoot - 44 + static_cast<int>(std::sin(a) * static_cast<float>(r)), 2, INK_STAR);
        }
    }

    // Nest.
    drawGround(f, 105);
    for (int i = 0; i < 6; ++i) {
        const int x = 42 + i * 15;
        g.drawLine(x, 107, x + 5, 104, INK_DIM);
        g.drawLine(x + 5, 107, x, 104, INK_DIM);
    }

    drawPipRow(g, 80, 119, 11, 5, w.eggTaps, INK_STAR);
    if (!f.sens.imuOnline) {
        const bool down = (f.now % BLINK_MS) < 160U;
        drawButtonRing(g, 22, 118, 'A', INK_WHITE, down ? 6 : 7);
        return;
    }
    // Two ways to help, shown in turns: press A, or shake the console.
    const bool showA = blinkOn(f.now);
    drawButtonRing(g, 22, 118, 'A', showA ? INK_WHITE : INK_FAINT, 7);
    const int wob = showA ? 0 : (((f.now / 80U) & 1U) ? 2 : -2);
    drawIcon(g, 132 + wob, 112, ICON_CONSOLE, showA ? INK_FAINT : INK_WHITE);
}
