#include "songbook.h"

namespace {

constexpr uint8_t LS = DEGREE_LOW_SOL, LA = DEGREE_LOW_LA, HD = DEGREE_HIGH_DO;

// A note is degree | length << 4, a cadence has bit 8.
constexpr uint16_t n(uint8_t degree, uint8_t eighths) { return static_cast<uint16_t>(degree | (eighths << 4)); }
constexpr uint16_t e(uint8_t degree) { return n(degree, 1); }              // eighth
constexpr uint16_t q(uint8_t degree) { return n(degree, 2); }              // quarter
constexpr uint16_t end(uint8_t degree, uint8_t eighths = 4) { return static_cast<uint16_t>(n(degree, eighths) | 0x100U); }

// One bar per line or half line. Two characters of harmony per bar (C, F, G, A = A minor).
constexpr uint16_t TWINKLE[] = {
    q(1), q(1), q(5), q(5), /**/ q(6), q(6), end(5), /**/ q(4), q(4), q(3), q(3), /**/ q(2), q(2), end(1),
    q(5), q(5), q(4), q(4), /**/ q(3), q(3), end(2), /**/ q(5), q(5), q(4), q(4), /**/ q(3), q(3), end(2),
    q(1), q(1), q(5), q(5), /**/ q(6), q(6), end(5), /**/ q(4), q(4), q(3), q(3), /**/ q(2), q(2), end(1),
};
constexpr char TWINKLE_H[] = "CCFCFCGC" "CFCGCFCG" "CCFCFCGC";

constexpr uint16_t ODE_TO_JOY[] = {
    q(3), q(3), q(4), q(5), /**/ q(5), q(4), q(3), q(2), /**/ q(1), q(1), q(2), q(3), /**/ n(3, 3), e(2), end(2),
    q(3), q(3), q(4), q(5), /**/ q(5), q(4), q(3), q(2), /**/ q(1), q(1), q(2), q(3), /**/ n(2, 3), e(1), end(1),
};
constexpr char ODE_H[] = "CCCGCCCG" "CCCGCCGC";

constexpr uint16_t LITTLE_LAMB[] = {
    n(3, 3), e(2), q(1), q(2), /**/ q(3), q(3), end(3), /**/ q(2), q(2), end(2), /**/ q(3), q(5), end(5),
    n(3, 3), e(2), q(1), q(2), /**/ q(3), q(3), q(3), q(3), /**/ q(2), q(2), q(3), q(2), /**/ end(1, 8),
};
constexpr char LAMB_H[] = "CCCCGGCC" "CCCCGGCC";

constexpr uint16_t JASMINE[] = {
    q(3), e(3), e(5), e(6), e(HD), e(HD), e(6), /**/ q(5), e(5), e(6), end(5),
    q(3), e(3), e(5), e(6), e(HD), e(HD), e(6), /**/ q(5), e(5), e(6), end(5),
    q(5), q(5), q(5), e(3), e(5), /**/ q(6), q(6), end(5),
    q(3), e(2), e(3), q(5), e(3), e(2), /**/ q(1), e(1), e(2), end(1),
    e(3), e(2), e(1), e(3), n(2, 3), e(3), /**/ q(5), e(6), e(HD), end(5),
    q(2), e(3), e(5), e(2), e(3), e(1), e(LA), /**/ n(LS, 4), q(LA), q(1),
    n(2, 3), e(3), e(1), e(2), e(1), e(LA), /**/ end(LS, 8),
};
constexpr char JASMINE_H[] = "CACC" "CACC" "CCFC" "CGCC" "CGCC" "GAGA" "GFCC";

constexpr uint16_t TWO_TIGERS[] = {
    q(1), q(2), q(3), q(1), /**/ q(1), q(2), q(3), end(1, 2), /**/ q(3), q(4), n(5, 4), /**/ q(3), q(4), end(5),
    e(5), e(6), e(5), e(4), q(3), q(1), /**/ e(5), e(6), e(5), e(4), q(3), end(1, 2),
    q(1), q(LS), n(1, 4), /**/ q(1), q(LS), end(1),
};
constexpr char TIGERS_H[] = "CCCCCCCC" "CCCCCCCC"; // a round needs one harmony throughout

struct Song {
    const uint16_t *notes;
    uint8_t len;
    const char *harmony;
    uint8_t bars;
};
template <uint8_t N, uint8_t H>
constexpr Song song(const uint16_t (&notes)[N], const char (&harmony)[H]) {
    return Song{notes, N, harmony, static_cast<uint8_t>((H - 1U) / 2U)};
}
constexpr Song SONGS[SONG_COUNT] = {
    song(TWINKLE, TWINKLE_H), song(ODE_TO_JOY, ODE_H), song(LITTLE_LAMB, LAMB_H),
    song(JASMINE, JASMINE_H), song(TWO_TIGERS, TIGERS_H),
};

const Song &songOf(uint8_t idx) {
    return SONGS[idx % SONG_COUNT];
}

// Everything stays between D4, below which the coil rattles, and E6, above which the tiny speaker shrieks.
constexpr uint8_t DEGREE_MIDI[DEGREE_MAX + 1] = {0, 72, 74, 76, 77, 79, 81, 84, 67, 69};
constexpr uint8_t CHORD_TONES[4][8] = {
    {64, 67, 72, 76, 79, 84, 88, 0}, // C
    {65, 69, 72, 77, 81, 84, 0, 0},  // F
    {62, 67, 71, 74, 79, 83, 86, 0}, // G
    {64, 69, 72, 76, 81, 84, 88, 0}, // A minor
};

uint8_t chordToneBelow(Harmony h, uint8_t limit) {
    uint8_t best = 0;
    for (uint8_t t : CHORD_TONES[static_cast<uint8_t>(h)]) {
        if (t != 0 && t <= limit) best = t;
    }
    return best;
}

} // namespace

