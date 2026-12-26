#include "pet_world.h"

#include <algorithm>
#include <cmath>

#include "world_internal.h"

namespace {

using namespace world;

void stepAmbience(Ctx &c) {
    PetWorld &w = c.w;
    float target = std::clamp(c.sens.rollDeg / 30.0f, -1.0f, 1.0f);
    if (secretShowing(w, SecretId::SnowGlobe, c.now) && c.btn.left != c.btn.right) {
        target = c.btn.left ? -1.0f : 1.0f; // the arrows blow the snow about
    }
    w.lean += (target - w.lean) * std::min(1.0f, 0.18f * c.dt);

    // Real room light -> sky, with hysteresis so a passing shadow does not flip day and night.
    const int light = c.sens.ambientLightPct;
    SkyPhase next = w.sky;
    switch (w.sky) {
    case SkyPhase::Day:
        if (light < 36) next = SkyPhase::Dusk;
        break;
    case SkyPhase::Dusk:
        if (light > 46) next = SkyPhase::Day;
        if (light < 16) next = SkyPhase::Night;
        break;
    case SkyPhase::Night:
        if (light > 24) next = SkyPhase::Dusk;
        break;
    }
    if (next != w.sky && !c.sens.peekabooHidden) {
        w.sky = next;
        w.skyChangedMs = c.now;
    }
}

void stepStatDrift(Ctx &c) {
    // Never punishing: levels stop well above empty and nothing ever gets ill.
    if (c.now - c.w.lastStatDecayMs < 45000U) {
        return;
    }
    c.w.lastStatDecayMs = c.now;
    if (!c.w.sleeping) {
        if (c.save.fullness > 22) c.save.fullness--;
        if (c.save.happiness > 25) c.save.happiness--;
        c.out.saveDirty = true;
    }
}

void stepScreens(Ctx &c) {
    // Put down in the middle of a game: go home, so that the Buddy can take its nap.
    if (c.w.mode != WorldMode::MainStage && c.now - c.w.lastActivityMs >= 120000U) {
        goHome(c);
    }
    switch (c.w.mode) {
    case WorldMode::GameFeedCount:
        stepFeed(c);
        break;
    case WorldMode::GameMusicEcho:
        stepMusic(c);
        break;
    case WorldMode::AlbumCard:
        stepMe(c);
        break;
    case WorldMode::ResetConfirm:
        stepResetConfirm(c);
        break;
    default:
        stepHome(c);
        break;
    }
}

} // namespace

void petWorldInit(PetWorld &world, const PersistentSave &save, uint32_t seedSalt, uint32_t nowMs) {
    const uint32_t selfId = world.selfId;
    world = PetWorld{};
    world.selfId = selfId;
    world.rngState = seedSalt ^ 0xA55A3C3CU ^ (nowMs + 17U);
    world.lastActivityMs = nowMs;
    world.lastCuddleMs = nowMs;
    world.lastStatDecayMs = nowMs;
    world.lastStepMs = nowMs;
    world.nextAnticMs = nowMs + 9000U;
    world.mode = save.adopted ? WorldMode::MainStage : WorldMode::HatchingEgg;
    world.pose = save.adopted ? BuddyPose::IdleBreathe : BuddyPose::EggRock;
}

uint8_t needCueDockIndex(NeedCue cue) {
    switch (cue) {
    case NeedCue::HungryBerry:
        return DOCK_FEED;
    case NeedCue::WantMusic:
        return DOCK_MUSIC;
    case NeedCue::WantHug:
        return DOCK_CARE;
    case NeedCue::SleepyMoon:
        return DOCK_SLEEP;
    default:
        return 0xFF;
    }
}

uint8_t volumeBars(uint8_t volumeMode) {
    if (volumeMode == 1) return 1;
    if (volumeMode == 3) return 3;
    return 2;
}

void petWorldStep(
    PetWorld &w,
    PersistentSave &save,
    const ButtonInput &buttons,
    const SensorSnapshot &sensors,
    const NearbyPeer *coPlayPeers,
    size_t coPlayPeerCount,
    bool radarNearby,
    const IncomingPeerEvent *peerEvents,
    size_t peerEventCount,
    uint64_t efuseMac,
    uint32_t hwTrng,
    uint32_t nowMs,
    uint32_t syncMs,
    PetWorldOutput &out,
    const AmbientCommotion &commotion) {
    out = PetWorldOutput{};
    Ctx c{w,          save,           buttons,  sensors, coPlayPeers, coPlayPeerCount, radarNearby,
          peerEvents, peerEventCount, efuseMac, hwTrng,  nowMs,       syncMs,          out,        commotion};

    if (w.lastStepMs != 0 && nowMs > w.lastStepMs) {
        c.dt = static_cast<float>(std::min<uint32_t>(100U, nowMs - w.lastStepMs)) / 33.0f;
    }
    w.lastStepMs = nowMs;
    c.pitch = voicePitchMultiplier(save.dna, static_cast<GrowthStage>(save.stage));
    out.sfxPitchMul = c.pitch;

    c.anyPress = buttons.upPressed || buttons.downPressed || buttons.leftPressed || buttons.rightPressed ||
                 buttons.aPressed || buttons.bPressed;
    if (c.anyPress) {
        w.lastButtonMs = stamp(nowMs);
    }
    // Pressing a stiff button jolts the case: only count knocks that are not a button or a shake.
    c.knock = sensors.shellTapOrBlow && (w.lastButtonMs == 0 || nowMs - w.lastButtonMs > 250U) &&
              (w.lastShakeMs == 0 || nowMs - w.lastShakeMs > 900U);
    if (c.anyPress || sensors.strongShake || c.knock) {
        w.lastActivityMs = nowMs;
    }
    c.tapA = trackGesture(w.holdA, buttons.a, buttons.aPressed, nowMs);
    c.tapB = trackGesture(w.holdB, buttons.b, buttons.bPressed, nowMs);
    c.strokeUp = trackGesture(w.holdUp, buttons.up, buttons.upPressed, nowMs);

    if (!save.adopted || w.mode == WorldMode::HatchingEgg) {
        w.mode = WorldMode::HatchingEgg;
        stepEgg(c);
        return;
    }

    const bool joinedFlipped = stepSocialHold(c);
    stepStatDrift(c);
    stepAmbience(c);
    syncFriends(c);
    handleFriendActions(c);
    stepGift(c);
    stepVisitor(c);
    stepFriendPoses(c);
    stepSecrets(c);
    out.ledMode = ambientLed(c);
    out.ledClockMs = syncMs;
    if (joinedFlipped) {
        w.pose = w.timedPose; // the wave / bounce that answers the 5 s hold
    } else {
        stepScreens(c);
    }
    stepHeat(c);
    w.band = bandNews(c);
}
