#include <Adafruit_GFX.h>

#include <algorithm>
#include <cmath>

#include "buddy_sprites.h"
#include "scenes.h"
#include "ui_draw.h"

namespace {

// The order, left to right. Eaten ones turn into ticks, the next one hops.
void drawOrder(const Frame &f) {
    const PetWorld &w = f.w;
    Adafruit_GFX &g = f.g;
    const int step = 22;
    const int x0 = 80 - (w.targetBerryCount - 1) * step / 2;
    for (int i = 0; i < w.targetBerryCount && i < MAX_ORDER_LEN; ++i) {
        const int x = x0 + i * step;
        if (i < w.fedBerryCount) {
            drawTokenOutline(g, x, 7, w.order[i], 5, INK_FAINT);
            g.drawLine(x - 2, 7, x - 1, 9, INK_ACCENT);
            g.drawLine(x - 1, 9, x + 3, 4, INK_ACCENT);
        } else if (i == w.fedBerryCount) {
            const int hop = blinkOn(f.now) ? 1 : 0;
            drawToken(g, x, 7 - hop, w.targetBerryColor, 5);
            g.drawFastHLine(x - 5, 13, 11, INK_WHITE);
        } else {
            drawTokenOutline(g, x, 7, w.order[i], 4, dimInk(tokenInk(w.order[i])));
        }
    }
    g.drawFastHLine(0, GAME_BAR_LINE_Y, 160, INK_FAINT);
}

// One ... two ... three! The number itself pops out of the mouth.
void drawCount(const Frame &f) {
    const PetWorld &w = f.w;
    if (w.fedBerryCount == 0 || !within(f.now, w.feedCaughtMs, 900U)) {
        return;
    }
    const int e = static_cast<int>(f.now - w.feedCaughtMs);
    const int x = std::clamp(static_cast<int>(w.feedCaughtX), 28, 132);
    const int y = 52 - e / 45;
    drawDigit(f.g, x, y, w.fedBerryCount, INK_WHITE, 3);
    const int r = 16 + e / 50;
    for (int i = 0; i < 6; ++i) {
        const float a = static_cast<float>(i) * 1.0472f + static_cast<float>(e) * 0.002f;
        drawSpark(f.g, x + static_cast<int>(std::cos(a) * static_cast<float>(r)),
                  y + 10 + static_cast<int>(std::sin(a) * static_cast<float>(r)), 1, INK_STAR);
    }
}

} // namespace

void drawFeedScene(const Frame &f) {
    const PetWorld &w = f.w;
    Adafruit_GFX &g = f.g;
    const bool party = w.feedCelebrateUntilMs != 0;
    const bool giant = f.now < w.giantUntilMs;
    const int bx = static_cast<int>(w.buddyX);

    drawGround(f, GROUND_Y);
    drawSecretBehind(f, bx, 84);

    BuddyLook me = myLook(f);
    me.cx = bx;
    me.footY = GROUND_Y - 1;
    me.scale = giant ? 2 : 1;
    if (within(f.now, w.feedJumpMs, 450U)) {
        const float u = static_cast<float>(f.now - w.feedJumpMs) / 450.0f;
        me.lift = static_cast<int>(std::sin(u * 3.14159f) * 16.0f);
        g.drawFastHLine(bx - 14, GROUND_Y + 1, 29, INK_DIM); // shadow stays on the ground
    }
    drawBuddy(g, me);

    if (!party) {
        for (const FallingBerry &b : w.berries) {
            if (!b.active || b.y < 20.0f) continue;
            const int x = static_cast<int>(b.x), y = static_cast<int>(b.y);
            drawToken(g, x, y, b.colorIdx, 6);
            if (b.bounceUntilMs != 0) { // "boing"
                g.drawFastHLine(x - 9, y + 9, 4, INK_DIM);
                g.drawFastHLine(x + 6, y + 9, 4, INK_DIM);
            }
        }
        if (w.golden.active) {
            const int x = static_cast<int>(w.golden.x), y = static_cast<int>(w.golden.y);
            drawIcon(g, x - 6, y - 6, ICON_FOOD, INK_STAR);
            const float a = static_cast<float>(f.now) * 0.006f;
            for (int i = 0; i < 3; ++i) {
                const float b = a + static_cast<float>(i) * 2.094f;
                drawSpark(g, x + static_cast<int>(std::cos(b) * 11.0f), y + static_cast<int>(std::sin(b) * 11.0f), 1, INK_WHITE);
            }
        }
    } else {
        drawTwinkles(g, f.now, 8, INK_STAR, INK_ACCENT);
    }
    drawRisingHearts(f, bx, 58, 9);
    drawCount(f);
    drawSecretFront(f);
    drawOrder(f);

    // Controls: left, right, and A to jump.
    const bool jumping = within(f.now, w.feedJumpMs, 450U);
    drawArrow(g, 46, 120, 0, 4, INK_DIM);
    drawArrow(g, 114, 120, 2, 4, INK_DIM);
    drawButtonRing(g, 80, 120, 'A', jumping ? INK_WHITE : f.ink, jumping ? 7 : 6);
    drawStickerCard(f);
}
