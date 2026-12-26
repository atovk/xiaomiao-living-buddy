#pragma once

#include <cstdint>

// 1 px line icons, stored as packed rows. The art is written as strings and packed at compile time,
// so what you see in ui_icons.cpp is what lands on the panel.
struct Mini { // 7 x 7: dock + status bar
    uint8_t rows[7];
};
struct Icon { // 12 x 12: bubbles, stickers, headers
    uint16_t rows[12];
};

template <typename RowT, int W, int H>
constexpr void packRows(const char (&art)[W * H + H], RowT (&rows)[H]) {
    for (int r = 0; r < H; ++r) {
        RowT bits = 0;
        for (int c = 0; c < W; ++c) {
            if (art[r * (W + 1) + c] == '#') {
                bits = static_cast<RowT>(bits | (1U << c));
            }
        }
        rows[r] = bits;
    }
}

constexpr Mini mini(const char (&art)[7 * 7 + 7]) {
    Mini m{};
    packRows<uint8_t, 7, 7>(art, m.rows);
    return m;
}

constexpr Icon icon(const char (&art)[12 * 12 + 12]) {
    Icon i{};
    packRows<uint16_t, 12, 12>(art, i.rows);
    return i;
}

extern const Mini MINI_FOOD;
extern const Mini MINI_MUSIC;
extern const Mini MINI_HEART;
extern const Mini MINI_MOON;
extern const Mini MINI_FRIEND;
extern const Mini MINI_TROPHY_STAR;
extern const Mini *const PART_MINIS[5]; // indexed by BandPart: melody, music box, bass, bells, second voice

extern const Mini *const DOCK_MINIS[5]; // feed, music, care, sleep, friends
extern const Icon *const DOCK_ICONS[5];

// Head ornaments, one per DNA HeadTrait; two frames where they sway.
extern const Mini HEAD_TRAITS[6][2];

extern const Icon ICON_FOOD;
extern const Icon ICON_MUSIC;
extern const Icon ICON_HEART;
extern const Icon ICON_MOON;
extern const Icon ICON_FRIENDS;
extern const Icon ICON_STAR;
extern const Icon ICON_SPEAKER;
extern const Icon ICON_EYE_OPEN;
extern const Icon ICON_EYE_SHUT;
extern const Icon ICON_CONSOLE;

extern const Icon *const SONG_ICONS[5];       // Twinkle, Ode to Joy, Little Lamb, Jasmine, Two Tigers
extern const Icon *const INSTRUMENT_ICONS[4]; // DNA timbres
extern const Icon *const SECRET_ICONS[12];    // indexed by SecretId - 1
