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