uint8_t songLength(uint8_t songIdx) {
    return songOf(songIdx).len;
}

uint8_t songEighths(uint8_t songIdx) {
    return static_cast<uint8_t>(songOf(songIdx).bars * BAR);
}

SongNote songNoteAt(uint8_t songIdx, uint8_t step) {
    const Song &s = songOf(songIdx);
    if (step >= s.len) {
        return SongNote{0, 0, songEighths(songIdx), false};
    }
    uint8_t at = 0;
    for (uint8_t i = 0; i < step; ++i) {
        at = static_cast<uint8_t>(at + ((s.notes[i] >> 4) & 0x0FU));
    }
    const uint16_t raw = s.notes[step];
    return SongNote{static_cast<uint8_t>(raw & 0x0FU), static_cast<uint8_t>((raw >> 4) & 0x0FU), at, (raw & 0x100U) != 0U};
}

uint8_t songStepAt(uint8_t songIdx, uint8_t eighth) {
    const Song &s = songOf(songIdx);
    uint8_t at = 0, step = 0;
    while (step < s.len && at < eighth) {
        at = static_cast<uint8_t>(at + ((s.notes[step++] >> 4) & 0x0FU));
    }
    return step;
}

uint8_t songNextCue(uint8_t songIdx, uint8_t step) {
    do {
        ++step;
    } while (step < songLength(songIdx) && (songNoteAt(songIdx, step).at & 1U) != 0U);
    return step;
}

uint8_t songPhrasesDone(uint8_t songIdx, uint8_t step) {
    const Song &s = songOf(songIdx);
    uint8_t done = 0;
    for (uint8_t i = 0; i < s.len && i < step; ++i) {
        done = static_cast<uint8_t>(done + ((s.notes[i] & 0x100U) ? 1U : 0U));
    }
    return done;
}

uint8_t songPhraseCount(uint8_t songIdx) {
    return songPhrasesDone(songIdx, songLength(songIdx));
}

Harmony songHarmonyAt(uint8_t songIdx, uint8_t eighth) {
    const Song &s = songOf(songIdx);
    const uint8_t half = static_cast<uint8_t>(eighth / 4U);
    switch (half < s.bars * 2U ? s.harmony[half] : 'C') {
    case 'F':
        return Harmony::F;
    case 'G':
        return Harmony::G;
    case 'A':
        return Harmony::Am;
    default:
        return Harmony::C;
    }
}

Harmony harmonyFor(uint8_t degree) {
    switch (degree) {
    case 2:
    case DEGREE_LOW_SOL:
        return Harmony::G;
    case 4:
    case 6:
        return Harmony::F;
    case DEGREE_LOW_LA:
        return Harmony::Am;
    default:
        return Harmony::C;
    }
}

Voicing melodyVoicing(uint8_t degree, Harmony h, bool octaveUp) {
    uint8_t top = DEGREE_MIDI[degree <= DEGREE_MAX ? degree : 1U];
    if (octaveUp && top <= 76U) {
        top = static_cast<uint8_t>(top + 12U);
    }
    // Chord tones underneath, never closer than a third so that the melody stays clear.
    const uint8_t mid = chordToneBelow(h, static_cast<uint8_t>(top - 4U));
    const uint8_t root = mid != 0 ? chordToneBelow(h, static_cast<uint8_t>(mid - 3U)) : 0U;
    if (mid == 0) return Voicing{top, 0, 0};
    if (root == 0) return Voicing{mid, top, 0};
    return Voicing{root, mid, top};
}

