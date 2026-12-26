// The twelve secret shows, the card for a new sticker, and the pictograms that hint at them.
#include <Adafruit_GFX.h>

#include <algorithm>
#include <cmath>

#include "buddy_sprites.h"
#include "scenes.h"
#include "songbook.h"
#include "ui_draw.h"

namespace {

float sinf01(uint32_t t, uint32_t period) { // sine that starts over exactly every `period` ms
    return std::sin(static_cast<float>(t % period) * 6.2831853f / static_cast<float>(period));
}

// ---- Behind the Buddy ----

void meteorShower(const Frame &f, uint32_t t) {
    for (int i = 0; i < 9; ++i) {
        const int p = static_cast<int>((t / 9U + static_cast<uint32_t>(i) * 47U) % 210U);
        const int x = 176 - p + (i * 37) % 60 - 20;
        const int y = 14 + (i * 23) % 40 + p / 2 - 20;
        const int len = 8 + (i % 3) * 5;
        const uint16_t c = (i % 3 == 0) ? INK_CYAN : (i % 3 == 1) ? INK_STAR : INK_WHITE;
        if (y > 110) continue;
        f.g.drawLine(x + 3, y - 2, x + 3 + len, y - 2 - len / 2, dimInk(c));
        drawSpark(f.g, x, y, (i % 3 == 0) ? 3 : 2, c);
    }
}

void supernova(const Frame &f, int cx, int cy, uint32_t t) {
    for (int i = 0; i < 4; ++i) {
        const int r = 14 + static_cast<int>((t / 12U + static_cast<uint32_t>(i) * 26U) % 104U);
        f.g.drawCircle(cx, cy, r, paletteInk(static_cast<uint32_t>(i) + t / 1200U));
    }
    for (int i = 0; i < 12; ++i) {
        const float a = static_cast<float>(i) * 0.5236f + static_cast<float>(t) * 0.0009f;
        const float r0 = 44.0f + 6.0f * sinf01(t, 600U), r1 = r0 + ((i & 1) ? 22.0f : 12.0f);
        f.g.drawLine(cx + static_cast<int>(std::cos(a) * r0), cy + static_cast<int>(std::sin(a) * r0),
                     cx + static_cast<int>(std::cos(a) * r1), cy + static_cast<int>(std::sin(a) * r1),
                     (i & 1) ? INK_STAR : INK_WHITE);
    }
}

void discoLights(const Frame &f, uint32_t t) {
    Adafruit_GFX &g = f.g;
    constexpr int kX = 80, kY = 26;
    for (int i = 0; i < 6; ++i) { // beams sweep the stage
        const float a = 0.35f + static_cast<float>(i) * 0.49f + 0.22f * sinf01(t, 2400U);
        g.drawLine(kX, kY, kX + static_cast<int>(std::cos(a) * 130.0f), kY + static_cast<int>(std::sin(a) * 130.0f),
                   dimInk(paletteInk(static_cast<uint32_t>(i) + f.sync / 480U)));
    }
    eraseRect(g, kX - 7, kY - 7, 15, 15);
    g.drawFastVLine(kX, 13, 6, INK_DIM);
    g.drawCircle(kX, kY, 8, INK_WHITE);
    g.drawFastHLine(kX - 7, kY, 15, INK_DIM);
    const int spin = static_cast<int>((t / 120U) % 8U);
    g.drawFastVLine(kX - 7 + spin, kY - 5, 10, INK_DIM);
    g.drawFastVLine(kX + spin, kY - 5, 10, INK_DIM);
}

void fireworks(const Frame &f) {
    // Purely a function of the shared clock: the same rocket is in the air on every console.
    const uint32_t t = f.sync;
    static const uint8_t kX[6] = {34, 122, 78, 52, 140, 98};
    static const uint8_t kY[6] = {40, 34, 28, 58, 60, 44};
    for (uint32_t k = 0; k < 3; ++k) {
        const uint32_t shifted = (t + k * 533U) % 4800U;
        const uint32_t cycle = shifted / 1600U;
        const int age = static_cast<int>(shifted % 1600U);
        const uint32_t shot = (cycle * 3U + k) % 6U;
        const int x = kX[shot], y = kY[shot];
        const uint16_t c = paletteInk(cycle * 3U + k * 2U + 1U);
        if (age < 420) {
            const int ry = 110 - (110 - y) * age / 420;
            f.g.drawFastVLine(x, ry, 5, INK_WHITE);
            f.g.drawPixel(x + ((age / 40) & 1 ? 1 : -1), ry + 7, INK_STAR);
            continue;
        }
        const int burst = age - 420;
        const int r1 = 3 + burst * 26 / 900;
        const int r0 = std::max(0, (burst - 380) * 26 / 800);
        if (r0 >= r1) continue;
        for (int i = 0; i < 12; ++i) {
            const float a = static_cast<float>(i) * 0.5236f + static_cast<float>(shot);
            const float co = std::cos(a), si = std::sin(a);
            const int sag = burst * burst / 260000;
            f.g.drawLine(x + static_cast<int>(co * static_cast<float>(r0)), y + sag + static_cast<int>(si * static_cast<float>(r0)),
                         x + static_cast<int>(co * static_cast<float>(r1)), y + sag + static_cast<int>(si * static_cast<float>(r1)),
                         (i & 1) ? c : INK_WHITE);
        }
    }
}

void goldenRays(const Frame &f, int cx, int cy, uint32_t t) {
    for (int i = 0; i < 10; ++i) {
        const float a = static_cast<float>(i) * 0.6283f + static_cast<float>(t) * 0.0007f;
        f.g.drawLine(cx + static_cast<int>(std::cos(a) * 58.0f), cy + static_cast<int>(std::sin(a) * 46.0f),
                     cx + static_cast<int>(std::cos(a) * 96.0f), cy + static_cast<int>(std::sin(a) * 80.0f), INK_STAR);
    }
}

void dreamWhale(const Frame &f, uint32_t t) {
    Adafruit_GFX &g = f.g;
    // Swims once across the night sky, slower than breathing.
    const int x = 190 - static_cast<int>(t * 240U / 14400U);
    const int y = 38 + static_cast<int>(sinf01(t, 4800U) * 5.0f);
    const uint16_t c = INK_CYAN;
    static const int8_t kBody[][2] = {
        {-30, 0}, {-28, -9}, {-18, -15}, {-2, -16}, {12, -11}, {22, -3}, {30, -2},
        {37, -10}, {45, -14}, {41, -5}, {47, 1}, {37, 2}, {28, 6}, {14, 11}, {-6, 13}, {-22, 10}, {-30, 0},
    };
    eraseRect(g, x - 27, y - 13, 48, 22); // stars and moon stay behind it
    const int flick = sinf01(t, 1600U) > 0.0f ? 1 : -1; // tail
    for (size_t i = 1; i < sizeof(kBody) / sizeof(kBody[0]); ++i) {
        const auto wag = [&](size_t k) { return kBody[k][0] > 30 ? flick * 2 : 0; };
        g.drawLine(x + kBody[i - 1][0], y + kBody[i - 1][1] + wag(i - 1), x + kBody[i][0], y + kBody[i][1] + wag(i), c);
    }
    g.drawCircle(x - 20, y - 3, 1, INK_WHITE);
    g.drawLine(x - 29, y + 4, x - 20, y + 6, INK_DIM);
    g.drawLine(x - 20, y + 6, x - 12, y + 3, INK_DIM);
    for (int i = 0; i < 3; ++i) {
        g.drawLine(x - 12 + i * 7, y + 11 - i, x - 9 + i * 7, y + 6, INK_FAINT);
    }
    const int puff = static_cast<int>((t / 60U) % 20U); // the fountain
    for (int k = -1; k <= 1; ++k) {
        g.drawPixel(x - 6 + k * (2 + puff / 4), y - 19 - puff / 2, INK_WHITE);
        g.drawPixel(x - 6 + k * (1 + puff / 5), y - 18 - puff / 3, INK_CYAN);
    }
}

// ---- In front ----

// Side view of a running tiger, drawn as text so the art stays readable. Head on the left; it is
// mirrored on screen because it runs to the right.
constexpr int TIGER_W = 26, TIGER_H = 14, TIGER_BODY = 9;
constexpr char TIGER[TIGER_BODY + 1][TIGER_W + 1] = {
    "..#...#...................",
    ".#.#.#.#..............##..",
    ".#..#..#.............#..#.",
    "#.......############.#....",
    "#.#...#.#..#..#..#..##....",
    "#...#...#..#..#..#...#....",
    "#..###..#..#..#..#...#....",
    ".#.....#.............#....",
    "..#####..............#....",
    "....#...########.....#....",
};
constexpr char TIGER_LEGS[2][TIGER_H - TIGER_BODY - 1][TIGER_W + 1] = {
    {"...#...#........#...#.#...", "..#...#..........#.#...#..", ".#...#............#.....#.", "#...#...................#."},
    {"....#....#....#.....#.....", ".....#..#......#...#......", "......##........##.#......", "......#..........##......."},
};

// Two tigers, two tigers, run so fast - one has no ears, one has no tail.
void tigerRun(const Frame &f, uint32_t t) {
    Adafruit_GFX &g = f.g;
    for (int i = 0; i < 2; ++i) {
        const int x = static_cast<int>((t / 7U + static_cast<uint32_t>(i) * 100U) % 230U) - 40;
        const int stride = static_cast<int>((t / 110U + static_cast<uint32_t>(i)) & 1U);
        const int y = 110 - TIGER_H - stride * 2;
        eraseRect(g, x - 2, y - 2, TIGER_W + 4, TIGER_H + 3);
        for (int r = 0; r < TIGER_H; ++r) {
            const char *row = r <= TIGER_BODY ? TIGER[r] : TIGER_LEGS[stride][r - TIGER_BODY - 1];
            for (int k = 0; k < TIGER_W; ++k) {
                const bool ear = r < 2 && k < 9, tail = r < 4 && k > 19;
                if (row[k] == '#' && !(i == 0 ? ear : tail)) {
                    g.drawPixel(x + TIGER_W - 1 - k, y + r, INK_TIGER);
                }
            }
        }
        for (int k = 0; k < 3; ++k) { // speed lines
            g.drawFastHLine(x - 16 - ((k * 7 + stride * 4) % 9), y + 3 + k * 4, 9, INK_DIM);
        }
    }
}

void lambHop(const Frame &f, uint32_t t) {
    Adafruit_GFX &g = f.g;
    g.drawFastVLine(74, 95, 15, INK_DIM); // the fence they count over
    g.drawFastVLine(86, 95, 15, INK_DIM);
    g.drawFastHLine(70, 99, 21, INK_DIM);
    g.drawFastHLine(70, 104, 21, INK_DIM);
    for (int i = 0; i < 4; ++i) {
        const int x = static_cast<int>((t / 18U + static_cast<uint32_t>(i) * 52U) % 208U) - 24;
        const int d = std::abs(x - 80);
        const int lift = d < 26 ? (26 * 26 - d * d) * 24 / (26 * 26) : (((t / 150U + static_cast<uint32_t>(i)) & 1U) ? 1 : 0);
        const int y = 101 - lift;
        eraseRect(g, x - 9, y - 4, 22, 9);
        for (int k = 0; k < 3; ++k) { // wool
            g.drawCircle(x - 6 + k * 5, y, 4, INK_WHITE);
        }
        eraseRect(g, x - 5, y - 1, 9, 3);
        g.drawCircle(x + 10, y - 2, 3, INK_WHITE);
        g.drawPixel(x + 11, y - 3, INK_WHITE);
        g.drawFastVLine(x - 5, y + 5, 3, INK_WHITE);
        g.drawFastVLine(x + 3, y + 5, 3, INK_WHITE);
    }
}

void fireflies(const Frame &f, uint32_t t) {
    for (int i = 0; i < 16; ++i) {
        const float u = static_cast<float>(t) * 0.0011f + static_cast<float>(i) * 1.7f;
        const int x = 80 + static_cast<int>(std::sin(u * (0.7f + 0.05f * static_cast<float>(i % 5))) * (30.0f + static_cast<float>(i * 3)));
        const int y = 62 + static_cast<int>(std::cos(u * 0.9f + static_cast<float>(i)) * 42.0f);
        const uint32_t glow = (t / 150U + static_cast<uint32_t>(i) * 3U) % 8U;
        if (glow < 5U) {
            drawSpark(f.g, x, y, glow == 2U ? 3 : 1, (i & 1) ? INK_ACCENT : INK_STAR);
        } else {
            f.g.drawPixel(x, y, INK_DIM);
        }
    }
}

void snowGlobe(const Frame &f, uint32_t t) {
    Adafruit_GFX &g = f.g;
    g.drawCircle(80, 62, 79, INK_CYAN);
    g.drawCircle(80, 62, 78, INK_FAINT);
    const int drift = static_cast<int>(f.w.snowDrift);
    for (int i = 0; i < 30; ++i) { // steer it by tilting the console
        const int fall = static_cast<int>(t / (22U + static_cast<uint32_t>(i % 4) * 7U)) + i * 29;
        const int y = 13 + fall % 98;
        const int wob = static_cast<int>(sinf01(t + static_cast<uint32_t>(i) * 300U, 2400U) * 3.0f);
        const int x = (((i * 53 + drift * (1 + i % 3) + wob) % 160) + 160) % 160;
        if (i % 5 == 0) {
            drawSpark(g, x, y, 2, INK_WHITE);
        } else {
            g.drawPixel(x, y, INK_WHITE);
            if (i % 2 == 0) g.drawPixel(x + 1, y, INK_DIM);
        }
    }
    const int heap = std::min(3, static_cast<int>(t / 2200U)); // it settles
    for (int x = 2; x < 158; x += 3) {
        const int h = heap + ((x * 7) % 5 < 2 ? 1 : 0);
        if (h > 0) g.drawFastHLine(x, 111 - h, 2, INK_WHITE);
    }
}

void moleGame(const Frame &f) {
    Adafruit_GFX &g = f.g;
    static const uint8_t kX[MOLE_SPOTS] = {18, 58, 102, 142};
    const uint32_t e = f.now - f.w.moleSpotMs;
    const int rise = e < 160U ? static_cast<int>(e * 24U / 160U) : 24;
    for (int i = 0; i < MOLE_SPOTS; ++i) {
        if (i == f.w.moleSpot) {
            eraseRect(g, kX[i] - 13, 110 - rise, 26, rise);
            for (int r = 0; r * 2 < rise; ++r) { // the sticker art at 2x, growing out of the ground
                for (int k = 0; k < 12; ++k) {
                    if (SECRET_ICONS[static_cast<int>(SecretId::MoleKnock) - 1]->rows[r] & (1U << k)) {
                        g.drawFastHLine(kX[i] - 12 + k * 2, 110 - rise + r * 2, 2, INK_STAR);
                        g.drawFastHLine(kX[i] - 12 + k * 2, 111 - rise + r * 2, 2, INK_STAR);
                    }
                }
            }
            if (e < 260U) {
                for (int k = -1; k <= 1; k += 2) {
                    drawSpark(g, kX[i] + k * 16, 104 - static_cast<int>(e / 40U), 2, INK_WHITE);
                }
            }
        } else {
            g.drawFastHLine(kX[i] - 8, 109, 17, INK_DIM);
            g.drawFastHLine(kX[i] - 5, 107, 11, INK_DIM);
            g.drawPixel(kX[i] - 7, 108, INK_DIM);
            g.drawPixel(kX[i] + 7, 108, INK_DIM);
        }
    }
}

// Now they play peek-a-boo with the child: heads pop in from the edges of the screen.
void peekers(const Frame &f, uint32_t t) {
    Adafruit_GFX &g = f.g;
    for (uint32_t k = 0; k < 4; ++k) {
        const uint32_t ph = (t + k * 600U) % 2400U;
        if (ph >= 1200U) continue;
        const int in = ph < 200U ? static_cast<int>(ph * 26U / 200U)
                       : ph > 1000U ? static_cast<int>((1200U - ph) * 26U / 200U) : 26;
        BuddyDNA dna{};
        dna.species = static_cast<uint8_t>((f.save.dna.species + 1U + k + t / 2400U) % BUDDY_SPECIES_COUNT);
        dna.paletteIdx = static_cast<uint8_t>((k * 3U + t / 2400U) % BUDDY_PALETTE_COUNT);
        const int x = (k & 1U) ? 160 - in - 4 : in - 26;
        const int y = 34 + static_cast<int>(k) * 17;
        eraseRect(g, x - 1, y - 2, 32, 12);
        drawText(g, x, y, buddyBadge(dna), buddyInk(dna));
    }
}

void appleBling(const Frame &f, uint32_t t) {
    drawTwinkles(f.g, t, 8, INK_STAR, INK_WHITE);
}

} // namespace

