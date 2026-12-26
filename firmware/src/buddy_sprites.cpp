#include "buddy_sprites.h"

#include <Adafruit_GFX.h>

#include <algorithm>
#include <cmath>
#include <cstring>

#include "buddy_art.h"
#include "ui_draw.h"

namespace {

// 8 DNA line colours, balanced for the panel's blue cast.
constexpr uint16_t SPECIES_INKS[BUDDY_PALETTE_COUNT] = {
    rgb565(244, 186, 122), // Warm Apricot
    rgb565(116, 236, 164), // Mint
    rgb565(246, 150, 174), // Sakura Rose
    rgb565(112, 224, 246), // Ice Cyan
    rgb565(246, 214, 102), // Honey Gold
    rgb565(198, 162, 246), // Soft Lavender
    rgb565(242, 152, 112), // Terracotta Peach
    rgb565(236, 234, 222), // Paper Cream
};

int firstDrawnRow(Sprite sprite) {
    int r = 0;
    while (r < SPRITE_ROWS - 1 && sprite[r][std::strspn(sprite[r], " ")] == '\0') ++r;
    return r;
}

struct RowInks {
    uint16_t body;
    const SpeciesArt *accents; // null while asleep: one dimmed colour
    const char *paint;         // 'a' / 'b' per column
};

uint16_t inkAt(const RowInks &inks, char c, int col) {
    if (inks.accents == nullptr) return inks.body;
    const SpeciesArt &art = *inks.accents;
    if (inks.paint[col] == 'a' || std::strchr(art.tintA, c) != nullptr) return art.accentA;
    if (inks.paint[col] == 'b' || std::strchr(art.tintB, c) != nullptr) return art.accentB;
    return inks.body;
}

// The character that looks like c in a mirror.
char mirrorChar(char c) {
    static const char kPairs[] = "()/\\<>[]{}`'";
    const char *at = std::strchr(kPairs, c);
    if (c == '\0' || at == nullptr) return c;
    const auto i = at - kPairs;
    return kPairs[(i & 1) ? i - 1 : i + 1];
}

Mini mirrorStrokes(const Mini &m) {
    Mini out{};
    for (int r = 0; r < 7; ++r) {
        for (int k = 0; k < 6; ++k) {
            if (m.rows[r] & (1U << k)) out.rows[r] = static_cast<uint8_t>(out.rows[r] | (1U << (5 - k)));
        }
    }
    return out;
}

struct EyeSwap {
    char from = '\0'; // nothing to swap in this row
    char to = '\0';
};

void drawRow(Adafruit_GFX &g, int leftX, int y, const char *row, const RowInks &inks, uint8_t scale, EyeSwap eyes,
             bool mirrored) {
    const int step = 6 * scale;
    const auto cellX = [&](int col) { return leftX + (mirrored ? SPRITE_COLS - 1 - col : col) * step; };
    const int first = static_cast<int>(std::strspn(row, " "));
    int last = SPRITE_COLS - 1;
    while (last >= first && row[last] == ' ') --last;
    if (last < first) return;
    eraseRect(g, std::min(cellX(first), cellX(last)), y, (last - first + 1) * step, 8 * scale); // hide scenery behind
    for (int i = first; i <= last; ++i) {
        const char c = row[i] == eyes.from ? eyes.to : row[i];
        const uint16_t ink = inkAt(inks, row[i], i);
        if (const Mini *strokes = artGlyph(c)) {
            drawMini(g, cellX(i), y, mirrored ? mirrorStrokes(*strokes) : *strokes, ink, scale);
        } else {
            const char cell[2] = {mirrored ? mirrorChar(c) : c, '\0'};
            drawText(g, cellX(i), y, cell, ink, scale);
        }
    }
}

void drawShades(Adafruit_GFX &g, int leftX, int topY, const SpeciesArt &a, int eyeRow, uint8_t scale, bool mirrored) {
    const int s = scale;
    const int colL = mirrored ? SPRITE_COLS - 1 - a.eyeColR : a.eyeColL;
    const int colR = mirrored ? SPRITE_COLS - 1 - a.eyeColL : a.eyeColR;
    const int y = topY + eyeRow * 8 * s;
    const int w = ((colR - colL) >= 4 ? 11 : 8) * s;
    const int lx = leftX + (colL * 6 + 2) * s - w / 2 + s / 2;
    const int rx = leftX + (colR * 6 + 2) * s - w / 2 + s / 2;
    for (int x : {lx, rx}) {
        eraseRect(g, x, y, w, 7 * s);
        g.drawRoundRect(x, y, w, 7 * s, 2 * s, INK_WHITE);
        g.drawLine(x + 2 * s, y + 4 * s, x + 4 * s, y + 2 * s, INK_CYAN); // lens glint
    }
    if (colL != colR) {
        g.drawFastHLine(lx + w, y + 2 * s, rx - lx - w, INK_WHITE);
    } else { // one eye: the arm to the ear
        g.drawFastHLine(mirrored ? lx - 5 * s : lx + w, y + 2 * s, 5 * s, INK_WHITE);
    }
}

} // namespace

