// "Me": card, sticker book, friends wall - and the start-over screen.
#include <Adafruit_GFX.h>

#include <algorithm>
#include <iterator>

#include "buddy_sprites.h"
#include "scenes.h"
#include "songbook.h"
#include "ui_draw.h"

namespace {

// Egg -> baby -> grown -> star, with a heart walking along as stars come in.
void drawGrowth(const Frame &f, int y) {
    Adafruit_GFX &g = f.g;
    constexpr int kX0 = 34, kX1 = 80, kX2 = 126;
    constexpr int kChild = 14, kStar = 36; // see stageForStars()
    const int s = std::min<int>(f.save.stars, kStar);
    const int at = s < kChild ? kX0 + (kX1 - kX0) * s / kChild : kX1 + (kX2 - kX1) * (s - kChild) / (kStar - kChild);
    for (int x = kX0; x < kX2; x += 4) {
        g.drawFastHLine(x, y, x < at ? 3 : 1, x < at ? f.ink : INK_DIM);
    }
    eraseRect(g, kX0 - 5, y - 6, 11, 13);
    eraseRect(g, kX1 - 5, y - 6, 11, 13);
    eraseRect(g, kX2 - 8, y - 7, 17, 15);
    g.drawEllipse(kX0, y, 4, 5, INK_WHITE);
    drawHeart(g, kX1, y, s >= kChild ? INK_HEART : INK_FAINT);
    drawIcon(g, kX2 - 6, y - 6, ICON_STAR, s >= kStar ? INK_STAR : INK_FAINT);
    if (s < kStar) {
        g.drawTriangle(at, y - 4, at - 3, y - 8, at + 3, y - 8, INK_WHITE);
    }
}

void drawCard(const Frame &f) {
    Adafruit_GFX &g = f.g;
    BuddyLook me = myLook(f);
    me.cx = 80;
    me.footY = 86;
    me.scale = 2;
    drawBuddy(g, me);
    drawGrowth(f, 98);

    // The instrument it was born with, and how loud it plays it.
    drawIcon(g, 8, 110, *INSTRUMENT_ICONS[buddyChordTimbre(f.save.dna)], f.ink);
    drawArrow(g, 117, 116, PAD_UP, 3, blinkOn(f.now) ? INK_WHITE : INK_DIM);
    drawIcon(g, 126, 110, ICON_SPEAKER, INK_WHITE);
    for (int i = 0; i < 3; ++i) {
        const int h = 4 + i * 3;
        g.drawRect(141 + i * 5, 121 - h, 3, h, i < volumeBars(f.save.volumeMode) ? INK_WHITE : INK_FAINT);
    }
}

void drawStickers(const Frame &f) {
    Adafruit_GFX &g = f.g;
    const PetWorld &w = f.w;
    for (int i = 0; i < SECRET_COUNT; ++i) {
        const int cx = 26 + (i % STICKER_COLS) * 36, cy = 14 + (i / STICKER_COLS) * 26;
        const bool found = (w.secretsMask & (1U << i)) != 0U;
        const bool here = i == w.stickerCursor;
        if (found) {
            drawIcon(g, cx - 6, cy - 6, *SECRET_ICONS[i], here ? INK_WHITE : paletteInk(static_cast<uint32_t>(i)));
        } else { // an empty place in the book
            for (int k = 0; k < 4; ++k) {
                g.drawFastHLine(cx - 7 + k * 4, cy - 7, 2, INK_FAINT);
                g.drawFastHLine(cx - 7 + k * 4, cy + 7, 2, INK_FAINT);
                g.drawFastVLine(cx - 7, cy - 7 + k * 4, 2, INK_FAINT);
                g.drawFastVLine(cx + 7, cy - 7 + k * 4, 2, INK_FAINT);
            }
        }
        if (here) {
            const int r = 11 + (blinkOn(f.now) ? 0 : 1);
            g.drawRoundRect(cx - r, cy - r, r * 2 + 1, r * 2 + 1, 5, f.ink);
        }
    }

    // Below: how to find the one under the cursor, or A to see its show again.
    const SecretId id = static_cast<SecretId>(w.stickerCursor + 1U);
    g.drawFastHLine(20, 86, 120, INK_FAINT);
    if ((w.secretsMask & secretBit(id)) != 0U) {
        drawButtonRing(g, 62, 101, 'A', blinkOn(f.now) ? INK_WHITE : INK_DIM, 7);
        g.drawTriangle(76, 97, 76, 105, 82, 101, INK_ACCENT);
        drawIcon(g, 92, 95, *SECRET_ICONS[w.stickerCursor], INK_STAR);
    } else {
        const int width = secretHintWidth(id);
        const uint32_t t = f.now - (w.stickerCursorMs ? w.stickerCursorMs : w.mePageMs);
        drawSecretHint(g, id, 80 - width / 2, 95, t, INK_STAR, f.sens);
    }
}

void drawFriendsWall(const Frame &f) {
    Adafruit_GFX &g = f.g;
    const PetWorld &w = f.w;
    const bool nobody = std::none_of(std::begin(f.save.friends), std::end(f.save.friends),
                                     [](const FriendRecord &r) { return r.valid; });
    if (nobody) { // this is how friends are made: bring two consoles together
        const int d = 34 - static_cast<int>(std::min<uint32_t>(20U, (f.now / 60U) % 34U));
        drawIcon(g, 80 - d - 12, 50, ICON_CONSOLE, INK_WHITE, 2);
        drawIcon(g, 80 + d - 12, 50, ICON_CONSOLE, INK_ACCENT, 2);
        if (d <= 16) {
            drawHeart(g, 80, 38, INK_HEART);
            drawHeart(g, 68, 43, INK_HEART);
            drawHeart(g, 92, 43, INK_HEART);
        }
        return;
    }
    for (size_t i = 0; i < MAX_SAVED_FRIENDS; ++i) {
        const int col = static_cast<int>(i) % 2, row = static_cast<int>(i) / 2;
        const int cx = col == 0 ? 40 : 120, cy = 16 + row * 26;
        const FriendRecord &r = f.save.friends[i];
        if (!r.valid) {
            g.drawCircle(cx, cy, 5, INK_FAINT);
            continue;
        }
        const BuddyDNA dna = unpackBuddyDna(r.dnaPacked);
        const bool here = std::any_of(w.coPlayPeers, w.coPlayPeers + w.coPlayPeerCount,
                                      [&](const NearbyPeer &p) { return p.deviceId24 == r.deviceId24; });
        const int hop = here && blinkOn(f.now) ? 2 : 0;
        drawTextCentered(g, cx, cy - 6 - hop, buddyBadge(dna), buddyInk(dna));
        // Hearts for how often they met; a green ground line for "right here, right now".
        const int meets = std::min<int>(3, r.meetCount);
        for (int k = 0; k < meets; ++k) {
            drawHeart(g, cx - (meets - 1) * 5 + k * 10, cy + 7, INK_HEART);
        }
        if (here) g.drawFastHLine(cx - 20, cy + 13, 41, INK_ACCENT);
    }
}

} // namespace