void drawSecretBehind(const Frame &f, int cx, int cy) {
    if (f.w.activeSecret == SecretId::None || f.now >= f.w.secretUntilMs) {
        return;
    }
    const uint32_t t = f.now - f.w.secretStartMs;
    switch (f.w.activeSecret) {
    case SecretId::MeteorShower:
        meteorShower(f, t);
        break;
    case SecretId::CoolShadesParty:
        discoLights(f, t);
        break;
    case SecretId::SyncSupernova:
        supernova(f, cx, cy, t);
        break;
    case SecretId::DreamWhale:
        dreamWhale(f, t);
        break;
    case SecretId::GoldenApple:
        goldenRays(f, cx, cy, t);
        break;
    case SecretId::FriendFireworks:
        fireworks(f);
        break;
    default:
        break;
    }
}

void drawSecretFront(const Frame &f) {
    if (f.w.activeSecret == SecretId::None || f.now >= f.w.secretUntilMs) {
        return;
    }
    const uint32_t t = f.now - f.w.secretStartMs;
    switch (f.w.activeSecret) {
    case SecretId::TigerSprint:
        tigerRun(f, t);
        break;
    case SecretId::LambParade:
        lambHop(f, t);
        break;
    case SecretId::FireflySpell:
        fireflies(f, t);
        break;
    case SecretId::CoolShadesParty:
        drawTwinkles(f.g, f.sync, 8, INK_ACCENT, INK_STAR);
        break;
    case SecretId::SnowGlobe:
        snowGlobe(f, t);
        break;
    case SecretId::MoleKnock:
        moleGame(f);
        break;
    case SecretId::PeekMaster:
        peekers(f, t);
        break;
    case SecretId::GoldenApple:
        appleBling(f, t);
        break;
    default:
        break;
    }
}

