#pragma once

#include <cstdint>

// The songs of the music screen: notes with their lengths, the harmony underneath, and what each member of
// a band makes of it. Data and pure functions only; world_music.cpp and world_band.cpp keep the time.

// Arrow pads, also used on the BLE wire and for code sequences.
constexpr uint8_t PAD_LEFT = 0;  // 2 / Re
constexpr uint8_t PAD_DOWN = 1;  // 1 / Do
constexpr uint8_t PAD_RIGHT = 2; // 3 / Mi
constexpr uint8_t PAD_UP = 3;    // 5 / Sol
constexpr uint8_t PAD_NONE = 0xFF;

constexpr uint8_t SONG_COUNT = 5; // Twinkle Star, Ode to Joy, Little Lamb, Jasmine Flower, Two Tigers
constexpr uint8_t SONG_TWO_TIGERS = 4;

// 100 beats a minute. Sixteen eighths, two bars, are one turn of the clock the consoles share (4800 ms):
// that is what keeps a band together.
constexpr uint32_t EIGHTH_MS = 300;
constexpr uint8_t BAR = 8;                // eighths
constexpr uint8_t PHRASE = 16;            // eighths; songs pause and parts change hands on these seams only
constexpr uint8_t BAND_REST = PHRASE;     // applause before a band goes on to the next song
constexpr uint8_t SONG_MAX_EIGHTHS = 128; // rest included

// Scale degrees as in jianpu: 1..6, 7 = high Do (1 with a dot above), then the low ones (dot below).
constexpr uint8_t DEGREE_HIGH_DO = 7;
constexpr uint8_t DEGREE_LOW_SOL = 8;
constexpr uint8_t DEGREE_LOW_LA = 9;
constexpr uint8_t DEGREE_MAX = 9;

struct SongNote {
    uint8_t degree = 0; // 0 = past the end
    uint8_t eighths = 0;
    uint8_t at = 0;         // in eighths from the beginning
    bool phraseEnd = false; // cadence
};
uint8_t songLength(uint8_t songIdx);  // notes
uint8_t songEighths(uint8_t songIdx); // whole bars
SongNote songNoteAt(uint8_t songIdx, uint8_t step);
uint8_t songStepAt(uint8_t songIdx, uint8_t eighth); // first note that begins there or later
// A press brings a beat: the note, and the quick ones that follow before the next beat.
uint8_t songNextCue(uint8_t songIdx, uint8_t step);
uint8_t songPhraseCount(uint8_t songIdx);
uint8_t songPhrasesDone(uint8_t songIdx, uint8_t step);

enum class Harmony : uint8_t { C, F, G, Am };
Harmony songHarmonyAt(uint8_t songIdx, uint8_t eighth);
Harmony harmonyFor(uint8_t degree); // when no song is under way

// MIDI notes from low to high, 0 = none. The last one that is not 0 is what the ear follows.
struct Voicing {
    uint8_t root = 0, mid = 0, top = 0;
};
Voicing melodyVoicing(uint8_t degree, Harmony h, bool octaveUp = false);

// What the console plays besides the melody. A console on its own has a quiet Backing under the melody;
// in a band everybody has a part.
enum class BandPart : uint8_t { Melody, Backing, Bass, Bells, Second };
struct PartNote {
    Voicing v;
    uint8_t level = 0; // 0 = rest
    uint16_t durMs = 0;
};
PartNote backingAt(BandPart part, Harmony h, uint8_t eighth);
// The little notes a child sprinkles over the song.
PartNote ornament(Harmony h, uint8_t count);

// Two Tigers is sung as a round: every voice comes in two bars after the one before.
constexpr uint8_t ROUND_VOICES = 3;
constexpr uint8_t bandEntry(uint8_t songIdx, uint8_t rank) { // in eighths
    return songIdx == SONG_TWO_TIGERS ? static_cast<uint8_t>((rank % ROUND_VOICES) * PHRASE) : uint8_t{0};
}
// Who plays what: `rank` is the place in the band by console id. The melody goes round with every phrase; in
// the round everybody sings it, and plays the music box before and after.
BandPart bandPart(uint8_t songIdx, uint8_t rank, uint8_t size, uint8_t eighth);
uint8_t bandSongEnd(uint8_t songIdx);   // when the last voice is done
uint8_t bandSongCycle(uint8_t songIdx); // the same with the applause

uint8_t padToDegree(uint8_t pad);
uint8_t degreeToPad(uint8_t degree);
