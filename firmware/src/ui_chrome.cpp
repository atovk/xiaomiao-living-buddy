// Everything that frames a scene: status bar, dock, hold-to-leave band, screen wipe.
#include <Adafruit_GFX.h>

#include <algorithm>
#include <cmath>

#include "scenes.h"
#include "ui_draw.h"

namespace {

uint8_t threeSteps(uint8_t pct) {
    return pct >= 75 ? 3 : pct >= 42 ? 2 : 1;
}

} // namespace

void drawStatusBar(const Frame &f) {
    Adafruit_GFX &g = f.g;
    const uint8_t full = threeSteps(f.save.fullness);
    const uint8_t happy = threeSteps(f.save.happiness);
    drawMini(g, 3, 2, MINI_FOOD, full <= 1 ? INK_WARN : INK_DIM);
    drawPipRow(g, 23, 5, 7, 3, full, full <= 1 ? INK_WARN : INK_WHITE);
    drawMini(g, 44, 2, MINI_HEART, happy <= 1 ? INK_WARN : INK_DIM);
    drawPipRow(g, 64, 5, 7, 3, happy, happy <= 1 ? INK_WARN : INK_WHITE);

    if (!f.w.socialJoined) {
        // Not joining in: crossed-out friends, blinking when something lively goes on nearby.
        const bool alert = f.w.ambientBuzzLevel > 0 && blinkOn(f.now);
        drawMini(g, 149, 2, MINI_FRIEND, alert ? INK_ACCENT : INK_FAINT);
        g.drawLine(148, 9, 156, 1, INK_DIM);
    } else if (f.closePeers > 0) {
        const bool greeting = f.w.hasLiveBlePeer && f.now < f.w.coPlayGreetingUntilMs;
        const bool crest = greeting ? (f.sync % 300U) < 155U   // the fast greeting flash of the LED
                                    : (f.sync % 4800U) < 3200U; // its slow breath afterwards
        drawMini(g, 149, 2, MINI_FRIEND, crest ? INK_ACCENT : INK_DIM);
        for (int i = 0; i < f.closePeers && i < 4; ++i) {
            drawPip(g, 141 - i * 7, 5, true, INK_ACCENT);
        }
    } else if (f.radar) {
        const uint32_t ph = f.sync % 1600U; // double ping, in step with the LED
        drawMini(g, 149, 2, MINI_FRIEND, (ph < 140U || (ph >= 240U && ph < 380U)) ? INK_WHITE : INK_FAINT);
    }
    g.drawFastHLine(0, STATUS_LINE_Y, 160, INK_FAINT);
}

void drawDock(const Frame &f) {
    Adafruit_GFX &g = f.g;
    const PetWorld &w = f.w;
    g.drawFastHLine(0, DOCK_LINE_Y, 160, INK_FAINT);

    const uint8_t needIdx = needCueDockIndex(w.needCue);
    const bool invited = w.bandInviteUntilMs != 0 && f.now < w.bandInviteUntilMs;
    const bool friendsHere = coPlayActive(w);
    const float glide = progress01(f.now, w.dockMovedMs, DOCK_GLIDE_MS);

    for (int i = 0; i < DOCK_COUNT; ++i) {
        uint16_t c = INK_DIM;
        if (i == DOCK_FRIENDS && friendsHere) c = INK_ACCENT;
        if (i == w.dockIdx) c = f.ink;
        if (blinkOn(f.now)) {
            if (i == needIdx) c = INK_WARN;
            if (i == DOCK_MUSIC && invited) c = INK_ACCENT;
        }
        const int hop = (i == w.dockIdx && glide < 1.0f) ? 1 : 0;
        drawMini(g, dockIconX(i) - 3, DOCK_ICON_Y - hop, *DOCK_MINIS[i], c);
    }
    const int from = dockIconX(w.dockPrevIdx), to = dockIconX(w.dockIdx);
    const int ux = easeOut(from, to, static_cast<uint32_t>(glide * DOCK_GLIDE_MS), DOCK_GLIDE_MS);
    g.drawFastHLine(ux - 5, 127, 11, f.ink);

    if (within(f.now, w.dockActivatedMs, DOCK_RING_MS)) {
        const uint32_t e = f.now - w.dockActivatedMs;
        g.drawCircle(to, DOCK_ICON_Y + 3, 4 + static_cast<int>(e * 9U / DOCK_RING_MS), e < 150U ? INK_WHITE : f.ink);
    } else if (within(f.now, w.dockMovedMs, DOCK_LABEL_MS)) {
        // The icon you just picked, big enough for small eyes, in a bubble over the dock.
        const uint32_t e = f.now - w.dockMovedMs;
        const int lift = easeOut(0, 21, e, 120U);
        const int y = DOCK_LINE_Y - lift;
        eraseRect(g, to - 10, y, 21, lift);
        g.drawRoundRect(to - 10, y, 21, 19, 4, f.ink);
        if (lift >= 19) {
            drawIcon(g, to - 6, y + 4, *DOCK_ICONS[w.dockIdx], INK_WHITE);
            g.drawPixel(to, y + 19, f.ink);
        }
    }
}