// A sticker is being glued into the book: pops open, sparkles, folds away.
void drawStickerCard(const Frame &f) {
    const PetWorld &w = f.w;
    if (w.cardSecret == SecretId::None || !within(f.now, w.cardStartMs, STICKER_CARD_MS)) {
        return;
    }
    Adafruit_GFX &g = f.g;
    const uint32_t e = f.now - w.cardStartMs;
    const uint32_t left = STICKER_CARD_MS - e;
    const int half = e < 160U ? static_cast<int>(e * 24U / 160U) : left < 140U ? static_cast<int>(left * 24U / 140U) : 24;
    if (half < 3) {
        return;
    }
    constexpr int kCx = 80, kCy = 58;
    eraseRect(g, kCx - half, kCy - half, half * 2 + 1, half * 2 + 1);
    g.drawRoundRect(kCx - half, kCy - half, half * 2 + 1, half * 2 + 1, 5, INK_STAR);
    g.drawRoundRect(kCx - half + 2, kCy - half + 2, half * 2 - 3, half * 2 - 3, 4, INK_FAINT);
    if (half < 20) {
        return;
    }
    drawIcon(g, kCx - 12, kCy - 12, *SECRET_ICONS[static_cast<int>(w.cardSecret) - 1], INK_WHITE, 2);
    for (int i = 0; i < 8; ++i) {
        const float a = static_cast<float>(i) * 0.7854f + static_cast<float>(e) * 0.0016f;
        const float r = 34.0f + static_cast<float>(std::min<uint32_t>(e, 500U)) * 0.012f;
        drawSpark(g, kCx + static_cast<int>(std::cos(a) * r), kCy + static_cast<int>(std::sin(a) * r),
                  ((e / 150U + static_cast<uint32_t>(i)) & 1U) ? 3 : 1, (i & 1) ? INK_STAR : INK_WHITE);
    }
}

