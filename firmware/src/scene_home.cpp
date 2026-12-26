#include <Adafruit_GFX.h>

#include <algorithm>
#include <cmath>

#include "buddy_sprites.h"
#include "scenes.h"
#include "ui_draw.h"

BuddyLook myLook(const Frame &f) {
    BuddyLook look{};
    look.dna = &f.save.dna;
    look.stage = f.save.stage;
    look.pose = f.w.pose;
    look.gazeX = f.w.gazeX;
    look.clockMs = f.dance();
    look.shades = look.rainbow = f.showing(SecretId::CoolShadesParty);
    return look;
}

namespace {

// ---- Sky: follows the light in the real room ----

void drawSun(const Frame &f, int cx, int cy) {
    f.g.drawCircle(cx, cy, 6, INK_STAR);
    const float turn = static_cast<float>(f.now % 9600U) * 6.2831853f / 9600.0f;
    for (int i = 0; i < 8; ++i) {
        const float a = turn + static_cast<float>(i) * 0.7854f;
        const float r = breathOn(f.now) == ((i & 1) == 0) ? 12.0f : 10.0f;
        f.g.drawLine(cx + static_cast<int>(std::cos(a) * 8.0f), cy + static_cast<int>(std::sin(a) * 8.0f),
                     cx + static_cast<int>(std::cos(a) * r), cy + static_cast<int>(std::sin(a) * r), INK_STAR);
    }
}

void drawCloud(const Frame &f, int cx, int cy) {
    f.g.drawCircleHelper(cx, cy, 5, 0x3, INK_FAINT);
    f.g.drawCircleHelper(cx - 7, cy + 1, 4, 0x1, INK_FAINT);
    f.g.drawCircleHelper(cx + 7, cy + 1, 4, 0x2, INK_FAINT);
    f.g.drawFastHLine(cx - 11, cy + 2, 23, INK_FAINT);
}

// Every secret the child has found hangs in the night sky as a bright star.
void drawStars(const Frame &f) {
    static const uint8_t kX[SECRET_COUNT] = {44, 60, 77, 92, 108, 124, 140, 152, 8, 150, 6, 36};
    static const uint8_t kY[SECRET_COUNT] = {20, 30, 18, 27, 19, 29, 20, 34, 46, 50, 62, 34};
    for (int i = 0; i < SECRET_COUNT; ++i) {
        const bool found = (f.w.secretsMask & (1U << i)) != 0U;
        const bool wink = ((f.now / 300U + static_cast<uint32_t>(i) * 5U) % 16U) == 0U;
        if (found) {
            drawSpark(f.g, kX[i], kY[i], wink ? 3 : 1, INK_STAR);
        } else {
            f.g.drawPixel(kX[i], kY[i], wink ? INK_WHITE : INK_DIM);
        }
    }
}

void drawSky(const Frame &f) {
    const PetWorld &w = f.w;
    if (w.coPlayPeerCount >= 2U) {
        return; // the back row stands where the sky was
    }
    const bool friends = coPlayActive(w);
    // Some shows need the dark.
    const bool dark = f.showing(SecretId::MeteorShower) || f.showing(SecretId::FireflySpell) ||
                      f.showing(SecretId::FriendFireworks);
    // Heavenly bodies rise when the light in the room changes.
    const int rise = static_cast<int>((1.0f - progress01(f.now, w.skyChangedMs, 900U)) * 30.0f);
    const int sway = static_cast<int>(w.lean * 4.0f);
    const int drop = friends ? 17 : 0; // hang below the string of lights
    if (dark || w.sleeping || w.sky == SkyPhase::Night) {
        if (!friends || dark) drawStars(f);
        drawIcon(f.g, 16 + sway, 20 + rise + drop, ICON_MOON, INK_STAR);
        return;
    }
    if (w.sky == SkyPhase::Dusk) { // half a sun on the horizon
        const int cx = 20 + sway, cy = 44 + rise / 2 + drop / 2;
        f.g.drawCircleHelper(cx, cy, 7, 0x3, INK_WARN);
        f.g.drawFastHLine(cx - 15, cy, 31, INK_WARN);
        f.g.drawFastHLine(cx - 10, cy + 4, 21, INK_FAINT);
        f.g.drawFastHLine(cx - 6, cy + 8, 13, INK_FAINT);
        for (int i = 0; i < 4; ++i) {
            f.g.drawPixel(52 + i * 27, 19 + (i % 2) * 9, INK_DIM);
        }
        return;
    }
    drawSun(f, 12 + sway, 27 + rise + drop); // in the corner, clear of a Buddy with its arms up
    const int cx = static_cast<int>((f.now / 160U) % 210U) - 25;
    drawCloud(f, cx, 24 + drop);
}

// The little neighbour the Buddy keeps an eye on (gazeX follows the same curve).
void drawNeighbour(const Frame &f) {
    const PetWorld &w = f.w;
    const int x = 80 + static_cast<int>(std::sin(w.butterflyPhase) * 62.0f);
    const int y = 21 + static_cast<int>(std::cos(w.butterflyPhase * 0.7f) * 5.0f); // above everybody's head
    if (w.sky != SkyPhase::Day) { // a firefly in the evening
        const bool glow = ((f.now / 300U) % 4U) != 3U;
        drawSpark(f.g, x, y, glow ? 1 : 0, glow ? INK_ACCENT : INK_DIM);
        return;
    }
    const bool open = ((f.now / 150U) & 1U) == 0U;
    f.g.drawFastVLine(x, y - 1, 4, INK_WHITE);
    const int span = open ? 4 : 2;
    for (int side = -1; side <= 1; side += 2) {
        f.g.drawLine(x + side, y, x + side * span, y - 3, INK_CYAN);
        f.g.drawLine(x + side * span, y - 3, x + side * span, y, INK_CYAN);
        f.g.drawLine(x + side * span, y, x + side, y + 1, INK_CYAN);
        f.g.drawPixel(x + side * (span - 1), y + 2, INK_CYAN);
    }
}

// The garden grows with the stars the child has earned.
void drawGarden(const Frame &f) {
    static const uint8_t kX[8] = {7, 152, 17, 143, 2, 157, 26, 134};
    static const uint8_t kH[8] = {10, 12, 7, 8, 6, 7, 5, 5};
    const int blooms = std::min(8, f.save.stars / 4);
    const int sway = static_cast<int>(std::lround(f.w.lean * 2.0f)) + (breathOn(f.now) ? 0 : 1);
    for (int i = 0; i < 8; ++i) {
        const int x = kX[i], top = GROUND_Y - kH[i];
        if (i >= blooms) {
            f.g.drawLine(x, GROUND_Y - 1, x - 2, GROUND_Y - 4, INK_FAINT); // still just grass
            f.g.drawLine(x, GROUND_Y - 1, x + 2, GROUND_Y - 4, INK_FAINT);
            continue;
        }
        const uint16_t c = dimInk(paletteInk(static_cast<uint32_t>(i) * 3U));
        f.g.drawLine(x, GROUND_Y - 1, x + sway, top + 2, INK_FAINT);
        drawSpark(f.g, x + sway, top, 2, c);
        f.g.drawPixel(x + sway, top, INK_STAR);
    }
}

// ---- Friends ----

// String of lights between the friends: one bulb for every bit of fun had together.
void drawLights(const Frame &f) {
    const PetWorld &w = f.w;
    constexpr int kBulbs = 12;
    const int lit = static_cast<int>(w.interactionHeat * kBulbs / 96.0f);
    int px = 0, py = STATUS_LINE_Y + 1;
    for (int i = 0; i <= kBulbs; ++i) {
        const int x = i * 160 / kBulbs;
        const float u = static_cast<float>(i) / kBulbs;
        const int y = STATUS_LINE_Y + 1 + static_cast<int>(8.0f * 4.0f * u * (1.0f - u));
        f.g.drawLine(px, py, x, y, INK_FAINT);
        px = x;
        py = y;
    }
    for (int i = 0; i < kBulbs; ++i) {
        const float u = (static_cast<float>(i) + 0.5f) / kBulbs;
        const int x = static_cast<int>(u * 160.0f);
        const int y = STATUS_LINE_Y + 4 + static_cast<int>(8.0f * 4.0f * u * (1.0f - u));
        if (i >= lit) {
            f.g.drawCircle(x, y, 1, INK_FAINT);
            continue;
        }
        // In party mode the light runs along the string, on every console in the same place.
        const bool flash = w.heatLevel >= 2 && ((f.sync / BEAT_MS + static_cast<uint32_t>(i)) % 4U) == 0U;
        drawPip(f.g, x, y, true, flash ? INK_WHITE : paletteInk(static_cast<uint32_t>(i)));
        if (flash) f.g.drawCircle(x, y, 3, INK_WHITE);
    }
}

BuddyLook friendLook(const Frame &f, const BuddyDNA &dna, uint8_t stage, BuddyPose pose, int cx, int footY, int8_t gaze) {
    BuddyLook look{};
    look.cx = cx;
    look.footY = footY;
    look.dna = &dna;
    look.stage = stage;
    look.pose = (f.w.heatLevel >= 2 && pose == BuddyPose::IdleBreathe) ? BuddyPose::DancingSway : pose;
    look.gazeX = gaze;
    look.clockMs = f.dance();
    look.shades = look.rainbow = f.showing(SecretId::CoolShadesParty);
    return look;
}

struct Spot {
    int x, footY;
};

constexpr Spot BACK_ROW[2] = {{33, 64}, {127, 64}};
constexpr Spot CROWD[2] = {{18, 84}, {142, 84}}; // fourth and fifth console: just their faces

Spot friendSpot(const Frame &f, uint8_t slot) {
    if (f.w.coPlayPeerCount >= 2U) {
        return slot < 2U ? BACK_ROW[slot] : CROWD[(slot - 2U) & 1U];
    }
    // Walks in from the right while I step aside (buddyX: 80 -> 42).
    return Spot{118 + static_cast<int>(std::max(0.0f, f.w.buddyX - 42.0f) * 2.0f), GROUND_Y - 1};
}

void drawFriends(const Frame &f) {
    const PetWorld &w = f.w;
    if (w.coPlayPeerCount == 0) {
        const Spot s = friendSpot(f, 0);
        drawBuddy(f.g, friendLook(f, w.soloVisitorDna, w.soloVisitorStage, w.peerPose, s.x, s.footY, -2));
        return;
    }
    for (uint8_t k = 0; k < w.coPlayPeerCount; ++k) {
        const NearbyPeer &p = w.coPlayPeers[k];
        const Spot s = friendSpot(f, k);
        if (k < 2U) {
            drawBuddy(f.g, friendLook(f, p.dna, p.stage, w.coPlayPoses[k], s.x, s.footY, k == 0 && w.coPlayPeerCount > 1 ? 2 : -2));
        } else {
            const int hop = w.heatLevel >= 2 && ((f.sync / BEAT_MS + k) & 1U) ? 3 : 0;
            drawTextCentered(f.g, s.x, s.footY - 8 - hop, buddyBadge(p.dna), buddyInk(p.dna));
        }
        if (w.lastActorSlot == k && within(f.now, w.lastActorMs, 1500U)) { // "that was me!"
            const int half = 16 - static_cast<int>((f.now - w.lastActorMs) / 150U);
            f.g.drawFastHLine(s.x - half, s.footY + 1, half * 2 + 1, INK_ACCENT);
        }
    }
}

void drawGift(const Frame &f, int meX, int meFoot) {
    const FlyingGift &gift = f.w.flyingGift;
    if (!gift.active) {
        return;
    }
    const Spot s = friendSpot(f, gift.peerSlot);
    const float p = gift.incoming ? 1.0f - gift.progress : gift.progress;
    const auto at = [&](float u, int &x, int &y) {
        x = meX + static_cast<int>(static_cast<float>(s.x - meX) * u);
        y = meFoot - 16 + static_cast<int>(static_cast<float>(s.footY - meFoot) * u - std::sin(u * 3.14159f) * 34.0f);
    };
    int x, y;
    for (int k = 1; k <= 3; ++k) { // sparkling tail
        const float u = p + (gift.incoming ? 0.06f : -0.06f) * static_cast<float>(k);
        if (u < 0.0f || u > 1.0f) continue;
        at(u, x, y);
        f.g.drawPixel(x, y, tokenInk(gift.colorIdx));
        f.g.drawPixel(x + 1, y + 1, INK_STAR);
    }
    at(p, x, y);
    drawToken(f.g, x, y, gift.colorIdx, 5);
}

// ---- Alone, with a party next door ----

void drawPartyNextDoor(const Frame &f) {
    const PetWorld &w = f.w;
    if (w.socialJoined || w.ambientBuzzLevel == 0 || w.sleeping) {
        return;
    }
    const bool wild = w.ambientBuzzLevel >= 2U;
    const int step = static_cast<int>((f.now / 160U) % 4U);
    for (int k = 0; k < 3; ++k) { // sound waves coming in through the walls
        const int r = 4 + ((step + k) % 4) * 5;
        const uint16_t c = k == 0 ? INK_ACCENT : INK_DIM;
        f.g.drawCircleHelper(161, 60, r, 0x9, c);
        if (wild) f.g.drawCircleHelper(-2, 60, r, 0x6, c);
    }
    if (!wild) {
        return;
    }
    for (int i = 0; i < 3; ++i) {
        const int x = 150 - static_cast<int>((f.now / 20U + static_cast<uint32_t>(i) * 53U) % 150U);
        const int y = 16 + (i * 7 + static_cast<int>(f.now / 240U)) % 3 * 3;
        const Mini &m = w.ambientBuzzKind == AmbientBuzzKind::MusicJam ? MINI_MUSIC
                        : (i & 1)                                      ? MINI_HEART
                                                                       : MINI_FRIEND;
        drawMini(f.g, x, y, m, (i & 1) ? INK_HEART : INK_ACCENT);
    }
    drawTwinkles(f.g, f.sync, 6, INK_ACCENT, INK_STAR);
}

// ---- Bubbles ----

void bubbleFrame(const Frame &f, int x, int y, int w, int h, uint16_t c, int tailX, int tailY) {
    eraseRect(f.g, x, y, w, h);
    f.g.drawRoundRect(x, y, w, h, 5, c);
    const int sx = x + 6;
    f.g.drawCircle(sx - 3, y + h + 3, 2, c);
    f.g.drawCircle(tailX, tailY, 1, c);
}

// What it needs (coral), or what it is day-dreaming about (gold): a secret nobody has found yet.
void drawThought(const Frame &f) {
    const PetWorld &w = f.w;
    if (w.pose == BuddyPose::CoverEyes) {
        return;
    }
    const int bob = breathOn(f.now) ? 0 : 1;
    const uint8_t item = needCueDockIndex(w.needCue);
    if (item != 0xFF) {
        const bool friends = coPlayActive(w);
        const int x = friends ? 70 : 134;
        bubbleFrame(f, x, 19 + bob + (friends ? 10 : 0), 22, 19, INK_WARN, x - 2, 47 + (friends ? 10 : 0));
        drawIcon(f.g, x + 5, 22 + bob + (friends ? 10 : 0), *DOCK_ICONS[item], blinkOn(f.now) ? INK_WHITE : INK_WARN);
        return;
    }
    if (w.hintSecret == SecretId::None || f.now >= w.hintUntilMs) {
        return;
    }
    const int width = secretHintWidth(w.hintSecret) + 12;
    const int x = 156 - width;
    bubbleFrame(f, x, 17 + bob, width, 20, INK_STAR, x - 1, 45);
    drawSecretHint(f.g, w.hintSecret, x + 6, 21 + bob, f.now - w.hintStartMs, INK_STAR, f.sens);
}

// UP UP LEFT RIGHT LEFT RIGHT: once the child is on to something, the rest of the way shows.
void drawPartyCode(const Frame &f) {
    if (f.w.partyCodeStep < 3 || f.now - f.w.lastPartyCodeMs > 3000U) {
        return;
    }
    const SecretInfo &code = secretInfo(SecretId::CoolShadesParty);
    eraseRect(f.g, 46, 15, 68, 13);
    for (uint8_t i = 0; i < code.seqLen; ++i) {
        const uint16_t c = i < f.w.partyCodeStep                      ? INK_STAR
                           : i == f.w.partyCodeStep && blinkOn(f.now) ? INK_WHITE
                                                                      : INK_FAINT;
        drawArrow(f.g, 53 + i * 11, 21, code.seq[i], 3, c);
    }
}

// ---- Touches ----

void drawTouches(const Frame &f, int cx, int footY, int halfW) {
    const PetWorld &w = f.w;
    if (f.now < w.warmAuraUntilMs) { // warmth rising on both sides
        for (int side = -1; side <= 1; side += 2) {
            for (int k = 0; k < 2; ++k) {
                const int x = cx + side * (halfW + 4 + k * 6);
                const int up = static_cast<int>((f.now / 60U + static_cast<uint32_t>(k) * 7U) % 18U);
                for (int s = 0; s < 3; ++s) {
                    const int y = footY - 20 - up - s * 4;
                    f.g.drawLine(x + ((s & 1) ? 1 : -1), y, x + ((s & 1) ? -1 : 1), y - 3, INK_WARN);
                }
            }
        }
    }
    if (f.now < w.dandelionUntilMs) { // a knock sets dandelion seeds free
        const int age = static_cast<int>(2400U - std::min<uint32_t>(2400U, w.dandelionUntilMs - f.now));
        for (int i = 0; i < 8; ++i) {
            const int x = 14 + i * 19 + static_cast<int>(w.lean * static_cast<float>(age) * 0.01f) + (age / 120 + i) % 3;
            const int y = 100 - age / 28 - (i * 13) % 26;
            if (y < STATUS_LINE_Y + 6) continue;
            f.g.drawFastVLine(x, y, 4, INK_DIM);
            f.g.drawLine(x, y, x - 2, y - 2, INK_WHITE);
            f.g.drawLine(x, y, x + 2, y - 2, INK_WHITE);
            f.g.drawPixel(x, y - 3, INK_WHITE);
        }
    }
}

// The shell flies apart and light pours out.
void drawHatchBurst(const Frame &f, int cx, int cy) {
    if (!within(f.now, f.w.hatchedMs, HATCH_REVEAL_MS)) {
        return;
    }
    const int e = static_cast<int>(f.now - f.w.hatchedMs);
    for (int i = 0; i < 3; ++i) {
        const int r = e / 11 - i * 16;
        if (r > 4) f.g.drawCircle(cx, cy, r, i == 0 ? INK_WHITE : INK_STAR);
    }
    for (int i = 0; i < 10; ++i) {
        const float a = static_cast<float>(i) * 0.6283f + 0.3f;
        const float r = 24.0f + static_cast<float>(e) * 0.06f;
        const int x = cx + static_cast<int>(std::cos(a) * r);
        const int y = cy + static_cast<int>(std::sin(a) * r * 0.7f) + e * e / 60000;
        const int k = (i + e / 120) & 1 ? 4 : -4; // tumbling shards
        f.g.drawTriangle(x - 4, y + k, x + 4, y, x, y - k, INK_WHITE);
    }
}

} // namespace