uint16_t paletteInk(uint32_t idx) {
    return SPECIES_INKS[idx % BUDDY_PALETTE_COUNT];
}

uint16_t buddyInk(const BuddyDNA &dna) {
    return paletteInk(dna.paletteIdx);
}

uint16_t dimInk(uint16_t c) {
    return static_cast<uint16_t>(((c >> 1) & 0x7BEFU) + ((c >> 3) & 0x18E3U));
}

const char *buddyBadge(const BuddyDNA &dna) {
    return SPECIES_ART[dna.species % BUDDY_SPECIES_COUNT].badge;
}

void drawBuddy(Adafruit_GFX &g, const BuddyLook &look) {
    const BuddyDNA &dna = *look.dna;
    const SpeciesArt &art = SPECIES_ART[dna.species % BUDDY_SPECIES_COUNT];
    const int s = look.scale;
    const uint32_t tick = look.clockMs / BEAT_MS;
    uint16_t ink = look.rainbow ? paletteInk(look.clockMs / 160U) : buddyInk(dna);

    static const uint8_t kIdleSeq[28] = { // BuddyFrame::Rest .. Quirk4
        0, 0, 0, 3, 0, 4, 5, 4, 5, 0, 1, 1, 0, 2, 2, 0, 3, 0, 6, 7, 6, 7, 0, 0, 4, 0, 3, 0,
    };
    // DNA eye style replaces the resting eye: round, big shiny, gentle arc.
    static const char kEyes[3] = {'o', 'O', 'n'};

    using F = BuddyFrame;
    const auto alternate = [&](uint32_t t, F a, F b) { return (t & 1U) ? b : a; };
    F frame = F::Rest;
    int xOff = 0;
    int yOff = -look.lift;
    char eyeFrom = 'o';
    char eyeTo = kEyes[dna.eyeStyle % 3U];

    switch (look.pose) {
    case BuddyPose::SleepingZzz:
        frame = alternate(tick / 5U, F::SleepA, F::SleepB);
        ink = dimInk(ink); // same friend, lights down
        eyeTo = 'o';
        break;
    case BuddyPose::YawnStretch: // wide mouth, eyes squeezed shut
        frame = F::EatOpen;
        eyeFrom = 'O';
        eyeTo = '-';
        break;
    case BuddyPose::HappyBounce:
    case BuddyPose::PeekabooJump:
    case BuddyPose::BellyPat:
    case BuddyPose::WavingFriend:
    case BuddyPose::EvolvingHalo: {
        static const int8_t kJumpY[4] = {0, -3, -6, -3};
        frame = alternate(tick / 2U, F::HappyA, F::HappyB);
        yOff += kJumpY[tick % 4U] * s;
        break;
    }
    case BuddyPose::CoverEyes:
        frame = F::Hide;
        break;
    case BuddyPose::EatingOpen:
        frame = F::EatOpen;
        break;
    case BuddyPose::ChewingPuff:
        frame = alternate(tick, F::ChewA, F::ChewB);
        break;
    case BuddyPose::DizzyStars:
        frame = alternate(tick / 2U, F::DizzyA, F::DizzyB);
        xOff = (frame == F::DizzyA ? -6 : 6) * s;
        break;
    case BuddyPose::SingingNote:
    case BuddyPose::DancingSway:
        frame = alternate(tick / 2U, F::SingA, F::SingB);
        xOff = ((tick % 4U) < 2U ? -2 : 2) * s;
        yOff += ((tick % 2U) == 0U) ? -2 * s : 0;
        eyeFrom = '\0';
        break;
    case BuddyPose::WarmGlow:
        frame = F::Warm;
        break;
    case BuddyPose::ChillyShiver:
        frame = F::Shiver;
        xOff = ((look.clockMs / 60U) % 2U) ? 1 : -1;
        break;
    case BuddyPose::CuriousTilt:
        frame = alternate(tick / 2U, F::LookLeft, F::LookRight);
        break;
    default:
        if (look.gazeX <= -2) {
            frame = F::LookLeft;
        } else if (look.gazeX >= 2) {
            frame = F::LookRight;
        } else {
            frame = static_cast<F>(kIdleSeq[(tick / 2U) % sizeof(kIdleSeq)]);
        }
        break;
    }

    // Somebody seen from the side turns round to look right.
    const bool mirrored = art.profile && look.gazeX >= 2;
    if (mirrored && frame == F::LookRight) frame = F::LookLeft;

    const Sprite sprite = art.frame(frame);
    const Sprite rest = art.frame(F::Rest);
    const bool asleep = look.pose == BuddyPose::SleepingZzz;
    // Bunny art leaves its last row empty; push it down so its feet touch the ground like the others.
    const bool lastRowEmpty = sprite[SPRITE_ROWS - 1][std::strspn(sprite[SPRITE_ROWS - 1], " ")] == '\0';
    const int topY = look.footY + 1 - 40 * s + (lastRowEmpty ? 8 * s : 0) + yOff;
    const int leftX = look.cx + xOff - 33 * s;
    // A mushroom that ducks or a slime that flattens: eyes, colours and ornament sink with it.
    const int sunk = std::max(0, firstDrawnRow(sprite) - firstDrawnRow(rest));

    for (int r = 0; r < SPRITE_ROWS; ++r) {
        const EyeSwap eyes = r == art.eyeRow ? EyeSwap{eyeFrom, eyeTo} : EyeSwap{};
        const int painted = (r == SPRITE_ROWS - 1) ? r : std::max(0, r - sunk);
        const RowInks inks{ink, asleep ? nullptr : &art, art.paint[painted]};
        drawRow(g, leftX, topY + r * 8 * s, sprite[r], inks, look.scale, eyes, mirrored);
    }

    if (look.shades) {
        drawShades(g, leftX, topY, art, std::min(art.eyeRow + sunk, SPRITE_ROWS - 1), look.scale, mirrored);
    }

    // DNA head ornament, attached to the head and moving with it. Stars and bubbles over the head push it out.
    const bool headBusy = sprite[0][5] != ' ' && sprite[0][5] != rest[0][5];
    if (art.hatBottomY != NO_HAT && !asleep && look.pose != BuddyPose::DizzyStars && !headBusy) {
        const Mini &hat = HEAD_TRAITS[dna.headTrait % 6U][(tick / 3U) % 2U];
        const int hatX = leftX + (30 + (mirrored ? -art.hatDx : art.hatDx)) * s - s / 2;
        drawMini(g, hatX, topY + (art.hatBottomY + 8 * sunk - 6) * s, hat, INK_STAR, look.scale);
    }

    // Little particle that explains the mood.
    const int side = (s >= 2) ? 52 : 30; // clear of the body at either size
    const int headY = topY + 8 * s;
    switch (look.pose) {
    case BuddyPose::SleepingZzz: {
        const int p1 = static_cast<int>(tick % 10U);
        const int p2 = static_cast<int>((tick + 5U) % 10U);
        drawText(g, look.cx + side / 2 + p1, headY - p1 * 2, "z", INK_DIM);
        drawText(g, look.cx + side / 2 + 9 + p2 / 2, headY - 5 - p2 * 2, "Z", INK_WHITE);
        break;
    }
    case BuddyPose::DizzyStars:
        for (int k = 0; k < 3; ++k) { // stars circling above the head
            const float ang = static_cast<float>(look.clockMs) * 0.006f + static_cast<float>(k) * 2.0944f;
            drawSpark(g, look.cx + static_cast<int>(std::cos(ang) * 18.0f * static_cast<float>(s)),
                      headY - 2 + static_cast<int>(std::sin(ang) * 5.0f), k == 0 ? 3 : 2, k & 1 ? INK_STAR : INK_CYAN);
        }
        break;
    case BuddyPose::SingingNote:
    case BuddyPose::DancingSway: {
        const int up = static_cast<int>((look.clockMs / 120U) % 14U);
        drawMini(g, look.cx + side - 4, headY - up, MINI_MUSIC, INK_STAR);
        break;
    }
    case BuddyPose::CuriousTilt:
        drawText(g, look.cx + side - 10, headY - 6, "?", INK_STAR, look.scale);
        break;
    case BuddyPose::EvolvingHalo:
        for (int k = 0; k < 5; ++k) {
            const float ang = static_cast<float>(look.clockMs) * 0.003f + static_cast<float>(k) * 1.2566f;
            drawSpark(g, look.cx + static_cast<int>(std::cos(ang) * 30.0f * static_cast<float>(s)),
                      topY + 18 * s + static_cast<int>(std::sin(ang) * 16.0f * static_cast<float>(s)), 2, INK_STAR);
        }
        break;
    default:
        if (look.stage >= static_cast<uint8_t>(GrowthStage::StarBuddy)) {
            // Grown-up Star Buddy: one quiet twinkle that changes shoulder with every breath.
            const int dx = breathOn(look.clockMs) ? -side + 4 : side - 4;
            const int r = 1 + static_cast<int>((look.clockMs / 300U) % 3U);
            drawSpark(g, look.cx + dx, headY - 4, r, INK_STAR);
        }
        break;
    }
}