void drawMeScene(const Frame &f) {
    Adafruit_GFX &g = f.g;
    const PetWorld &w = f.w;
    switch (w.mePage) {
    case ME_PAGE_STICKERS:
        drawStickers(f);
        break;
    case ME_PAGE_FRIENDS:
        drawFriendsWall(f);
        break;
    default:
        drawCard(f);
        break;
    }
    if (within(f.now, w.mePageMs, 140U)) { // page turn: a line sweeps across
        const int e = static_cast<int>(f.now - w.mePageMs);
        const bool right = w.mePage == (w.mePrevPage + 1U) % ME_PAGE_COUNT;
        const int x = right ? 160 - e * 160 / 140 : e * 160 / 140;
        if (right) {
            eraseRect(g, 0, 0, std::clamp(x, 0, 160), 128);
        } else {
            eraseRect(g, std::clamp(x, 0, 160), 0, 160 - std::clamp(x, 0, 160), 128);
        }
        g.drawFastVLine(std::clamp(x, 0, 159), 0, 128, f.ink);
    }
    drawPipRow(g, 80, 124, 9, ME_PAGE_COUNT, 0, INK_FAINT);
    drawPip(g, 71 + w.mePage * 9, 124, true, INK_WHITE);
    drawArrow(g, 4, 60, PAD_LEFT, 3, INK_DIM);
    drawArrow(g, 155, 60, PAD_RIGHT, 3, INK_DIM);

    if (w.resetHoldPct > 0) { // LEFT + B: the egg fills up
        eraseRect(g, 52, 34, 56, 56);
        g.drawRoundRect(52, 34, 56, 56, 6, INK_WARN);
        drawEggShell(g, 80, 80, 14, 18, 0.0f, 0, INK_WHITE);
        g.drawFastHLine(56, 85, 48 * w.resetHoldPct / 100, INK_WARN);
        g.drawFastHLine(56, 86, 48 * w.resetHoldPct / 100, INK_WARN);
    }
}

// Keep the Buddy (B) or start over with a new egg (A)?
void drawResetScene(const Frame &f) {
    Adafruit_GFX &g = f.g;
    BuddyLook me = myLook(f);
    me.cx = 40;
    me.footY = 70;
    me.pose = BuddyPose::WavingFriend;
    drawBuddy(g, me);
    drawEggShell(g, 120, 70, 15, 20, 0.0f, 0, INK_WHITE);
    g.drawFastVLine(80, 24, 80, INK_FAINT);
    drawButtonRing(g, 40, 94, 'B', blinkOn(f.now) ? INK_ACCENT : INK_WHITE, 9);
    drawHeart(g, 60, 94, INK_HEART);
    drawButtonRing(g, 120, 94, 'A', INK_WARN, 9);
}
