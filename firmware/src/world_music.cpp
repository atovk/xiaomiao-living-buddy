#include "world_internal.h"

#include "ui_theme.h"

namespace world {

namespace {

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

void advanceSong(Ctx &c, bool phraseEnd) {
    PetWorld &w = c.w;
    w.songStep++;
    if (phraseEnd) {
        w.phraseClearUntilMs = c.now + 1100U;
        c.save.happiness = clampAdd(c.save.happiness, 4);
        c.out.saveDirty = true;
    }
    if (w.songStep < songLength(w.songIdx)) {
        return;
    }
    // Whole song done: straight on to the next one, so the A button never stops making music.
    w.songStep = 0;
    w.songIdx = static_cast<uint8_t>((w.songIdx + 1U) % SONG_COUNT);
    hearts(c, 1600);
    w.phraseClearUntilMs = c.now + 1600U;
    c.save.happiness = clampAdd(c.save.happiness, 12);
    awardStars(c, 3); // keeps the closing chord unless the Buddy grows up on it
}

} // namespace

void enterMusic(Ctx &c, uint8_t songIdx, int originX) {
    PetWorld &w = c.w;
    w.songIdx = static_cast<uint8_t>(songIdx % SONG_COUNT);
    w.songStep = 0;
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
    if (c.out.ledMode == LedMode::Off || c.out.ledMode == LedMode::FireflyPeer ||
        c.out.ledMode == LedMode::RadarSearching) {
        c.out.ledMode = LedMode::MusicBeat;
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
    if (arrow == PAD_NONE && !c.btn.aPressed) {
        w.pose = (c.now < w.poseUntilMs) ? w.timedPose
                 : w.hasLiveBlePeer      ? BuddyPose::DancingSway
                                         : BuddyPose::IdleBreathe;
        return;
    }

    // A always plays the next note of the song. An arrow does too when it is the right one;
    // otherwise it plays its own chord: there are no wrong notes, only free ones.
    const SongNote next = songNoteAt(w.songIdx, w.songStep);
    const uint8_t expected = degreeToPad(next.degree);
    const bool onSong = arrow == PAD_NONE || arrow == expected;
    const uint8_t pad = onSong ? expected : arrow;
    const uint8_t degree = onSong ? next.degree : padToDegree(arrow);
    const bool held = onSong && next.phraseEnd;

    w.activeNotePad = pad;
    w.noteHighlightUntilMs = c.now + (held ? 440U : 340U);
    w.noteHitMs = stamp(c.now);
    w.noteHitDegree = degree;
    c.out.sfx = degreeSound(degree, held);
    c.out.sfxPitchMul = 1.0f; // concert pitch: everybody nearby is in tune
    c.out.txPeerAction = PeerAction::SingNote;
    c.out.txPeerParam =
        static_cast<uint8_t>(0x40U | (onSong ? 0x80U : 0x00U) | (w.songIdx << 4) | degree);
    c.out.txPeerTargetId = 0;
    playPose(c, onSong ? BuddyPose::HappyBounce : BuddyPose::SingingNote, onSong ? 480 : 420);

    if (onSong) {
        w.lastLocalSongNoteMs = stamp(c.now);
        advanceSong(c, next.phraseEnd);
    }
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