// ---- Hints ----

namespace {

// Three presses of a button, counted out.
void drawThreeTaps(Adafruit_GFX &g, int x, int y, uint32_t t, uint16_t ink, uint8_t arrow) {
    const uint32_t ph = t % 1600U;
    const int taps = static_cast<int>(std::min<uint32_t>(3U, ph / 300U + 1U));
    const bool down = ph < 900U && (ph % 300U) < 130U;
    const uint16_t col = down ? INK_WHITE : ink;
    if (arrow == PAD_NONE) {
        drawButtonRing(g, x + 6, y + 6, 'B', col, down ? 5 : 6);
    } else {
        drawArrow(g, x + 6, y + (down ? 7 : 5), arrow, 4, col);
    }
    for (int i = 0; i < 3; ++i) {
        drawPip(g, x + 17 + i * 6, y + 6, i < taps, INK_STAR);
    }
}

} // namespace

int secretHintWidth(SecretId id) {
    switch (secretInfo(id).hint) {
    case SecretHint::Melody:
        return 72; // note + 6 arrows
    case SecretHint::ArrowCode:
        return 56;
    case SecretHint::Shake:
        return 24;
    case SecretHint::Knock:
        return 30;
    case SecretHint::Peek:
        return 12;
    default:
        return 30;
    }
}