PartNote backingAt(BandPart part, Harmony h, uint8_t eighth) {
    static const Voicing kLow[4] = {{64, 67, 0}, {65, 69, 0}, {62, 67, 0}, {64, 69, 0}};
    static const Voicing kUpper[4] = {{67, 72, 0}, {69, 72, 0}, {67, 71, 0}, {69, 72, 0}};
    static const uint8_t kRoll[4][3] = {{72, 67, 72}, {72, 69, 72}, {71, 67, 71}, {72, 69, 72}};
    static const uint8_t kBells[4][4] = {{84, 79, 88, 79}, {84, 81, 84, 81}, {83, 79, 86, 79}, {84, 81, 88, 81}};
    const uint8_t c = static_cast<uint8_t>(h), beat = eighth % BAR, half = eighth % 4U;
    switch (part) {
    case BandPart::Backing: // music box: a low chord, then the hand rolls over the strings
        if (half == 0) return PartNote{kLow[c], static_cast<uint8_t>(beat == 0 ? 34 : 28), 1300};
        return PartNote{Voicing{kRoll[c][half - 1U], 0, 0}, 14, 620};
    case BandPart::Bass: // hm - ta - hm - ta
        if (half == 0) return PartNote{kLow[c], static_cast<uint8_t>(beat == 0 ? 66 : 58), 1150};
        if (half == 2) return PartNote{kUpper[c], 40, 560};
        break;
    case BandPart::Bells: // small bells between the beats
        if ((eighth & 1U) != 0U) return PartNote{Voicing{kBells[c][beat / 2U], 0, 0}, static_cast<uint8_t>(half == 1 ? 48 : 40), 760};
        break;
    default:
        break;
    }
    return PartNote{};
}

PartNote ornament(Harmony h, uint8_t count) {
    static const uint8_t kSprinkle[4][4] = {{79, 84, 88, 84}, {81, 84, 77, 84}, {79, 83, 86, 83}, {81, 84, 88, 84}};
    return PartNote{Voicing{kSprinkle[static_cast<uint8_t>(h)][count % 4U], 0, 0}, 36, 480};
}

BandPart bandPart(uint8_t songIdx, uint8_t rank, uint8_t size, uint8_t eighth) {
    static const BandPart kSeats[4][4] = {
        {BandPart::Melody, BandPart::Backing, BandPart::Backing, BandPart::Backing},
        {BandPart::Melody, BandPart::Bass, BandPart::Bells, BandPart::Bells},
        {BandPart::Melody, BandPart::Bass, BandPart::Second, BandPart::Bells},
        {BandPart::Melody, BandPart::Bass, BandPart::Second, BandPart::Bells}, // a fifth child sings along
    };
    if (size < 2U) {
        return BandPart::Melody;
    }
    if (songIdx == SONG_TWO_TIGERS) {
        const uint8_t entry = bandEntry(songIdx, rank);
        return eighth >= entry && eighth - entry < songEighths(songIdx) ? BandPart::Melody : BandPart::Backing;
    }
    const uint8_t seat = static_cast<uint8_t>((rank + eighth / PHRASE) % size);
    return seat >= 4U ? BandPart::Second : kSeats[(size < 5U ? size : 5U) - 2U][seat];
}

uint8_t bandSongEnd(uint8_t songIdx) {
    return static_cast<uint8_t>(songEighths(songIdx) + bandEntry(songIdx, ROUND_VOICES - 1U)); // the last voice
}

uint8_t bandSongCycle(uint8_t songIdx) {
    return static_cast<uint8_t>(bandSongEnd(songIdx) + BAND_REST);
}

uint8_t padToDegree(uint8_t pad) {
    static const uint8_t kMap[4] = {2, 1, 3, 5};
    return kMap[pad & 3U];
}

uint8_t degreeToPad(uint8_t degree) {
    switch (degree) {
    case 1:
    case DEGREE_LOW_SOL:
    case DEGREE_LOW_LA:
        return PAD_DOWN;
    case 2:
        return PAD_LEFT;
    case 3:
    case 4:
        return PAD_RIGHT;
    default:
        return PAD_UP; // Sol, La, high Do
    }
}
