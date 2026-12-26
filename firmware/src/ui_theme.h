#pragma once

#include <cstdint>

// Design tokens for the 160x128 TN panel: colours, layout and rhythm live here and nowhere else.
//
//  - Pure black ground + thin bright strokes. The panel shifts colour badly on mid-tone areas, so
//    nothing is ever drawn as a solid coloured fill.
//  - One UI accent (mint = friends / success) and one soft warning (coral = a need). The Buddy's own
//    DNA colour is the only large coloured thing on screen. Rewards (secrets, party) may use more.
//  - Every animation period divides the 4800 ms clock that BLE keeps in phase between consoles, so
//    anything driven by the synced clock moves in step on all screens nearby.

constexpr uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b) {
    return static_cast<uint16_t>(((r & 0xF8U) << 8) | ((g & 0xFCU) << 3) | (b >> 3));
}

constexpr uint16_t INK_BG = 0x0000;
constexpr uint16_t INK_WHITE = rgb565(240, 232, 212); // warm cream, primary ink
constexpr uint16_t INK_DIM = rgb565(132, 140, 150);   // secondary ink, still readable off-axis
constexpr uint16_t INK_FAINT = rgb565(70, 76, 84);    // separators and scenery
constexpr uint16_t INK_ACCENT = rgb565(120, 220, 160);
constexpr uint16_t INK_WARN = rgb565(240, 140, 120);
constexpr uint16_t INK_STAR = rgb565(240, 200, 100);
constexpr uint16_t INK_HEART = rgb565(246, 124, 156);
constexpr uint16_t INK_CYAN = rgb565(104, 228, 240);
constexpr uint16_t INK_TIGER = rgb565(244, 164, 84);

// Shape tokens of the feeding game (shape + colour are redundant on purpose: colour-blind safe).
constexpr uint16_t INK_CIRCLE = rgb565(244, 112, 116);
constexpr uint16_t INK_TRIANGLE = rgb565(246, 202, 88);
constexpr uint16_t INK_SQUARE = INK_CYAN;

// ---- Layout ----
constexpr int SCREEN_CX = 80;
constexpr int STATUS_LINE_Y = 12;
constexpr int GAME_BAR_LINE_Y = 15;
constexpr int GROUND_Y = 111;
constexpr int DOCK_LINE_Y = 117;
constexpr int DOCK_ICON_Y = 119;
constexpr int DOCK_COUNT = 5;
constexpr int dockIconX(int idx) { return 16 + idx * 32; }

// ---- Rhythm ----
constexpr uint32_t BEAT_MS = 240;    // one dance / idle frame   (4800 / 20)
constexpr uint32_t BLINK_MS = 600;   // "look here" prompt        (4800 / 8)
constexpr uint32_t BREATH_MS = 1200; // calm breathing            (4800 / 4)

constexpr bool blinkOn(uint32_t t) { return ((t / BLINK_MS) & 1U) == 0U; }
constexpr bool breathOn(uint32_t t) { return ((t / BREATH_MS) & 1U) == 0U; }

// ---- Motion timing shared by world logic (when input unlocks) and renderer (what is drawn) ----
constexpr uint32_t DOCK_GLIDE_MS = 140;
constexpr uint32_t DOCK_LABEL_MS = 900;  // enlarged icon that pops up over a freshly picked item
constexpr uint32_t DOCK_RING_MS = 300;
constexpr uint32_t MODE_WIPE_MS = 220;
constexpr uint32_t STICKER_CARD_MS = 1900; // "you found something" card
constexpr uint32_t HATCH_REVEAL_MS = 1500;
