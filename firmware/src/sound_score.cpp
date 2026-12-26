#include "sound_score.h"

namespace {

constexpr ScoreNote::Kind Pluck = ScoreNote::Pluck;
constexpr ScoreNote::Kind Sing = ScoreNote::Sing;
constexpr ScoreNote::Kind Tick = ScoreNote::Tick;

// Note names, so the pieces below can be read (s = sharp).
enum : uint8_t {
    E4 = 64, F4 = 65, G4 = 67, A4 = 69, B4 = 71,
    C5 = 72, D5 = 74, E5 = 76, F5 = 77, Fs5 = 78, G5 = 79, A5 = 81, B5 = 83,
    C6 = 84, D6 = 86, E6 = 88,
    D4 = 62,
};

// The seven melody notes (jianpu 1..7, 7 = high Do), each on top of a chord that suits it. All chords
// come from C major, so whatever children play together is in tune.
struct Chord {
    uint8_t root, mid, top;
};
constexpr Chord DEGREE[8] = {
    {0, 0, 0},
    {E4, G4, C5}, // 1
    {G4, B4, D5}, // 2
    {G4, C5, E5}, // 3
    {F4, A4, F5}, // 4
    {G4, C5, G5}, // 5
    {F4, C5, A5}, // 6
    {E5, G5, C6}, // 1 with a dot
};

constexpr ScoreNote deg(uint16_t at, uint8_t degree, uint8_t level = 74, uint16_t dur = 520) {
    return ScoreNote{at, dur, DEGREE[degree].root, DEGREE[degree].mid, DEGREE[degree].top, level, Pluck, 0};
}
constexpr ScoreNote bell(uint16_t at, uint8_t note, uint8_t level = 40, uint16_t dur = 420) {
    return ScoreNote{at, dur, note, 0, 0, level, Pluck, 0};
}
constexpr ScoreNote tick(uint16_t at, uint8_t level = 34) { // wooden bead
    return ScoreNote{at, 60, E5, B5, E6, level, Tick, 0};
}
constexpr ScoreNote boom(uint16_t at, uint8_t level = 66) { // soft tom, falls an octave
    return ScoreNote{at, 300, C5, G5, 0, level, Pluck, -12};
}

// ---- Menus ----
constexpr ScoreNote UI_MOVE[] = {{0, 200, F4, A4, C5, 52, Pluck, 0}};
constexpr ScoreNote UI_CONFIRM[] = {{0, 220, F4, C5, E5, 52, Pluck, 0}, {70, 420, C5, E5, G5, 68, Pluck, 0}};
constexpr ScoreNote UI_CANCEL[] = {{0, 180, G4, B4, E5, 48, Pluck, 0}, {65, 320, E4, G4, C5, 50, Pluck, 0}};

// ---- Egg ----
constexpr ScoreNote EGG_HEARTBEAT[] = {{0, 190, E4, G4, C5, 38, Pluck, 0}, {150, 260, F4, A4, D5, 32, Pluck, 0}};
constexpr ScoreNote EGG_CRACK[] = {tick(0, 40), {4, 260, G4, B4, E5, 62, Pluck, 0}};
constexpr ScoreNote HATCH[] = {
    tick(0, 40), {30, 320, F4, A4, C5, 62, Pluck, 0}, {150, 320, G4, B4, D5, 66, Pluck, 0},
    {270, 360, A4, C5, E5, 70, Pluck, 0}, {400, 1500, C5, E5, C6, 78, Pluck, 0},
    bell(560, E6, 34), bell(680, G5, 32), bell(800, C6, 34), bell(920, E6, 30, 700),
};

// ---- Buddy ----
constexpr ScoreNote HAPPY_COO[] = {{0, 130, A4, 73, E5, 60, Sing, 2}, {110, 210, C5, E5, G5, 70, Sing, 2}};
constexpr ScoreNote CURIOUS[] = {{0, 230, G4, C5, G5, 60, Sing, 6}};
constexpr ScoreNote MUNCH_1[] = {tick(0, 26), {20, 90, F4, A4, C5, 46, Pluck, -2}, deg(80, 1)};
constexpr ScoreNote MUNCH_2[] = {tick(0, 26), {20, 90, F4, A4, C5, 46, Pluck, -2}, deg(80, 2)};
constexpr ScoreNote MUNCH_3[] = {tick(0, 26), {20, 90, F4, A4, C5, 46, Pluck, -2}, deg(80, 3)};
constexpr ScoreNote MUNCH_4[] = {tick(0, 26), {20, 90, F4, A4, C5, 46, Pluck, -2}, deg(80, 5)};
constexpr ScoreNote MUNCH_5[] = {tick(0, 26), {20, 90, F4, A4, C5, 46, Pluck, -2}, deg(80, 6)};
constexpr ScoreNote BELLY_FULL[] = {deg(0, 4, 66), deg(150, 5, 70), deg(300, 7, 76, 1100), bell(420, E6, 30), bell(540, G5, 28, 600)};
constexpr ScoreNote PEEK_HIDE[] = {{0, 220, G4, B4, D5, 44, Sing, -3}};
constexpr ScoreNote PEEK_POP[] = {{0, 160, G4, B4, D5, 62, Pluck, 0}, {80, 640, C5, E5, C6, 76, Pluck, 0}, bell(180, G5, 34), bell(260, E6, 32)};
constexpr ScoreNote YAWN[] = {{0, 420, A4, C5, E5, 50, Sing, -3}, {340, 520, E4, G4, C5, 42, Sing, -2}};
constexpr ScoreNote DIZZY[] = {
    {0, 190, 70, D5, F5, 54, Sing, -3}, {160, 190, 68, C5, 75, 52, Sing, 3},
    {320, 190, 70, D5, F5, 48, Sing, -3}, {480, 260, 66, B4, 73, 44, Sing, -4},
};
constexpr ScoreNote PURR[] = {
    {0, 150, D4, Fs5 - 12, A4, 50, Sing, 1}, {120, 150, D4, Fs5 - 12, A4, 56, Sing, 0},
    {240, 150, F4, A4, C5, 56, Sing, 1}, {360, 320, F4, A4, C5, 60, Sing, 0},
};
constexpr ScoreNote EVOLVE[] = {
    deg(0, 1, 66, 400), deg(120, 3, 68, 400), deg(240, 5, 70, 400), deg(360, 7, 74, 500), deg(520, 6, 70, 400),
    {680, 1700, C5, E5, C6, 80, Pluck, 0}, bell(800, G5, 34), bell(900, C6, 34), bell(1000, E6, 34), bell(1120, G5, 30), bell(1240, C6, 30, 800),
};
constexpr ScoreNote MARACA[] = {tick(0, 58), tick(34, 40), tick(105, 50), tick(136, 34)};

// ---- Friends ----
constexpr ScoreNote PEER_HELLO[] = {{0, 420, F4, A4, C5, 64, Pluck, 0}, {150, 800, C5, E5, G5, 72, Pluck, 0}, bell(300, C6, 32, 600)};
constexpr ScoreNote GIFT_ROLL[] = {
    bell(0, G4, 52, 200), bell(60, A4, 52, 200), bell(120, C5, 54, 200), bell(180, D5, 54, 200), bell(240, E5, 56, 200),
    {310, 520, C5, E5, G5, 68, Pluck, 0},
};

// ---- Melody ----
constexpr uint16_t RING = 950, RING_HOLD = 1700;
constexpr ScoreNote NOTE_DO[] = {deg(0, 1, 78, RING)}, NOTE_RE[] = {deg(0, 2, 78, RING)}, NOTE_MI[] = {deg(0, 3, 78, RING)};
constexpr ScoreNote NOTE_FA[] = {deg(0, 4, 78, RING)}, NOTE_SOL[] = {deg(0, 5, 78, RING)}, NOTE_LA[] = {deg(0, 6, 78, RING)};
constexpr ScoreNote NOTE_HIGH_DO[] = {deg(0, 7, 78, RING)};
constexpr ScoreNote NOTE_DO_H[] = {deg(0, 1, 80, RING_HOLD)}, NOTE_RE_H[] = {deg(0, 2, 80, RING_HOLD)};
constexpr ScoreNote NOTE_MI_H[] = {deg(0, 3, 80, RING_HOLD)}, NOTE_SOL_H[] = {deg(0, 5, 80, RING_HOLD)};

// ---- Secrets: a tune each ----
// Two tigers, two tigers, run so fast.
constexpr ScoreNote TIGER[] = {
    deg(0, 1), deg(150, 2), deg(300, 3), deg(450, 1), deg(600, 1), deg(750, 2), deg(900, 3), deg(1050, 1),
    deg(1200, 3), deg(1350, 4), deg(1500, 5, 78, 700), deg(1800, 3), deg(1950, 4), deg(2100, 5, 80, 1300),
};
// Mary had a little lamb.
constexpr ScoreNote LAMB[] = {
    deg(0, 3), deg(170, 2), deg(340, 1), deg(510, 2), deg(680, 3), deg(850, 3), deg(1020, 3, 78, 700),
    deg(1360, 2), deg(1530, 2), deg(1700, 2, 74, 600), deg(2040, 3), deg(2210, 5), deg(2380, 5, 80, 1300),
};
// Twinkle twinkle, with stars tumbling down the scale.
constexpr ScoreNote METEOR[] = {
    deg(0, 1), deg(200, 1), deg(400, 5), deg(600, 5), deg(800, 6), deg(1000, 6), deg(1200, 5, 80, 1200),
    bell(1500, E6, 40), bell(1580, D6, 38), bell(1660, C6, 38), bell(1740, A5, 36), bell(1820, G5, 36),
    bell(1900, E5, 34), bell(1980, D5, 34), {2060, 1400, C5, E5, G5, 66, Pluck, 0},
};
// Forest ocarina: the six notes the child played, answered by the wood.
constexpr ScoreNote FIREFLY[] = {
    {0, 300, E5, 0, 0, 58, Sing, 0}, {240, 300, G5, 0, 0, 60, Sing, 0}, {480, 520, D5, 0, 0, 58, Sing, 0},
    {960, 300, E5, 0, 0, 58, Sing, 0}, {1200, 300, G5, 0, 0, 60, Sing, 0}, {1440, 560, D5, 0, 0, 58, Sing, 0},
    bell(1980, G4, 48, 700), bell(2080, C5, 48, 700), bell(2180, E5, 50, 700), bell(2280, G5, 50, 800),
    {2400, 1700, E5, G5, C6, 66, Pluck, 0},
};
// Two bars of groove on the same 240 ms beat everybody dances to.
constexpr ScoreNote SHADES[] = {
    {0, 300, F4, C5, F5, 72, Pluck, 0}, tick(120), tick(240, 46), {360, 240, F4, C5, G5, 64, Pluck, 0}, tick(480),
    {600, 240, F4, A4, A5, 68, Pluck, 0}, tick(720, 46), {840, 240, G4, B4, G5, 62, Pluck, 0},
    {960, 300, G4, B4, G5, 72, Pluck, 0}, tick(1080), tick(1200, 46), {1320, 240, G4, D5, A5, 64, Pluck, 0}, tick(1440),
    {1560, 240, G4, B4, B5, 68, Pluck, 0}, tick(1680, 46), {1800, 240, G4, B4, B5, 62, Pluck, 0},
    {1920, 1500, C5, G5, C6, 80, Pluck, 0}, tick(1920, 46), tick(2160, 34), tick(2400, 28),
};
constexpr ScoreNote SUPERNOVA[] = {
    bell(0, C5, 50, 300), bell(60, E5, 50, 300), bell(120, G5, 52, 300), bell(180, A5, 52, 300), bell(240, C6, 54, 300), bell(300, D6, 54, 300),
    {380, 1900, C5, G5, E6, 80, Pluck, 0}, boom(390, 40),
    bell(640, C6, 34), bell(780, G5, 32), bell(920, E6, 32), bell(1060, C6, 28), bell(1200, E6, 26, 900),
};
// Music box waltz.
constexpr ScoreNote SNOW[] = {
    bell(0, E6, 54, 700), bell(0, C5, 34, 700), bell(220, C6, 44, 600), bell(440, G5, 42, 600),
    bell(660, D6, 52, 700), bell(660, B4, 34, 700), bell(880, B5, 44, 600), bell(1100, G5, 42, 600),
    bell(1320, C6, 52, 700), bell(1320, A4, 34, 700), bell(1540, A5, 44, 600), bell(1760, E5, 42, 600),
    {1980, 1700, G4, B4, D6, 56, Pluck, 0}, {2420, 1900, C5, E5, C6, 60, Pluck, 0},
};
// Boing, boing ... who is there?
constexpr ScoreNote MOLE[] = {
    {0, 190, G4, 0, 0, 66, Sing, 7}, tick(170, 40), {330, 190, G4, 0, 0, 66, Sing, 7}, tick(500, 40),
    {660, 170, A4, 0, 0, 66, Sing, 7}, {820, 170, B4, 0, 0, 66, Sing, 7}, {990, 700, C5, E5, G5, 74, Pluck, 0}, bell(1120, C6, 36),
};
constexpr ScoreNote PEEKERS[] = {
    {0, 200, G4, 0, 0, 46, Sing, -3}, {260, 340, C5, E5, C6, 72, Pluck, 0}, {560, 200, A4, 0, 0, 46, Sing, -3}, {820, 340, D5, F5, D6, 72, Pluck, 0},
    {1120, 200, B4, 0, 0, 46, Sing, -3}, {1380, 1200, E5, G5, E6, 76, Pluck, 0}, bell(1520, C6, 34), bell(1640, G5, 32, 700),
};
// For friends who are still awake when somebody's Buddy dreams.
constexpr ScoreNote WHALE[] = {
    {0, 1000, E4, B4, 0, 40, Sing, 4}, {900, 1300, G4, D5, 0, 38, Sing, -4}, bell(2100, E5, 24, 900), bell(2300, B5, 20, 1100),
};
constexpr ScoreNote GOLDEN[] = {
    deg(0, 5, 72, 260), deg(130, 5, 72, 260), deg(260, 5, 74, 260), deg(390, 7, 80, 800), deg(780, 6, 74, 300), deg(910, 7, 82, 1700),
    bell(1080, E6, 38), bell(1180, D6, 36), bell(1280, E6, 36), bell(1380, D6, 34), bell(1480, E6, 34), bell(1580, G5, 30, 800),
};
// Whistle ... boom.
constexpr ScoreNote FIREWORKS[] = {
    {0, 420, G4, 0, 0, 38, Sing, 17}, boom(420), {430, 900, C5, E5, G5, 72, Pluck, 0}, bell(560, E6, 30), bell(640, C6, 28),
    {780, 420, A4, 0, 0, 38, Sing, 17}, boom(1200), {1210, 900, F4, A4, A5, 72, Pluck, 0}, bell(1340, E6, 30), bell(1420, A5, 28),
    {1560, 420, B4, 0, 0, 40, Sing, 17}, boom(1980, 72), {1990, 2000, C5, G5, C6, 82, Pluck, 0},
    bell(2140, E6, 34), bell(2240, D6, 32), bell(2340, C6, 32), bell(2440, G5, 30), bell(2540, E6, 28, 900),
};

template <uint8_t N>
constexpr Score piece(const ScoreNote (&notes)[N], Score::Layer layer, bool voiced = false) {
    return Score{notes, N, layer, voiced};
}

// In SoundEffect order.
constexpr Score SCORES[] = {
    {nullptr, 0, Score::Fx, false},
    piece(UI_MOVE, Score::Fx, true), piece(UI_CONFIRM, Score::Fx), piece(UI_CANCEL, Score::Fx),
    piece(EGG_HEARTBEAT, Score::Fx), piece(EGG_CRACK, Score::Fx, true), piece(HATCH, Score::Tune),
    piece(HAPPY_COO, Score::Fx, true), piece(CURIOUS, Score::Fx, true),
    piece(MUNCH_1, Score::Fx), piece(MUNCH_2, Score::Fx), piece(MUNCH_3, Score::Fx), piece(MUNCH_4, Score::Fx), piece(MUNCH_5, Score::Fx),
    piece(BELLY_FULL, Score::Tune), piece(PEEK_HIDE, Score::Fx), piece(PEEK_POP, Score::Fx),
    piece(YAWN, Score::Fx, true), piece(DIZZY, Score::Fx, true), piece(PURR, Score::Fx, true),
    piece(EVOLVE, Score::Tune), piece(MARACA, Score::Fx),
    piece(PEER_HELLO, Score::Fx), piece(GIFT_ROLL, Score::Fx),
    piece(NOTE_DO, Score::Note), piece(NOTE_RE, Score::Note), piece(NOTE_MI, Score::Note), piece(NOTE_FA, Score::Note),
    piece(NOTE_SOL, Score::Note), piece(NOTE_LA, Score::Note), piece(NOTE_HIGH_DO, Score::Note),
    piece(NOTE_DO_H, Score::Note), piece(NOTE_RE_H, Score::Note), piece(NOTE_MI_H, Score::Note), piece(NOTE_SOL_H, Score::Note),
    piece(TIGER, Score::Tune), piece(LAMB, Score::Tune), piece(METEOR, Score::Tune), piece(FIREFLY, Score::Tune),
    piece(SHADES, Score::Tune), piece(SUPERNOVA, Score::Tune), piece(SNOW, Score::Tune), piece(MOLE, Score::Tune),
    piece(PEEKERS, Score::Tune), piece(WHALE, Score::Tune), piece(GOLDEN, Score::Tune), piece(FIREWORKS, Score::Tune),
};
static_assert(sizeof(SCORES) / sizeof(SCORES[0]) == static_cast<size_t>(SoundEffect::Count), "one score per effect");

} // namespace

const Score &scoreFor(SoundEffect effect) {
    return SCORES[effect < SoundEffect::Count ? static_cast<uint8_t>(effect) : 0U];
}