void drawHomeScene(const Frame &f) {
    const PetWorld &w = f.w;
    const bool friends = coPlayActive(w);
    const bool crowd = w.coPlayPeerCount >= 2U;
    const bool giant = f.now < w.giantUntilMs;

    BuddyLook me = myLook(f);
    me.cx = static_cast<int>(w.buddyX);
    me.footY = GROUND_Y - 1;
    // A baby is small; it fills the stage once it has grown, or when it lives on its own.
    me.scale = friends ? 1 : (!w.socialJoined || f.save.stage > static_cast<uint8_t>(GrowthStage::Baby)) ? 2 : 1;
    if (giant) me.scale = friends ? 2 : 3;
    if (crowd) me.cx = 80;
    const int halfW = 33 * me.scale, midY = me.footY - 18 * me.scale;

    drawSky(f);
    if (friends && !w.sleeping) {
        drawLights(f);
    }
    drawGround(f, GROUND_Y);
    drawGarden(f);
    drawSecretBehind(f, me.cx, midY);
    if (!w.sleeping && !friends && w.activeSecret == SecretId::None && w.ambientBuzzLevel == 0) {
        drawNeighbour(f);
    }
    drawPartyNextDoor(f);
    if (friends) {
        drawFriends(f);
    }
    drawBuddy(f.g, me);
    drawHatchBurst(f, me.cx, midY);
    drawTouches(f, me.cx, me.footY, std::min(halfW, 62));
    drawGift(f, me.cx, me.footY);
    drawRisingHearts(f, me.cx, std::max(18, me.footY - 40 * me.scale), 9 * std::min<int>(me.scale, 2));
    drawSecretFront(f);
    if (w.heatLevel >= 2 && w.activeSecret == SecretId::None) {
        drawTwinkles(f.g, f.sync, 8, INK_ACCENT, INK_STAR);
    }
    if (w.sleeping) { // lights out: no bars, nothing to press
        drawStickerCard(f);
        return;
    }
    if (w.activeSecret == SecretId::None) {
        drawThought(f);
    }
    drawPartyCode(f);
    drawStickerCard(f);
    drawStatusBar(f);
    if (w.socialHoldPct > 0) {
        drawSocialHold(f);
    } else {
        drawDock(f);
    }
}
