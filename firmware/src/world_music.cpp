#include "world_internal.h"

#include <algorithm>

#include "ui_theme.h"

// The music screen for one child. A song is not a tape and not a drum machine:
//  * A brings in the next beat, with the quick notes that belong to it, and the music box underneath.
//  * Press slowly and the song waits for you; press along and it keeps your time.
//  * Press like mad and it does not race: the melody stays on the beat and the extra presses sprinkle
//    little bells over it.
//  * Keep A down and it plays on by itself, like a music box.
//  * The arrow that is lit does the same as A, the others play their own note. There are no wrong ones.
namespace world {

namespace {

constexpr uint32_t MASHING_MS = 350;   // two presses closer than this are not meant as notes of the song
constexpr int32_t ON_THE_BEAT_MS = 60; // nobody hears the difference: the song keeps its pace
constexpr int32_t EARLY_MS = 150;      // a press this early still brings the beat, and the song speeds up a little
constexpr uint32_t MUSIC_BOX_MS = 400; // A held this long

// Two friends on the same chord within a moment, or three playing at once.
bool playedTogether(const PetWorld &w, uint8_t pad, uint32_t now) {
    if (!w.hasLiveBlePeer) {
        return false;
    }
    if (w.lastPeerRxPad == pad && w.lastPeerRxPadMs != 0 && now - w.lastPeerRxPadMs <= 900U) {
        return true;
    }
    return w.coPlayPeerCount >= 2U && w.recentChordPeerIds[0] != 0U && w.recentChordPeerIds[1] != 0U &&
           now - w.recentChordPeerMs[0] <= 1800U && now - w.recentChordPeerMs[1] <= 1800U;
}

void tellFriends(Ctx &c, uint8_t degree) {
    c.out.txPeerAction = PeerAction::SingNote;
    c.out.txPeerParam = static_cast<uint8_t>(0x40U | degree);
    c.out.txPeerTargetId = 0;
}

uint32_t nextBeatMs(const PetWorld &w) {
    return songTimeOf(w, w.songUntil);
}

// The next beat of the song, sounding at `atMs`: its note and the quick ones before the beat after it.
void bringBeat(Ctx &c, uint32_t atMs) {
    PetWorld &w = c.w;
    if (w.songStep >= songLength(w.songIdx)) {
        turnPage(c, static_cast<uint8_t>(w.songIdx + 1U));
    }
    const SongNote n = songNoteAt(w.songIdx, w.songStep);
    w.songOriginMs = atMs - n.at * EIGHTH_MS;
    w.songSounded = n.at;
    w.songStep = songNextCue(w.songIdx, w.songStep);
    w.songUntil = songNoteAt(w.songIdx, w.songStep).at;
    w.songQueued = false;
    w.activeNotePad = degreeToPad(n.degree);
    w.noteHighlightUntilMs = c.now + 340U;
    tellFriends(c, n.degree);
    if (w.songStep < songLength(w.songIdx)) {
        return;
    }
    // The whole song: straight on to the next one, so the A button never stops making music.
    hearts(c, 1600);
    w.phraseClearUntilMs = c.now + 1600U;
    c.save.happiness = clampAdd(c.save.happiness, 12);
    if (w.songPresses >= 4U) {
        awardStars(c, 3);
    }
}

void pressA(Ctx &c) {
    PetWorld &w = c.w;
    const int32_t early = msUntil(c, nextBeatMs(w));
    const bool mashing = w.lastSongPressMs != 0 && c.now - w.lastSongPressMs < MASHING_MS;
    w.lastSongPressMs = stamp(c.now);
    w.songPresses = static_cast<uint8_t>(std::min(250, w.songPresses + 1));
    if (early <= (mashing ? ON_THE_BEAT_MS : EARLY_MS)) {
        bringBeat(c, std::abs(early) <= ON_THE_BEAT_MS ? nextBeatMs(w) : c.now);
        playPose(c, BuddyPose::HappyBounce, 480);
        return;
    }
    playPose(c, BuddyPose::SingingNote, 420);
    const int32_t off = w.songCueMs != 0 ? std::abs(msUntil(c, w.songCueMs)) : EARLY_MS;
    if (off <= ON_THE_BEAT_MS) {
        return; // the beat that comes by itself just now: this is the note the press was meant for
    }
    w.songQueued = w.songQueued || off >= EARLY_MS;
    sprinkle(c, songHarmonyAt(w.songIdx, static_cast<uint8_t>(std::max<int32_t>(0, songClockMs(w, c.now)) / EIGHTH_MS)));
}

void pressArrow(Ctx &c, uint8_t arrow) {
    PetWorld &w = c.w;
    const bool over = w.songStep >= songLength(w.songIdx);
    const SongNote next = over ? songNoteAt(static_cast<uint8_t>(w.songIdx + 1U), 0) : songNoteAt(w.songIdx, w.songStep);
    w.lastSongPressMs = stamp(c.now);
    if (degreeToPad(next.degree) == arrow) {
        const bool onBeat = std::abs(msUntil(c, nextBeatMs(w))) <= ON_THE_BEAT_MS;
        w.songPresses = static_cast<uint8_t>(std::min(250, w.songPresses + 1));
        bringBeat(c, onBeat ? nextBeatMs(w) : c.now);
        playPose(c, BuddyPose::HappyBounce, 480);
        return;
    }
    const uint8_t degree = padToDegree(arrow);
    const bool waiting = msUntil(c, nextBeatMs(w)) <= 0;
    const uint8_t eighth = static_cast<uint8_t>(std::max<int32_t>(0, songClockMs(w, c.now)) / EIGHTH_MS);
    playFreeNote(c, degree, waiting ? harmonyFor(degree) : songHarmonyAt(w.songIdx, eighth));
}

// Melody and music box, up to where the presses have carried the song.
void soundSong(Ctx &c) {
    PetWorld &w = c.w;
    while (w.songSounded < w.songUntil && msUntil(c, songTimeOf(w, w.songSounded)) <= static_cast<int32_t>(SONG_AHEAD_MS)) {
        const uint8_t eighth = w.songSounded++;
        const uint32_t at = songTimeOf(w, eighth);
        const Harmony h = songHarmonyAt(w.songIdx, eighth);
        const SongNote n = songNoteAt(w.songIdx, songStepAt(w.songIdx, eighth));
        if (n.degree != 0U && n.at == eighth) {
            playNote(c, melodyNote(n, h), at, myTimbre(c), true);
            showNote(c, n, at);
        }
        playNote(c, backingAt(BandPart::Backing, h, eighth), at, myTimbre(c), false);
    }
}

void stepSong(Ctx &c, uint8_t arrow) {
    PetWorld &w = c.w;
    if (arrow != PAD_NONE) {
        pressArrow(c, arrow);
    } else if (c.btn.aPressed) {
        pressA(c);
    }
    const bool musicBox = c.btn.a && c.tapA.heldMs >= MUSIC_BOX_MS;
    if ((w.songQueued || musicBox) && msUntil(c, nextBeatMs(w)) <= static_cast<int32_t>(SONG_AHEAD_MS)) {
        const uint32_t beat = nextBeatMs(w);
        bringBeat(c, msUntil(c, beat) < -ON_THE_BEAT_MS ? c.now : beat);
        w.songCueMs = stamp(beat);
        w.lastActivityMs = c.now;
        if (c.now >= w.poseUntilMs) {
            playPose(c, BuddyPose::DancingSway, 700);
        }
    }
    soundSong(c);
    if (w.songStep >= songLength(w.songIdx) && msUntil(c, nextBeatMs(w)) <= 0) {
        turnPage(c, static_cast<uint8_t>(w.songIdx + 1U)); // the last note has rung out
    }
}

} // namespace

uint8_t myTimbre(const Ctx &c) {
    return buddyChordTimbre(c.save.dna);
}

PartNote melodyNote(const SongNote &n, Harmony h) {
    const uint32_t ring = std::clamp<uint32_t>(n.eighths * EIGHTH_MS + 350U, 650U, 1700U);
    return PartNote{melodyVoicing(n.degree, h), 80, static_cast<uint16_t>(ring)};
}

void showNote(Ctx &c, const SongNote &n, uint32_t atMs) {
    PetWorld &w = c.w;
    w.noteHitMs = stamp(atMs);
    w.noteHitDegree = n.degree;
    if (n.phraseEnd) {
        w.phraseClearUntilMs = std::max(w.phraseClearUntilMs, atMs + 1100U);
        c.save.happiness = clampAdd(c.save.happiness, 4);
        c.out.saveDirty = true;
    }
}

void turnPage(Ctx &c, uint8_t songIdx) {
    PetWorld &w = c.w;
    w.songIdx = static_cast<uint8_t>(songIdx % SONG_COUNT);
    w.songStep = 0;
    w.songOriginMs = c.now;
    w.songSounded = 0;
    w.songUntil = 0;
    w.songQueued = false;
    w.songPresses = 0;
    w.bandPlayers = 0;
}

void sprinkle(Ctx &c, Harmony h) {
    playNote(c, ornament(h, c.w.ornamentCount++), c.now, myTimbre(c), false);
}

void playFreeNote(Ctx &c, uint8_t degree, Harmony h) {
    PetWorld &w = c.w;
    playNote(c, PartNote{melodyVoicing(degree, h), 76, 950}, c.now, myTimbre(c), true);
    w.activeNotePad = degreeToPad(degree);
    w.noteHighlightUntilMs = c.now + 340U;
    playPose(c, BuddyPose::SingingNote, 420);
    tellFriends(c, degree);
}

void enterMusic(Ctx &c, uint8_t songIdx, int originX) {
    PetWorld &w = c.w;
    turnPage(c, songIdx);
    w.songCueMs = 0;
    w.lastSongPressMs = 0;
    w.bandSize = 0;
    w.bandPlaying = false;
    w.activeNotePad = PAD_NONE;
    w.noteHitMs = 0;
    w.phraseClearUntilMs = 0;
    w.melodyLen = 0;
    w.melody = MelodyMatch{};
    w.bandInviteUntilMs = 0;
    changeMode(c, WorldMode::GameMusicEcho, originX);
}

void stepMusic(Ctx &c) {
    PetWorld &w = c.w;
    if (c.btn.bPressed) {
        goHome(c);
        say(c, SoundEffect::UiCancel);
        return;
    }
    if (c.now >= w.noteHighlightUntilMs) {
        w.activeNotePad = PAD_NONE;
    }
    if (w.melody.candidate != SecretId::None && c.now - w.lastMelodyNoteMs > 5000U) {
        w.melody = MelodyMatch{};
        w.melodyLen = 0;
    }

    // The whole console is a maraca.
    if (c.sens.strongShake || c.knock) {
        if (c.sens.strongShake) {
            w.lastShakeMs = stamp(c.now);
        }
        w.dandelionUntilMs = c.now + 1200U;
        playPose(c, BuddyPose::DancingSway, 500);
        c.out.sfx = SoundEffect::MaracaShake;
    }

    const uint8_t arrow = c.btn.leftPressed    ? PAD_LEFT
                          : c.btn.downPressed  ? PAD_DOWN
                          : c.btn.rightPressed ? PAD_RIGHT
                          : c.btn.upPressed    ? PAD_UP
                                               : PAD_NONE;
    if (!stepBand(c, arrow)) {
        stepSong(c, arrow);
    }
    if (c.out.ledMode == LedMode::Off || c.out.ledMode == LedMode::FireflyPeer ||
        c.out.ledMode == LedMode::RadarSearching) {
        c.out.ledMode = LedMode::MusicBeat;
        c.out.ledClockMs = c.now - w.songOriginMs;
    }
    w.pose = (c.now < w.poseUntilMs)                 ? w.timedPose
             : (w.hasLiveBlePeer || w.bandPlaying) ? BuddyPose::DancingSway
                                                     : BuddyPose::IdleBreathe;
    if (arrow == PAD_NONE) {
        return; // secrets need deliberate arrows, the song on A is never interrupted
    }
    const uint32_t lastShow = w.secretStartMs;
    noteForMelody(c, arrow);
    if (w.secretStartMs != lastShow) {
        return;
    }
    if (playedTogether(w, arrow, c.now)) {
        w.lastPeerRxPad = PAD_NONE;
        hearts(c, 1200);
        if (w.secretStartMs == 0 || c.now - w.secretStartMs > 20000U) {
            startSecret(c, SecretId::SyncSupernova, SecretFrom::Child);
        }
    }
}

} // namespace world
