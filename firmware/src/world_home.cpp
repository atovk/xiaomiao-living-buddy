#include "world_internal.h"

#include <algorithm>
#include <cmath>

#include "ui_theme.h"

namespace world {

namespace {

constexpr float SOLO_X = 80.0f;
constexpr float DUO_X = 42.0f; // the friend mirrors this at 160 - 42
constexpr uint32_t MISSES_YOU_MS = 600000; // ten minutes without a cuddle

// ---- Where it stands, what it looks at ----

void stepStagePosition(Ctx &c) {
    PetWorld &w = c.w;
    w.butterflyPhase += 0.045f * c.dt;
    if (w.butterflyPhase > 62.831853f) { // 20 pi: both sin(p) and cos(0.7 p) are back at the start
        w.butterflyPhase -= 62.831853f;
    }
    const bool duo = coPlayActive(w) && w.coPlayPeerCount < 2U;
    w.buddyX += ((duo ? DUO_X : SOLO_X) - w.buddyX) * std::min(1.0f, 0.24f * c.dt);

    if (duo) {
        w.gazeX = 2;
    } else if (!w.socialJoined && w.ambientBuzzLevel > 0) {
        w.gazeX = (((c.now / BLINK_MS) & 1U) == 0U) ? -2 : 2; // where is all that fun coming from?
    } else if (std::fabs(c.sens.rollDeg) > 8.0f) {
        w.gazeX = (c.sens.rollDeg > 0.0f) ? 2 : -2;
    } else {
        w.gazeX = static_cast<int8_t>(std::lround(std::sin(w.butterflyPhase) * 1.6f));
    }
}

// ---- Sleep ----

void wakeUp(Ctx &c) {
    PetWorld &w = c.w;
    w.sleeping = false;
    releaseHolds(w); // the button that woke it up does nothing else
    // Just woken in a dark room: do not start yawning for bed again straight away.
    answerNeed(c, NeedCue::SleepyMoon, 180000U);
    playPose(c, BuddyPose::YawnStretch, 900);
    say(c, SoundEffect::PetHappyCoo);
}

void stepSleep(Ctx &c) {
    PetWorld &w = c.w;
    w.pose = BuddyPose::SleepingZzz;
    if (c.anyPress || c.sens.strongShake || c.knock) {
        wakeUp(c);
        return;
    }
    if (w.sleepByChild && !w.dreamed && c.now - w.sleepStartMs >= 12000U) {
        w.dreamed = true;
        startSecret(c, SecretId::DreamWhale, SecretFrom::Child);
    }
}

// ---- Cuddles ----

bool isCold(const Ctx &c) { // with a little hysteresis while it is showing
    return c.sens.tempCelsius < (c.w.needCue == NeedCue::WantHug ? 20.3f : 19.5f);
}

void cuddled(Ctx &c) {
    c.w.lastCuddleMs = c.now;
    answerNeed(c, NeedCue::WantHug, 240000U);
}

// ---- Playing with the body of the console ----

// Cover the light sensor or turn the console face down, then show yourself again.
bool stepPeekaboo(Ctx &c) {
    PetWorld &w = c.w;
    if (c.sens.peekabooHidden) {
        if (!w.peekabooArmed) {
            w.peekabooArmed = true;
            say(c, SoundEffect::PetPeekabooHide);
        }
        w.pose = BuddyPose::CoverEyes;
        return true;
    }
    if (!w.peekabooArmed) {
        return false;
    }
    w.peekabooArmed = false;
    w.lastActivityMs = c.now;
    const bool again = w.lastPeekMs != 0 && c.now - w.lastPeekMs <= 25000U;
    w.lastPeekMs = stamp(c.now);
    w.peekStreak = again ? static_cast<uint8_t>(w.peekStreak + 1U) : 1U;
    if (w.peekStreak >= 3U) {
        w.peekStreak = 0;
        if (startSecret(c, SecretId::PeekMaster, SecretFrom::Child)) {
            return true;
        }
    }
    hearts(c, 1600);
    c.save.happiness = clampAdd(c.save.happiness, 8);
    playPose(c, BuddyPose::PeekabooJump, 1300);
    say(c, SoundEffect::PetPeekabooPop);
    awardCareStars(c, 1);
    return true;
}

// True when the frame is used up (a secret started, or it fell asleep).
bool stepBodyTouches(Ctx &c) {
    PetWorld &w = c.w;
    if (detectBodySecrets(c)) {
        return true;
    }
    if (c.sens.strongShake) {
        playPose(c, BuddyPose::DizzyStars, 2000); // a pat (UP) cures it at once
        say(c, SoundEffect::PetDizzyWobble);
    } else if (c.knock) {
        w.dandelionUntilMs = c.now + 2400U;
        if (!(w.timedPose == BuddyPose::DizzyStars && c.now < w.poseUntilMs)) {
            playPose(c, BuddyPose::CuriousTilt, 900);
            say(c, SoundEffect::PetCuriousTilt);
            // "Who's there?" gets more excited with every knock.
            c.out.sfxPitchMul = c.pitch * (1.0f + 0.12f * static_cast<float>(w.knockStreak - 1U));
        }
    }

    const bool bedtime = c.sens.ambientLightPct < 28 || w.needCue == NeedCue::SleepyMoon;
    if (c.sens.gentleRocking && bedtime && (w.lastButtonMs == 0 || c.now - w.lastButtonMs > 4000U)) {
        fallAsleep(c, true);
        awardCareStars(c, 1);
        return true;
    }

    if (c.sens.handWarming && (w.lastWarmRewardMs == 0 || c.now - w.lastWarmRewardMs > 20000U)) {
        w.lastWarmRewardMs = stamp(c.now);
        w.warmAuraUntilMs = c.now + 2600U;
        hearts(c, 1400);
        c.save.happiness = clampAdd(c.save.happiness, 8);
        playPose(c, BuddyPose::WarmGlow, 1500);
        say(c, SoundEffect::PetWarmPurr);
        awardCareStars(c, w.needCue == NeedCue::WantHug ? 2 : 1);
        cuddled(c);
    }
    return false;
}

// ---- Needs ----

void stepNeeds(Ctx &c) {
    PetWorld &w = c.w;
    const auto wants = [&](NeedCue need, bool condition) {
        return condition && c.now >= w.needSnoozeUntilMs[static_cast<uint8_t>(need)];
    };
    // Small hysteresis: a need that is already showing holds on a little past its threshold.
    const auto held = [&](NeedCue need) { return w.needCue == need ? 1 : 0; };
    NeedCue next = NeedCue::None;
    if (wants(NeedCue::HungryBerry, c.save.fullness < 45 + 8 * held(NeedCue::HungryBerry))) {
        next = NeedCue::HungryBerry;
    } else if (wants(NeedCue::WantHug, isCold(c))) {
        next = NeedCue::WantHug;
    } else if (wants(NeedCue::SleepyMoon, c.sens.ambientLightPct < 18 + 6 * held(NeedCue::SleepyMoon))) {
        next = NeedCue::SleepyMoon;
    } else if (wants(NeedCue::WantMusic, c.save.happiness < 55 + 8 * held(NeedCue::WantMusic))) {
        next = NeedCue::WantMusic;
    } else if (wants(NeedCue::WantHug, c.now - w.lastCuddleMs >= MISSES_YOU_MS)) {
        next = NeedCue::WantHug;
    }
    w.needCue = next;
}

// ---- Buttons ----

void moveDock(Ctx &c, int delta) {
    PetWorld &w = c.w;
    w.dockPrevIdx = w.dockIdx;
    w.dockIdx = static_cast<uint8_t>((w.dockIdx + DOCK_COUNT + delta) % DOCK_COUNT);
    w.dockMovedMs = stamp(c.now);
    clickStep(c, w.dockIdx);
}

// UP: pat the Buddy, or wave when somebody is there to wave back.
void greet(Ctx &c) {
    PetWorld &w = c.w;
    hearts(c, 1400);
    c.save.happiness = clampAdd(c.save.happiness, 6);
    c.out.saveDirty = true;
    say(c, SoundEffect::PetHappyCoo);
    if (!coPlayActive(w)) {
        cuddled(c);
        playPose(c, BuddyPose::HappyBounce, 1100);
        return;
    }
    playPose(c, BuddyPose::WavingFriend, 1200);
    w.lastWaveSentMs = stamp(c.now);
    if (w.hasLiveBlePeer) {
        c.out.txPeerAction = PeerAction::Wave;
        c.out.txPeerTargetId = 0;
    } else {
        w.visitorReplyMs = c.now + 450U;
        c.heat += 20.0f;
    }
}

// Keep UP pressed: long strokes, purring.
void stepStroking(Ctx &c) {
    PetWorld &w = c.w;
    if (c.strokeUp.heldMs < 600U || c.now - w.lastStrokeMs < 800U) {
        return;
    }
    w.lastStrokeMs = c.now;
    w.lastActivityMs = c.now;
    hearts(c, 900);
    c.save.happiness = clampAdd(c.save.happiness, 2);
    playPose(c, BuddyPose::WarmGlow, 950);
    say(c, SoundEffect::PetWarmPurr);
    cuddled(c);
}

// B: poke the Buddy. Poke - giggle - somersault.
void poke(Ctx &c) {
    PetWorld &w = c.w;
    if (w.soloVisitorActive) {
        w.soloVisitorActive = false;
        say(c, SoundEffect::UiCancel);
        return;
    }
    const bool again = w.bTapStreak > 0 && c.now - w.lastBTapMs <= 600U;
    w.bTapStreak = again ? static_cast<uint8_t>(w.bTapStreak + 1U) : 1U;
    w.lastBTapMs = c.now;
    if (w.bTapStreak >= 3U) {
        w.bTapStreak = 0;
        if (startSecret(c, SecretId::SyncSupernova, SecretFrom::Child)) {
            return;
        }
    }
    if (w.bTapStreak == 1U) {
        playPose(c, BuddyPose::CuriousTilt, 700);
        say(c, SoundEffect::PetCuriousTilt);
    } else {
        playPose(c, BuddyPose::HappyBounce, 750);
        say(c, SoundEffect::PetHappyCoo);
        c.out.sfxPitchMul = c.pitch * 1.12f;
    }
}

void hug(Ctx &c) {
    PetWorld &w = c.w;
    const bool wished = w.needCue == NeedCue::WantHug;
    w.warmAuraUntilMs = c.now + 2200U;
    hearts(c, 1600);
    c.save.happiness = clampAdd(c.save.happiness, 12);
    playPose(c, BuddyPose::WarmGlow, 1400);
    say(c, SoundEffect::PetWarmPurr);
    awardCareStars(c, wished ? 2 : 1);
    cuddled(c);
}

void inviteVisitor(Ctx &c) {
    PetWorld &w = c.w;
    w.soloVisitorActive = true;
    w.soloVisitorDna = generateBuddyDna(nextRand(w));
    if (w.soloVisitorDna.species == c.save.dna.species) {
        w.soloVisitorDna.species = static_cast<uint8_t>((c.save.dna.species + 1U) % BUDDY_SPECIES_COUNT);
    }
    w.soloVisitorStage = c.save.stage;
    w.peerPose = BuddyPose::WavingFriend;
    w.peerPoseUntilMs = c.now + 1400U;
    w.visitorReplyMs = 0;
    playPose(c, BuddyPose::WavingFriend, 1200);
    c.out.sfx = SoundEffect::PeerHelloHarmony;
}

void openDockItem(Ctx &c) {
    PetWorld &w = c.w;
    w.dockActivatedMs = stamp(c.now);
    switch (w.dockIdx) {
    case DOCK_FEED:
        enterFeed(c);
        say(c, SoundEffect::UiConfirm);
        break;
    case DOCK_MUSIC: {
        const bool invited = c.now < w.bandInviteUntilMs;
        // A song that was already under way last time makes room for the next one.
        const uint8_t song = invited              ? w.bandInviteSong
                             : (w.songStep >= 4U) ? static_cast<uint8_t>((w.songIdx + 1U) % SONG_COUNT)
                                                  : w.songIdx;
        enterMusic(c, song, dockIconX(DOCK_MUSIC));
        say(c, SoundEffect::UiConfirm);
        if (w.hasLiveBlePeer) {
            c.out.txPeerAction = PeerAction::DanceDuet;
            c.out.txPeerParam = w.songIdx;
            c.out.txPeerTargetId = 0;
        }
        break;
    }
    case DOCK_CARE:
        hug(c);
        break;
    case DOCK_SLEEP: {
        const bool wasSleepy = w.needCue == NeedCue::SleepyMoon;
        fallAsleep(c, true);
        if (wasSleepy) {
            awardCareStars(c, 2);
        }
        break;
    }
    default:
        if (!coPlayActive(w)) {
            inviteVisitor(c);
        } else if (!w.flyingGift.active) {
            // With several friends around everybody gets one; the berry flies to each in turn.
            const bool crowd = w.coPlayPeerCount >= 2U;
            const uint8_t slot =
                crowd ? static_cast<uint8_t>((w.giftRoundRobinIdx++) % w.coPlayPeerCount) : 0U;
            sendGift(c, slot, crowd);
        }
        break;
    }
}

void stepButtons(Ctx &c) {
    PetWorld &w = c.w;
    if (stepPartyCode(c) || detectButtonSecrets(c)) {
        return;
    }
    // While not joined, holding A for 5 s means "come back", so A only acts once it is let go.
    const bool aFired = !w.socialHoldLatched && (w.socialJoined ? c.btn.aPressed : c.tapA.tapped);
    if (c.btn.leftPressed) {
        moveDock(c, -1);
    } else if (c.btn.rightPressed) {
        moveDock(c, +1);
    } else if (c.btn.upPressed) {
        greet(c);
    } else if (c.btn.downPressed) {
        enterMe(c);
    } else if (c.tapB.tapped && !w.socialHoldLatched) {
        poke(c);
    } else if (aFired) {
        openDockItem(c);
    } else {
        stepStroking(c);
    }
}

// ---- What it does when nobody asks anything of it ----

BuddyPose nextAntic(Ctx &c) {
    const uint32_t r = nextRand(c.w);
    switch (static_cast<Temperament>(c.save.dna.temperament)) {
    case Temperament::Playful:
        return (r & 1U) ? BuddyPose::HappyBounce : BuddyPose::PeekabooJump;
    case Temperament::Musical:
        return (r & 1U) ? BuddyPose::DancingSway : BuddyPose::SingingNote;
    default:
        return (r & 1U) ? BuddyPose::CuriousTilt : BuddyPose::YawnStretch;
    }
}

void choosePose(Ctx &c) {
    PetWorld &w = c.w;
    if (c.now < w.poseUntilMs) {
        w.pose = w.timedPose;
        return;
    }
    w.pose = BuddyPose::IdleBreathe;
    if (!w.socialJoined && w.ambientBuzzLevel >= 2U) {
        // Alone, but the party next door is catching.
        w.pose = ((c.now / BREATH_MS) & 1U) ? BuddyPose::HappyBounce : BuddyPose::DancingSway;
    } else if (!w.socialJoined && w.ambientBuzzLevel == 1U) {
        w.pose = ((c.now / 1500U) & 1U) ? BuddyPose::IdleBreathe : BuddyPose::CuriousTilt;
    } else if (w.needCue == NeedCue::WantHug && c.now % 7200U < 1600U) {
        w.pose = isCold(c) ? BuddyPose::ChillyShiver : BuddyPose::CuriousTilt;
    } else if (w.needCue == NeedCue::SleepyMoon && c.now % 11000U < 1400U) {
        w.pose = BuddyPose::YawnStretch;
    } else if (w.needCue == NeedCue::None && c.now >= w.nextAnticMs) {
        w.nextAnticMs = c.now + 9000U + nextRand(w) % 7000U;
        playPose(c, nextAntic(c), 1300);
    }
}

} // namespace

void fallAsleep(Ctx &c, bool byChild) {
    PetWorld &w = c.w;
    w.sleeping = true;
    w.sleepByChild = byChild;
    w.sleepStartMs = stamp(c.now);
    w.dreamed = false;
    w.soloVisitorActive = false;
    w.hintSecret = SecretId::None;
    w.needCue = NeedCue::None;
    w.poseUntilMs = 0;
    w.pose = BuddyPose::SleepingZzz;
    say(c, SoundEffect::PetSleepYawn);
}

void stepHome(Ctx &c) {
    PetWorld &w = c.w;
    stepStagePosition(c);
    if (w.sleeping) {
        stepSleep(c);
        return;
    }
    const uint32_t napAfterMs = (c.sens.ambientLightPct < 15) ? 90000U : 180000U;
    if (c.now - w.lastActivityMs >= napAfterMs) { // nobody here and none of the friends does anything
        fallAsleep(c, false);
        return;
    }
    if (stepPeekaboo(c) || stepBodyTouches(c)) {
        return;
    }
    stepPourGesture(c);
    stepNeeds(c);
    stepButtons(c);
    if (w.mode != WorldMode::MainStage || w.sleeping) {
        return;
    }
    const bool greeting = w.hasLiveBlePeer && c.now < w.coPlayGreetingUntilMs;
    stepHints(c, w.needCue == NeedCue::None && !greeting && c.now >= w.poseUntilMs);
    choosePose(c);
}

} // namespace world