void drawSecretHint(Adafruit_GFX &g, SecretId id, int x, int y, uint32_t t, uint16_t ink, const SensorSnapshot &sens) {
    const SecretInfo &info = secretInfo(id);
    switch (info.hint) {
    case SecretHint::Melody:
    case SecretHint::ArrowCode: {
        int ax = x + 5;
        if (info.hint == SecretHint::Melody) {
            drawMini(g, x, y + 3, MINI_MUSIC, ink);
            ax += 13;
        }
        const uint32_t beat = (t / 400U) % 8U; // plays the sequence, then a short rest
        for (uint8_t i = 0; i < info.seqLen; ++i) {
            const bool on = i == beat;
            drawArrow(g, ax + i * 9, y + 6 - (on ? 2 : 0), info.seq[i], 3, on ? INK_WHITE : ink);
        }
        break;
    }
    case SecretHint::Shake: {
        if (!sens.imuOnline) { // rattle the arrows: left, right, left, right ...
            const bool left = ((t / 180U) & 1U) == 0U;
            const bool rest = (t % 1800U) >= 1080U;
            drawArrow(g, x + 5 - (left && !rest ? 2 : 0), y + 6, PAD_LEFT, 4, left && !rest ? INK_WHITE : ink);
            drawArrow(g, x + 19 + (left || rest ? 0 : 2), y + 6, PAD_RIGHT, 4, left || rest ? ink : INK_WHITE);
            break;
        }
        const bool shaking = (t % 1600U) < 1000U;
        const int dx = shaking ? (((t / 90U) & 1U) ? 3 : -3) : 0;
        drawIcon(g, x + 6 + dx, y, ICON_CONSOLE, ink);
        if (shaking) {
            g.drawFastVLine(x + 1, y + 3, 6, INK_DIM);
            g.drawFastVLine(x + 23, y + 3, 6, INK_DIM);
        }
        break;
    }
    case SecretHint::Knock: {
        if (!sens.imuOnline && !sens.micOnline) {
            drawThreeTaps(g, x, y, t, ink, PAD_UP);
            break;
        }
        const uint32_t ph = t % 2000U; // knock, knock, knock ... wait
        const bool hit = ph < 1200U && (ph % 400U) < 140U;
        drawIcon(g, x + 13, y, ICON_CONSOLE, ink);
        const int fx = x + (hit ? 6 : 2); // a fist
        g.drawRoundRect(fx, y + 3, 6, 6, 2, hit ? INK_WHITE : ink);
        if (hit) {
            g.drawPixel(x + 12, y + 1, INK_WHITE);
            g.drawPixel(x + 12, y + 10, INK_WHITE);
        }
        break;
    }
    case SecretHint::Peek:
        drawIcon(g, x, y, ((t / 500U) & 1U) ? ICON_EYE_SHUT : ICON_EYE_OPEN, ink);
        break;
    case SecretHint::TapB:
        drawThreeTaps(g, x, y, t, ink, PAD_NONE);
        break;
    case SecretHint::Sleep: {
        drawIcon(g, x + 2, y, ICON_MOON, ink);
        const int up = static_cast<int>((t / 200U) % 6U);
        drawText(g, x + 16, y + 4 - up / 2, "z", INK_DIM);
        drawText(g, x + 23, y + 1 - up / 2, "Z", ink);
        break;
    }
    case SecretHint::Feed:
        drawIcon(g, x + 1, y, ICON_FOOD, ink);
        drawIcon(g, x + 17, y, ICON_STAR, ((t / 300U) & 1U) ? INK_WHITE : ink);
        break;
    default: { // Friends
        drawMini(g, x, y + 3, MINI_FRIEND, INK_ACCENT);
        drawMini(g, x + 22, y + 3, MINI_FRIEND, INK_ACCENT);
        const int r = 1 + static_cast<int>((t / 250U) % 4U);
        drawSpark(g, x + 14, y + 6, r, ink);
        break;
    }
    }
}
