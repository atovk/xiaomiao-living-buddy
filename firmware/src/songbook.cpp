#include "songbook.h"

namespace {

constexpr uint8_t H = 0x10U; // phrase-ending note

constexpr uint8_t TWINKLE[] = {
    1, 1, 5, 5, 6, 6, 5 | H, 4, 4, 3, 3, 2, 2, 1 | H, 5, 5, 4, 4, 3, 3, 2 | H,
    5, 5, 4, 4, 3, 3, 2 | H, 1, 1, 5, 5, 6, 6, 5 | H, 4, 4, 3, 3, 2, 2, 1 | H,
};
constexpr uint8_t ODE_TO_JOY[] = {
    3, 3, 4, 5, 5, 4, 3, 2, 1, 1, 2, 3, 3, 2, 2 | H, 3, 3, 4, 5, 5, 4, 3, 2, 1, 1, 2, 3, 2, 1, 1 | H,
};
constexpr uint8_t LITTLE_LAMB[] = {
    3, 2, 1, 2, 3, 3, 3 | H, 2, 2, 2 | H, 3, 5, 5 | H, 3, 2, 1, 2, 3, 3, 3, 3, 2, 2, 3, 2, 1 | H,
};
constexpr uint8_t JASMINE[] = {
    3, 3, 5, 6, 7, 7, 6, 5, 5, 6, 5 | H, 5, 5, 5, 3, 5, 6, 6, 5 | H, 3, 2, 3, 5, 3, 2, 1, 2, 1 | H,
};

struct Song {
    const uint8_t *notes;
    uint8_t len;
};
constexpr Song SONGS[SONG_COUNT] = {
    {TWINKLE, sizeof(TWINKLE)},
    {ODE_TO_JOY, sizeof(ODE_TO_JOY)},
    {LITTLE_LAMB, sizeof(LITTLE_LAMB)},
    {JASMINE, sizeof(JASMINE)},
};

const Song &song(uint8_t idx) {
    return SONGS[idx % SONG_COUNT];
}

} // namespace

uint8_t songLength(uint8_t songIdx) {
    return song(songIdx).len;
}

SongNote songNoteAt(uint8_t songIdx, uint8_t step) {
    const Song &s = song(songIdx);
    if (step >= s.len) {
        return SongNote{};
    }
    return SongNote{static_cast<uint8_t>(s.notes[step] & 0x0FU), (s.notes[step] & H) != 0U};
}

uint8_t songPhrasesDone(uint8_t songIdx, uint8_t step) {
    const Song &s = song(songIdx);
    uint8_t n = 0;
    for (uint8_t i = 0; i < s.len && i < step; ++i) {
        n = static_cast<uint8_t>(n + ((s.notes[i] & H) ? 1U : 0U));
    }
    return n;
}

uint8_t songPhraseCount(uint8_t songIdx) {
    return songPhrasesDone(songIdx, song(songIdx).len);
}

uint8_t padToDegree(uint8_t pad) {
    static const uint8_t kMap[4] = {2, 1, 3, 5};
    return kMap[pad & 3U];
}

uint8_t degreeToPad(uint8_t degree) {
    switch (degree) {
    case 1:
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

SoundEffect degreeSound(uint8_t degree, bool held) {
    switch (degree) {
    case 2:
        return held ? SoundEffect::NoteReHold : SoundEffect::NoteRe;
    case 3:
        return held ? SoundEffect::NoteMiHold : SoundEffect::NoteMi;
    case 4:
        return SoundEffect::NoteFa;
    case 5:
        return held ? SoundEffect::NoteSolHold : SoundEffect::NoteSol;
    case 6:
        return SoundEffect::NoteLa;
    case 7:
        return SoundEffect::NoteHighDo;
    default:
        return held ? SoundEffect::NoteDoHold : SoundEffect::NoteDo;
    }
}
