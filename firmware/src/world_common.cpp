#include "world_internal.h"

#include <algorithm>

#include "ui_theme.h"

namespace world {

uint32_t nextRand(PetWorld &w) {
    uint32_t x = w.rngState ? w.rngState : 0x9E3779B9U;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    w.rngState = x;
    return x;
}

uint8_t clampAdd(uint8_t value, int delta) {
    return static_cast<uint8_t>(std::clamp(static_cast<int>(value) + delta, 0, 100));
}

uint32_t stamp(uint32_t nowMs) {
    return nowMs == 0 ? 1U : nowMs;
}

void playPose(Ctx &c, BuddyPose pose, uint32_t durationMs) {
    c.w.timedPose = pose;
    c.w.poseUntilMs = c.now + durationMs;
    c.w.pose = pose;
}

void say(Ctx &c, SoundEffect sfx) {
    c.out.sfx = sfx;
    c.out.sfxPitchMul = c.pitch;
}

void clickStep(Ctx &c, int index) {
    static const float kPentatonic[5] = {1.0f, 1.1225f, 1.2599f, 1.4983f, 1.6818f};
    c.out.sfx = SoundEffect::UiMove;
    c.out.sfxPitchMul = kPentatonic[((index % 5) + 5) % 5];
}

void hearts(Ctx &c, uint32_t durationMs) {
    c.w.heartBurstUntilMs = c.now + durationMs;
}

void playNote(Ctx &c, const PartNote &p, uint32_t atMs, uint8_t timbre, bool lead) {
    if (p.level == 0U || c.out.toneCount >= MAX_TONES) {
        return;
    }
    const int32_t wait = msUntil(c, atMs);
    c.out.tones[c.out.toneCount++] = Tone{p.v.root, p.v.mid, p.v.top, p.level, p.durMs,
                                          static_cast<uint16_t>(std::clamp<int32_t>(wait, 0, 1000)), timbre, lead};
}

void releaseHolds(PetWorld &w) {
    w.holdA.downMs = 0;
    w.holdB.downMs = 0;
    w.holdUp.downMs = 0;
}

void changeMode(Ctx &c, WorldMode mode, int originX, bool leaving) {
    releaseHolds(c.w);
    c.w.mode = mode;
    c.w.modeOriginX = static_cast<int16_t>(originX);
    c.w.modeLeaving = leaving;
    c.w.modeChangedMs = stamp(c.now);
    c.w.hintSecret = SecretId::None;
}

void goHome(Ctx &c) {
    PetWorld &w = c.w;
    // The screen folds back into the dock icon it came from.
    const int origin = (w.mode == WorldMode::GameFeedCount)   ? dockIconX(DOCK_FEED)
                       : (w.mode == WorldMode::GameMusicEcho) ? dockIconX(DOCK_MUSIC)
                                                              : SCREEN_CX;
    changeMode(c, WorldMode::MainStage, origin, true);
    w.golden.active = false;
    w.activeNotePad = PAD_NONE;
    w.bandSize = 0;
    w.bandPlaying = false;
    w.melodyLen = 0;
    w.melody = MelodyMatch{};
}

void awardStars(Ctx &c, uint8_t stars) {
    const uint8_t oldStage = c.save.stage;
    if (c.save.stars <= 60000U) {
        c.save.stars = static_cast<uint16_t>(c.save.stars + stars);
    }
    c.save.stage = std::max(oldStage, static_cast<uint8_t>(stageForStars(c.save.stars, c.save.adopted)));
    c.out.saveDirty = true;
    if (c.save.stage != oldStage) {
        playPose(c, BuddyPose::EvolvingHalo, 2400);
        c.out.sfx = SoundEffect::PetEvolveStar;
        c.out.ledMode = LedMode::Celebrate;
        c.out.saveImmediate = true;
    }
}

void awardCareStars(Ctx &c, uint8_t stars) {
    c.out.saveDirty = true;
    if (c.w.lastCareStarMs != 0 && c.now - c.w.lastCareStarMs < 45000U) {
        return;
    }
    c.w.lastCareStarMs = stamp(c.now);
    awardStars(c, stars);
}

void answerNeed(Ctx &c, NeedCue need, uint32_t quietMs) {
    c.w.needSnoozeUntilMs[static_cast<uint8_t>(need)] = c.now + quietMs;
    if (c.w.needCue == need) {
        c.w.needCue = NeedCue::None;
    }
}

} // namespace world