// Holding B (leave) or A (come back) for 5 s: a line closes in along the bottom and the friends
// icon is being crossed out, or freed.
void drawSocialHold(const Frame &f) {
    Adafruit_GFX &g = f.g;
    const int pct = f.w.socialHoldPct;
    const bool joining = f.w.socialHoldJoining;
    const uint16_t c = joining ? INK_ACCENT : INK_WHITE;
    eraseRect(g, 0, DOCK_LINE_Y, 160, 128 - DOCK_LINE_Y);
    g.drawFastHLine(0, DOCK_LINE_Y, 160, INK_FAINT);
    drawMini(g, 77, DOCK_ICON_Y - 1, MINI_FRIEND, joining ? INK_ACCENT : INK_DIM);
    const int slash = joining ? 9 * (100 - pct) / 100 : 9 * pct / 100;
    if (slash > 0) {
        g.drawLine(76, 126, 76 + slash, 126 - slash, joining ? INK_DIM : INK_WHITE);
    }
    const int half = 70 * pct / 100;
    g.drawFastHLine(80 - half, 127, half * 2 + 1, c);
    g.drawFastHLine(80 - half, 126, std::min(half, 3), c);
    g.drawFastHLine(80 + half - std::min(half, 3) + 1, 126, std::min(half, 3), c);
}

// Entering: the new screen opens like curtains from the dock icon that was picked.
// Leaving: curtains close in on the icon it came from.
void drawScreenWipe(const Frame &f) {
    const PetWorld &w = f.w;
    if (!within(f.now, w.modeChangedMs, MODE_WIPE_MS)) {
        return;
    }
    Adafruit_GFX &g = f.g;
    const uint32_t e = f.now - w.modeChangedMs;
    const int ox = w.modeOriginX;
    if (!w.modeLeaving) {
        const int l = easeOut(ox - 6, 0, e, MODE_WIPE_MS);
        const int r = easeOut(ox + 6, 159, e, MODE_WIPE_MS);
        if (l > 0) eraseRect(g, 0, 0, l, 128);
        if (r < 159) eraseRect(g, r + 1, 0, 159 - r, 128);
        g.drawFastVLine(l, 0, 128, f.ink);
        g.drawFastVLine(r, 0, 128, f.ink);
    } else {
        const int l = easeOut(0, ox, e, MODE_WIPE_MS);
        const int r = easeOut(159, ox, e, MODE_WIPE_MS);
        if (r > l) eraseRect(g, l, 0, r - l + 1, 128);
        g.drawFastVLine(l, 0, 128, f.ink);
        g.drawFastVLine(r, 0, 128, f.ink);
    }
}

// Dashed ground that slides a little with the tilt of the console.
void drawGround(const Frame &f, int y) {
    const int shift = static_cast<int>(std::lround(f.w.lean * 9.0f));
    for (int x = -16 + ((shift % 16) + 16) % 16; x < 160; x += 16) {
        f.g.drawFastHLine(std::max(x, 0), y, std::min(10, x + 10), INK_FAINT);
    }
}

void drawRisingHearts(const Frame &f, int cx, int topY, int spread) {
    if (f.now >= f.w.heartBurstUntilMs) {
        return;
    }
    for (int i = 0; i < 5; ++i) {
        const int phase = static_cast<int>((f.now / 40U + static_cast<uint32_t>(i) * 13U) % 40U);
        const int y = topY + 22 - phase;
        if (y < STATUS_LINE_Y + 5) {
            continue;
        }
        const int x = cx + (i - 2) * spread + static_cast<int>(std::sin(static_cast<float>(phase + i * 5) * 0.35f) * 3.0f);
        drawHeart(f.g, x, y, (i & 1) ? INK_HEART : INK_WARN);
    }
}
