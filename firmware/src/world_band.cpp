#include "world_internal.h"

#include <algorithm>
#include <cstdlib>

#include "ui_theme.h"

// Two or more consoles on the music screen are a band. Nobody sends sounds: every console knows the songs
// and the shared clock, so "song 3, bar 5, began on eighth 12 of the clock" is enough to play along, and
// the beacon says it over and over. What each one plays follows from its place in the band.
//  * One child who presses is enough, and the whole table plays. When nobody presses any more the band
//    finishes the phrase and waits.
//  * The melody goes round with every phrase; Two Tigers is a round in the other sense, too.
//  * Every press sounds at once, in the child's own instrument, as a little bell over the song.
namespace world {

namespace {

constexpr int32_t TURN_MS = static_cast<int32_t>(SYNC_SUPER_PERIOD_MS); // the clocks agree modulo this
constexpr int32_t QUARTER_MS = 2 * static_cast<int32_t>(EIGHTH_MS);
constexpr uint8_t LATE_ENOUGH = 6;      // a press after this eighth of a phrase wants to hear the next one as well
constexpr uint32_t PRESSING_MS = 1200;  // counts as playing for this long
constexpr uint32_t FIREWORKS_REST_MS = 30000;
static_assert(PHRASE * EIGHTH_MS == SYNC_SUPER_PERIOD_MS, "a phrase is one turn of the shared clock");

int32_t wrap(int32_t v, int32_t period) {
    const int32_t r = v % period;
    return r < 0 ? r + period : r;
}

int32_t syncNow(const Ctx &c) { return static_cast<int32_t>(c.sync); }

// Eighth that is sounding on the shared clock (may lie before the start while counting in).
int32_t bandEighth(const Ctx &c) {
    const int32_t t = syncNow(c) - c.w.bandOriginMs;
    return (t - wrap(t, static_cast<int32_t>(EIGHTH_MS))) / static_cast<int32_t>(EIGHTH_MS);
}

// Who is here, in the order of their ids. True when there is a band at all.
bool countHeads(Ctx &c) {
    PetWorld &w = c.w;
    uint8_t size = 1, rank = 0;
    for (uint8_t k = 0; k < MAX_NEARBY_PEERS; ++k) {
        const bool here = k < w.coPlayPeerCount && w.coPlayPeers[k].band.inMusic;
        if (!here) {
            w.bandRankOf[k] = 0xFF;
            continue;
        }
        ++size;
        rank = static_cast<uint8_t>(rank + (w.coPlayPeers[k].deviceId24 < w.selfId ? 1U : 0U));
    }
    uint8_t next = 0;
    for (uint8_t k = 0; k < w.coPlayPeerCount; ++k) { // sorted by id already
        if (w.coPlayPeers[k].band.inMusic) {
            next = static_cast<uint8_t>(next + (next == rank ? 1U : 0U));
            w.bandRankOf[k] = next++;
        }
    }
    w.bandRank = rank;
    w.bandSize = size >= 2U ? size : 0U;
    return size >= 2U;
}

// Off we go on the next beat of the shared clock, from eighth `from`.
void startPlaying(Ctx &c, uint8_t from) {
    PetWorld &w = c.w;
    const int32_t soon = syncNow(c) + static_cast<int32_t>(SONG_AHEAD_MS) + QUARTER_MS - 1;
    w.bandOriginMs = soon - wrap(soon, QUARTER_MS) - from * static_cast<int32_t>(EIGHTH_MS);
    w.bandFrom = from;
    w.songSounded = from;
    w.bandPlaying = true;
    w.bandKept = 0xFF;
    w.bandKeptByMe = 0xFF;
}

void waitAt(Ctx &c, uint8_t eighth) {
    PetWorld &w = c.w;
    w.bandPlaying = false;
    w.songUntil = eighth;
    w.songSounded = eighth;
    w.songOriginMs = c.now - eighth * EIGHTH_MS;
    w.songStep = songStepAt(w.songIdx, eighth);
}

// The first friend joins in, or I join them: go on where I am.
void openBand(Ctx &c) {
    PetWorld &w = c.w;
    const bool moving = msUntil(c, songTimeOf(w, w.songUntil)) > 0 || w.songQueued;
    uint8_t at = songNoteAt(w.songIdx, w.songStep).at;
    if (at >= songEighths(w.songIdx)) {
        turnPage(c, static_cast<uint8_t>(w.songIdx + 1U));
        at = 0;
    }
    w.songQueued = false;
    w.bandKept = 0xFF;
    w.bandKeptByMe = 0xFF;
    if (moving) {
        startPlaying(c, at);
        w.bandKept = w.bandKeptByMe = static_cast<uint8_t>(at / PHRASE); // somebody has just been playing
    } else {
        waitAt(c, static_cast<uint8_t>(at - at % PHRASE)); // from the top of the phrase
    }
}

// The last one left: the song waits for my presses again.
void closeBand(Ctx &c) {
    PetWorld &w = c.w;
    const int32_t at = w.bandPlaying ? std::max<int32_t>(0, bandEighth(c) + 1) : w.songUntil;
    if (at >= songEighths(w.songIdx)) {
        turnPage(c, static_cast<uint8_t>(w.songIdx + 1U));
    } else {
        uint8_t step = songStepAt(w.songIdx, static_cast<uint8_t>(at));
        if ((songNoteAt(w.songIdx, step).at & 1U) != 0U) {
            step = songNextCue(w.songIdx, step);
        }
        const uint8_t cue = songNoteAt(w.songIdx, step).at;
        waitAt(c, cue);
        w.songStep = step;
    }
    w.bandPlaying = false;
}

// Fall in with a friend who is playing.
void follow(Ctx &c, const BandState &b) {
    PetWorld &w = c.w;
    // Of all origins that fit the shared clock the one that puts us into the bar they are in.
    const int32_t about = syncNow(c) - (b.block * BAR + BAR / 2) * static_cast<int32_t>(EIGHTH_MS);
    const int32_t off = wrap(about - b.offset * static_cast<int32_t>(EIGHTH_MS), TURN_MS);
    const int32_t origin = off < TURN_MS / 2 ? about - off : about + (TURN_MS - off);
    const bool sameSong = b.song % SONG_COUNT == w.songIdx;
    if (sameSong && origin == w.bandOriginMs && (w.bandPlaying || b.block * BAR < w.songUntil)) {
        return; // together already, or a late echo from before everybody stopped
    }
    if (!sameSong) {
        turnPage(c, b.song);
    }
    w.bandOriginMs = origin;
    w.bandPlaying = true;
    w.bandFrom = 0;
    w.bandKept = 0xFF;
    w.bandKeptByMe = 0xFF;
    // In time from the next eighth on; what has gone by has gone by.
    const int32_t next = std::max<int32_t>(bandEighth(c) + 1, b.block * BAR);
    w.songSounded = static_cast<uint8_t>(std::clamp<int32_t>(next, 0, bandSongCycle(w.songIdx)));
}

void listen(Ctx &c) {
    PetWorld &w = c.w;
    const NearbyPeer *leader = nullptr;
    for (uint8_t k = 0; k < w.coPlayPeerCount && leader == nullptr; ++k) {
        if (w.bandRankOf[k] != 0xFF && w.coPlayPeers[k].band.playing) {
            leader = &w.coPlayPeers[k];
        }
    }
    // Of those who play the one with the lowest id is right; whoever is not playing just joins in.
    if (leader != nullptr && leader->lastSeenMs == c.now && (!w.bandPlaying || leader->deviceId24 < w.selfId)) {
        follow(c, leader->band);
    }
    for (uint8_t k = 0; k < w.coPlayPeerCount; ++k) {
        const NearbyPeer &p = w.coPlayPeers[k];
        if (w.bandRankOf[k] == 0xFF || p.lastSeenMs != c.now || !p.band.playing || !p.band.keen ||
            p.band.song != w.songIdx) {
            continue;
        }
        const uint8_t phrase = static_cast<uint8_t>(p.band.block / 2U);
        if (w.bandKept == 0xFF || phrase > w.bandKept) {
            w.bandKept = phrase;
        }
        w.bandPlayers = static_cast<uint8_t>(w.bandPlayers | (1U << (w.bandRankOf[k] & 7U)));
    }
}

// All voices are done: applause, on every console on the same beat.
void finale(Ctx &c) {
    PetWorld &w = c.w;
    hearts(c, 2400);
    w.phraseClearUntilMs = c.now + 2400U;
    c.save.happiness = clampAdd(c.save.happiness, 12);
    c.out.saveDirty = true;
    const bool together = (w.bandPlayers & (w.bandPlayers - 1U)) != 0U; // two or more children pressed
    if (together && (w.lastFireworksMs == 0 || c.now - w.lastFireworksMs > FIREWORKS_REST_MS)) {
        startSecret(c, SecretId::FriendFireworks, SecretFrom::Child);
    }
    if (w.songPresses >= 4U) {
        awardStars(c, 3);
    }
}

void playPart(Ctx &c, uint8_t eighth, uint32_t at) {
    PetWorld &w = c.w;
    const Harmony h = songHarmonyAt(w.songIdx, eighth);
    const BandPart part = bandPart(w.songIdx, w.bandRank, w.bandSize, eighth);
    SongNote n{};
    if (eighth >= w.songEntry()) {
        const uint8_t mine = static_cast<uint8_t>(eighth - w.songEntry());
        n = songNoteAt(w.songIdx, songStepAt(w.songIdx, mine));
        n.degree = n.at == mine ? n.degree : 0U;
    }
    if (n.degree != 0U) {
        showNote(c, n, at); // everybody sees the melody, whoever plays it
    }
    if (c.now < w.tuneUntilMs) {
        return;
    }
    if (part == BandPart::Melody || part == BandPart::Second) {
        if (n.degree == 0U) {
            return;
        }
        PartNote p = melodyNote(n, h);
        if (part == BandPart::Second) { // the chord tone below, sung along
            p = PartNote{Voicing{p.v.top != 0U ? p.v.mid : p.v.root, 0, 0}, 58, p.durMs};
        }
        playNote(c, p, at, myTimbre(c), part == BandPart::Melody);
        return;
    }
    PartNote p = backingAt(part, h, eighth);
    if (part == BandPart::Backing && p.level != 0U && w.songIdx != SONG_TWO_TIGERS) { // it is all this console has to say
        p.level = static_cast<uint8_t>(p.level + 18U);
    }
    playNote(c, p, at, myTimbre(c), false);
}

void playOn(Ctx &c) {
    PetWorld &w = c.w;
    while (w.bandPlaying) {
        w.songOriginMs = static_cast<uint32_t>(w.bandOriginMs) + (c.now - c.sync);
        const uint8_t cycle = bandSongCycle(w.songIdx);
        const uint8_t eighth = w.songSounded;
        const uint32_t at = songTimeOf(w, eighth);
        w.songUntil = cycle;
        if (msUntil(c, at) > static_cast<int32_t>(SONG_AHEAD_MS)) {
            return;
        }
        const uint8_t end = bandSongEnd(w.songIdx);
        if (eighth == end) {
            finale(c);
        }
        if (eighth % PHRASE == 0U && eighth > w.bandFrom && w.bandKept != eighth / PHRASE - 1U) {
            if (eighth >= end) { // nobody pressed any more: wait here, or at the beginning of the next song
                turnPage(c, static_cast<uint8_t>(w.songIdx + 1U));
                waitAt(c, 0);
            } else {
                waitAt(c, eighth);
            }
            return;
        }
        if (eighth >= cycle) {
            const int32_t origin = w.bandOriginMs + cycle * static_cast<int32_t>(EIGHTH_MS);
            turnPage(c, static_cast<uint8_t>(w.songIdx + 1U));
            w.bandOriginMs = origin;
            w.bandFrom = 0;
            w.bandKept = 0xFF;
            w.bandKeptByMe = 0xFF;
            continue;
        }
        w.songSounded = static_cast<uint8_t>(eighth + 1U);
        if (msUntil(c, at) < -static_cast<int32_t>(EIGHTH_MS) / 2) {
            continue; // the clock has jumped: do not stammer out what is over
        }
        if (eighth < end) {
            playPart(c, eighth, at);
        }
    }
}

void press(Ctx &c, uint8_t arrow) {
    PetWorld &w = c.w;
    w.lastSongPressMs = stamp(c.now);
    w.songPresses = static_cast<uint8_t>(std::min(250, w.songPresses + 1));
    w.bandPlayers = static_cast<uint8_t>(w.bandPlayers | (1U << (w.bandRank & 7U)));
    const int32_t eighth = w.bandPlaying ? std::max<int32_t>(bandEighth(c), w.bandFrom) : w.songUntil;
    if (!w.bandPlaying) {
        startPlaying(c, w.songUntil);
    } else if (eighth % PHRASE >= LATE_ENOUGH) {
        w.bandKept = w.bandKeptByMe = static_cast<uint8_t>(eighth / PHRASE);
    }
    const Harmony h = songHarmonyAt(w.songIdx, static_cast<uint8_t>(eighth));
    if (arrow == PAD_NONE) {
        sprinkle(c, h);
        playPose(c, BuddyPose::HappyBounce, 480);
        return;
    }
    // The arrow of the melody note that has just begun, or is about to: played along with the tune.
    const uint8_t next = songStepAt(w.songIdx, static_cast<uint8_t>(std::max<int32_t>(0, eighth - w.songEntry())));
    for (uint8_t step = next > 0U ? static_cast<uint8_t>(next - 1U) : 0U; step <= next; ++step) {
        const SongNote n = songNoteAt(w.songIdx, step);
        const int32_t off = msUntil(c, songTimeOf(w, static_cast<uint8_t>(n.at + w.songEntry())));
        if (n.degree != 0U && degreeToPad(n.degree) == arrow && std::abs(off) <= 450) {
            playFreeNote(c, n.degree, h);
            showNote(c, n, c.now);
            w.phraseClearUntilMs = std::max(w.phraseClearUntilMs, c.now + 500U);
            playPose(c, BuddyPose::HappyBounce, 480);
            return;
        }
    }
    playFreeNote(c, padToDegree(arrow), h);
}

} // namespace

bool stepBand(Ctx &c, uint8_t arrow) {
    PetWorld &w = c.w;
    const bool before = w.bandSize >= 2U;
    if (!countHeads(c)) {
        if (before) {
            closeBand(c);
        }
        return false;
    }
    if (!before) {
        openBand(c);
    }
    listen(c);
    if (arrow != PAD_NONE || c.btn.aPressed || (c.btn.a && c.now - w.lastSongPressMs >= 600U && c.tapA.heldMs > 0U)) {
        press(c, arrow); // A held down keeps the band going, with a bell on every beat
    }
    playOn(c);
    if (!w.bandPlaying) {
        return true;
    }
    w.lastActivityMs = c.now;
    w.songStep = songStepAt(w.songIdx, static_cast<uint8_t>(std::max<int32_t>(0, bandEighth(c) + 1 - w.songEntry())));
    // The more children press, the faster the string of lights fills up.
    int playing = w.lastSongPressMs != 0 && c.now - w.lastSongPressMs < PRESSING_MS ? 1 : 0;
    for (uint8_t k = 0; k < w.coPlayPeerCount; ++k) {
        playing += w.bandRankOf[k] != 0xFF && w.coPlayPeers[k].band.keen ? 1 : 0;
    }
    c.heat += static_cast<float>(playing) * 0.43f * c.dt; // 13 a second each, and it cools by 12
    return true;
}

BandState bandNews(const Ctx &c) {
    const PetWorld &w = c.w;
    BandState b{};
    b.inMusic = w.mode == WorldMode::GameMusicEcho && w.socialJoined;
    if (!b.inMusic) {
        return b;
    }
    b.song = w.songIdx;
    if (w.bandSize < 2U || !w.bandPlaying) {
        b.block = static_cast<uint8_t>(w.songUntil / BAR);
        return b;
    }
    const int32_t eighth = std::clamp<int32_t>(bandEighth(c), w.bandFrom, SONG_MAX_EIGHTHS - 1);
    b.playing = true;
    b.block = static_cast<uint8_t>(eighth / BAR);
    b.offset = static_cast<uint8_t>(wrap(w.bandOriginMs, TURN_MS) / static_cast<int32_t>(EIGHTH_MS));
    b.keen = w.bandKeptByMe == eighth / PHRASE;
    return b;
}

} // namespace world
