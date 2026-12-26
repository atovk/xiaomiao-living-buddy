#include "world_internal.h"

#include <algorithm>
#include <iterator>
#include <cmath>

#include "ui_theme.h"

namespace world {

namespace {

int peerSlotOf(const PetWorld &w, uint32_t deviceId24) {
    for (uint8_t k = 0; k < w.coPlayPeerCount; ++k) {
        if (w.coPlayPeers[k].deviceId24 == deviceId24) {
            return k;
        }
    }
    return -1;
}

// True when this friend was here moments ago: a few lost beacons or a walk around the table are no reunion.
bool stillAround(PetWorld &w, const NearbyPeer &p, uint32_t now) {
    FriendSeen *seat = &w.recentlySeen[0];
    for (FriendSeen &s : w.recentlySeen) {
        if (s.deviceId24 == p.deviceId24) {
            const bool same = s.dnaPacked == p.dnaPacked && now - s.lastMs < 180000U;
            s = FriendSeen{p.deviceId24, p.dnaPacked, now};
            return same;
        }
        if (s.deviceId24 == 0 || (seat->deviceId24 != 0 && now - s.lastMs > now - seat->lastMs)) {
            seat = &s;
        }
    }
    *seat = FriendSeen{p.deviceId24, p.dnaPacked, now};
    return false;
}

void friendPose(Ctx &c, int slot, BuddyPose pose, uint32_t durationMs) {
    if (slot >= 0 && slot < static_cast<int>(MAX_NEARBY_PEERS)) {
        c.w.coPlayPoses[slot] = pose;
        c.w.coPlayPoseUntilMs[slot] = c.now + durationMs;
    }
}

float heatFor(PeerAction action) {
    switch (action) {
    case PeerAction::Wave:
        return 20.0f;
    case PeerAction::GiftBerry:
        return 24.0f;
    case PeerAction::SingNote:
        return 9.0f;
    case PeerAction::HeartReply:
        return 5.0f;
    case PeerAction::DanceDuet:
        return 18.0f;
    case PeerAction::SecretSpell:
        return 45.0f;
    default:
        return 0.0f;
    }
}

void rememberChord(PetWorld &w, uint32_t fromId, uint32_t now) {
    const int seat = (w.recentChordPeerIds[0] == fromId) ? 0 : (w.recentChordPeerIds[1] == fromId) ? 1 : -1;
    if (seat >= 0) {
        w.recentChordPeerMs[seat] = now;
        return;
    }
    w.recentChordPeerIds[1] = w.recentChordPeerIds[0];
    w.recentChordPeerMs[1] = w.recentChordPeerMs[0];
    w.recentChordPeerIds[0] = fromId;
    w.recentChordPeerMs[0] = now;
}

void hearNote(Ctx &c, const IncomingPeerEvent &ev, int slot) {
    PetWorld &w = c.w;
    // 0x40: low nibble is a scale degree (see songbook.h)
    const bool hasDegree = (ev.param & 0x40U) != 0U;
    const uint8_t degree = hasDegree ? std::clamp<uint8_t>(ev.param & 0x0FU, 1U, DEGREE_MAX) : padToDegree(ev.param & 3U);
    friendPose(c, slot, BuddyPose::SingingNote, 750);
    w.lastPeerRxPad = hasDegree ? degreeToPad(degree) : static_cast<uint8_t>(ev.param & 3U);
    w.lastPeerRxPadMs = stamp(c.now);
    rememberChord(w, ev.fromDeviceId24, c.now);
    if (w.sleeping) {
        return;
    }
    // In the friend's own instrument, softer, and an octave higher where that still sounds round. While a
    // band plays it falls in on the next eighth: beacons take their time.
    uint32_t at = c.now;
    Harmony h = harmonyFor(degree);
    if (w.mode == WorldMode::GameMusicEcho && w.bandPlaying) {
        const int32_t t = std::max<int32_t>(0, static_cast<int32_t>(c.now - w.songOriginMs));
        const uint8_t next = static_cast<uint8_t>(std::min<int32_t>(t / static_cast<int32_t>(EIGHTH_MS) + 1, SONG_MAX_EIGHTHS));
        at = songTimeOf(w, next);
        h = songHarmonyAt(w.songIdx, next);
    }
    playNote(c, PartNote{melodyVoicing(degree, h, true), 48, 850}, at, buddyChordTimbre(unpackBuddyDna(ev.fromDnaPacked)), false);
}

void joinBand(Ctx &c, const IncomingPeerEvent &ev, int slot) {
    PetWorld &w = c.w;
    const uint8_t song = static_cast<uint8_t>((ev.param & 7U) % SONG_COUNT);
    friendPose(c, slot, BuddyPose::DancingSway, 2400);
    if (w.mode == WorldMode::MainStage) {
        w.dockIdx = DOCK_MUSIC;
        enterMusic(c, song, dockIconX(DOCK_MUSIC));
        playPose(c, BuddyPose::DancingSway, 2200);
        c.out.sfx = SoundEffect::PeerHelloHarmony;
    } else if (w.mode != WorldMode::GameMusicEcho) {
        // Busy with something else: never snatch the screen away, light up the music icon instead.
        w.bandInviteUntilMs = c.now + 20000U;
        w.bandInviteSong = song;
        c.out.sfx = SoundEffect::PeerHelloHarmony;
    }
}

} // namespace

// Hold B for 5 s to leave the circle of friends nearby, hold A for 5 s to come back.
bool stepSocialHold(Ctx &c) {
    PetWorld &w = c.w;
    if (w.socialHoldLatched) {
        w.socialHoldPct = 0;
        if (!c.btn.a && !c.btn.b) {
            w.socialHoldLatched = false;
        }
        return false;
    }
    const bool leaving = w.socialJoined && c.btn.b && !c.btn.left && !c.btn.a;
    // On the music screen A held down is the music box.
    const bool joining = !w.socialJoined && c.btn.a && !c.btn.b && w.mode != WorldMode::GameMusicEcho;
    if (w.mode == WorldMode::ResetConfirm || (!leaving && !joining)) {
        w.socialHoldStartMs = 0;
        w.socialHoldPct = 0;
        return false;
    }
    if (w.socialHoldStartMs == 0 || w.socialHoldJoining != joining) {
        w.socialHoldStartMs = stamp(c.now);
        w.socialHoldJoining = joining;
    }
    const uint32_t held = c.now - w.socialHoldStartMs;
    w.socialHoldPct =
        (held < TAP_MAX_MS) ? 0U : static_cast<uint8_t>(std::min<uint32_t>(100U, (held - TAP_MAX_MS) * 100U / 4550U));
    if (held < 5000U) {
        return false;
    }

    w.socialHoldStartMs = 0;
    w.socialHoldPct = 0;
    w.socialHoldLatched = true;
    w.sleeping = false;
    releaseHolds(w);
    if (w.mode != WorldMode::MainStage) {
        goHome(c);
    }
    w.socialJoined = joining;
    if (joining) {
        hearts(c, 1600);
        playPose(c, BuddyPose::HappyBounce, 1200);
        c.out.sfx = SoundEffect::PeerHelloHarmony;
    } else {
        w.hasLiveBlePeer = false;
        w.coPlayPeerCount = 0;
        w.soloVisitorActive = false;
        w.flyingGift.active = false;
        std::fill(std::begin(w.recentlySeen), std::end(w.recentlySeen), FriendSeen{}); // coming back is worth a greeting
        w.bandInviteUntilMs = 0;
        playPose(c, BuddyPose::WavingFriend, 1200);
        say(c, SoundEffect::UiCancel);
    }
    return true;
}

void syncFriends(Ctx &c) {
    PetWorld &w = c.w;
    w.ambientBuzzLevel = w.socialJoined ? 0U : c.commotion.level;
    w.ambientBuzzKind = w.socialJoined ? AmbientBuzzKind::None : c.commotion.kind;

    const uint8_t oldCount = w.coPlayPeerCount;
    NearbyPeer oldPeers[MAX_NEARBY_PEERS]{};
    BuddyPose oldPoses[MAX_NEARBY_PEERS]{};
    uint32_t oldPoseUntil[MAX_NEARBY_PEERS]{};
    std::copy(std::begin(w.coPlayPeers), std::end(w.coPlayPeers), oldPeers);
    std::copy(std::begin(w.coPlayPoses), std::end(w.coPlayPoses), oldPoses);
    std::copy(std::begin(w.coPlayPoseUntilMs), std::end(w.coPlayPoseUntilMs), oldPoseUntil);

    const size_t count =
        (w.socialJoined && c.peers != nullptr) ? std::min<size_t>(c.peerCount, MAX_NEARBY_PEERS) : 0U;
    w.coPlayPeerCount = static_cast<uint8_t>(count);
    w.hasLiveBlePeer = count > 0;
    if (count == 0) {
        w.coPlayGreetingUntilMs = 0;
        return;
    }
    w.soloVisitorActive = false; // real friends take the stage

    bool arrived = false;
    bool newFriend = false;
    if (w.mode != WorldMode::GameMusicEcho) { // music next to us: the notes in the dock beckon
        for (size_t i = 0; i < count; ++i) {
            if (c.peers[i].band.inMusic && w.bandInviteUntilMs < c.now + 800U) {
                w.bandInviteUntilMs = c.now + 800U;
                w.bandInviteSong = static_cast<uint8_t>(c.peers[i].band.song % SONG_COUNT);
            }
        }
    }
    for (size_t i = 0; i < count; ++i) {
        const NearbyPeer &peer = c.peers[i];
        w.coPlayPeers[i] = peer;
        const bool back = stillAround(w, peer, c.now);
        int before = -1;
        for (uint8_t j = 0; j < oldCount && before < 0; ++j) {
            if (oldPeers[j].deviceId24 == peer.deviceId24) {
                before = j;
            }
        }
        if (before >= 0) {
            w.coPlayPoses[i] = oldPoses[before];
            w.coPlayPoseUntilMs[i] = oldPoseUntil[before];
            if (oldPeers[before].dnaPacked == peer.dnaPacked && oldPeers[before].stage == peer.stage) {
                continue;
            }
        } else {
            w.coPlayPoses[i] = BuddyPose::WavingFriend;
            w.coPlayPoseUntilMs[i] = c.now + 1500U;
            if (back) {
                continue;
            }
            arrived = true;
        }
        newFriend |= upsertFriendRecord(c.save, peer.deviceId24, peer.dnaPacked, peer.stage);
        c.out.saveDirty = true;
    }
    if (!arrived && !newFriend) {
        return;
    }
    w.sleeping = false;
    w.lastActivityMs = c.now;
    w.coPlayGreetingUntilMs = c.now + SYNC_SUPER_PERIOD_MS; // LEDs flash in step on all consoles
    hearts(c, 1800);
    playPose(c, BuddyPose::WavingFriend, 1400);
    c.out.sfx = SoundEffect::PeerHelloHarmony;
    c.out.sfxPitchMul = 1.0f;
    if (newFriend) {
        awardStars(c, 2);
        c.out.saveImmediate = true;
    }
}

void handleFriendActions(Ctx &c) {
    PetWorld &w = c.w;
    if (!w.socialJoined) {
        return;
    }
    for (size_t i = 0; i < c.eventCount; ++i) {
        const IncomingPeerEvent &ev = c.events[i];
        if (!ev.valid) {
            continue;
        }
        const int slot = peerSlotOf(w, ev.fromDeviceId24);
        if (slot >= 0) {
            w.lastActorSlot = static_cast<uint8_t>(slot);
            w.lastActorMs = stamp(c.now);
        }
        w.lastActivityMs = c.now;
        const bool quiet = ev.action == PeerAction::HeartReply || ev.action == PeerAction::SingNote ||
                           (ev.action == PeerAction::SecretSpell &&
                            ev.param == static_cast<uint8_t>(SecretId::DreamWhale));
        if (!quiet) {
            w.sleeping = false;
        }
        switch (ev.action) {
        case PeerAction::Wave:
            friendPose(c, slot, BuddyPose::WavingFriend, 1300);
            if (w.lastWaveSentMs != 0 && c.now - w.lastWaveSentMs <= 900U) {
                w.lastWaveSentMs = 0;
                startSecret(c, SecretId::SyncSupernova, SecretFrom::Child); // we waved at the same moment
                break;
            }
            playPose(c, BuddyPose::HappyBounce, 1100);
            hearts(c, 1500);
            say(c, SoundEffect::PetHappyCoo);
            c.out.txPeerAction = PeerAction::HeartReply;
            c.out.txPeerTargetId = ev.fromDeviceId24;
            break;
        case PeerAction::GiftBerry:
            friendPose(c, slot, BuddyPose::WavingFriend, 1000);
            w.flyingGift.active = true;
            w.flyingGift.incoming = true;
            w.flyingGift.colorIdx = static_cast<uint8_t>(ev.param % 3U);
            w.flyingGift.peerSlot = static_cast<uint8_t>(slot >= 0 ? slot : 0);
            w.flyingGift.progress = 0.0f;
            c.out.sfx = SoundEffect::PeerGiftRoll;
            c.out.sfxPitchMul = 1.0f;
            c.out.txPeerAction = PeerAction::HeartReply;
            c.out.txPeerTargetId = ev.fromDeviceId24;
            break;
        case PeerAction::SingNote:
            hearNote(c, ev, slot);
            break;
        case PeerAction::HeartReply:
            hearts(c, 1500);
            friendPose(c, slot, BuddyPose::HappyBounce, 1100);
            break;
        case PeerAction::DanceDuet:
            joinBand(c, ev, slot);
            break;
        case PeerAction::SecretSpell:
            friendPose(c, slot, BuddyPose::HappyBounce, 1600);
            if (secretValid(ev.param)) {
                startSecret(c, static_cast<SecretId>(ev.param), SecretFrom::Friend);
            }
            break;
        default:
            break;
        }
    }
}

// ---- Gifts ----

void sendGift(Ctx &c, uint8_t slot, bool toEveryone) {
    PetWorld &w = c.w;
    w.lastPourGiftMs = stamp(c.now);
    w.flyingGift.active = true;
    w.flyingGift.incoming = false;
    w.flyingGift.colorIdx = static_cast<uint8_t>(nextRand(w) % 3U);
    w.flyingGift.peerSlot = slot;
    w.flyingGift.progress = 0.0f;
    playPose(c, BuddyPose::WavingFriend, 1000);
    c.out.sfx = SoundEffect::PeerGiftRoll;
    c.out.sfxPitchMul = 1.0f;
    if (w.hasLiveBlePeer && slot < w.coPlayPeerCount) {
        c.out.txPeerAction = PeerAction::GiftBerry;
        c.out.txPeerParam = w.flyingGift.colorIdx;
        c.out.txPeerTargetId = toEveryone ? 0U : w.coPlayPeers[slot].deviceId24;
    } else {
        c.heat += heatFor(PeerAction::GiftBerry);
    }
}

void stepGift(Ctx &c) {
    PetWorld &w = c.w;
    if (!w.flyingGift.active) {
        return;
    }
    w.flyingGift.progress += 0.055f * c.dt;
    if (w.flyingGift.progress < 1.0f) {
        return;
    }
    w.flyingGift.active = false;
    hearts(c, 1400);
    if (w.flyingGift.incoming) {
        c.save.fullness = clampAdd(c.save.fullness, 15);
        c.save.happiness = clampAdd(c.save.happiness, 12);
        playPose(c, BuddyPose::ChewingPuff, 900);
        say(c, SoundEffect::PetMunchStep3);
        awardCareStars(c, 2);
        return;
    }
    if (w.soloVisitorActive) {
        w.peerPose = BuddyPose::ChewingPuff;
        w.peerPoseUntilMs = c.now + 1000U;
        w.visitorReplyMs = c.now + 1100U;
        say(c, SoundEffect::PetHappyCoo);
    } else {
        friendPose(c, w.flyingGift.peerSlot, BuddyPose::ChewingPuff, 1000);
    }
    awardCareStars(c, 1);
}

// Tilt the console like a bowl and a berry rolls over to the friend on that side.
// One pour per tilt: level it out (or tilt the other way) to pour again.
void stepPourGesture(Ctx &c) {
    PetWorld &w = c.w;
    const bool left = w.coPlayPeerCount >= 2U && c.sens.pourLeft;
    const bool right = coPlayActive(w) && c.sens.pourRight;
    if (!left && !right) {
        if (std::fabs(c.sens.rollDeg) < 15.0f) {
            w.pourDoneDir = 0;
        }
        return;
    }
    const int8_t dir = left ? -1 : 1;
    if (dir == w.pourDoneDir || w.flyingGift.active ||
        (w.lastPourGiftMs != 0 && c.now - w.lastPourGiftMs <= 2400U)) {
        return;
    }
    w.pourDoneDir = dir;
    // With two or more friends: slot 0 stands on the left, slot 1 on the right.
    sendGift(c, (w.coPlayPeerCount >= 2U && !left) ? 1U : 0U, false);
}

// ---- The others on stage ----

void stepFriendPoses(Ctx &c) {
    PetWorld &w = c.w;
    for (uint8_t k = 0; k < w.coPlayPeerCount; ++k) {
        if (c.now < w.coPlayPoseUntilMs[k]) {
            continue;
        }
        const NearbyPeer &p = w.coPlayPeers[k];
        const uint8_t mood = p.mood;
        const bool known = mood >= static_cast<uint8_t>(BuddyPose::IdleBreathe) &&
                           mood <= static_cast<uint8_t>(BuddyPose::EvolvingHalo);
        w.coPlayPoses[k] = p.sleeping ? BuddyPose::SleepingZzz
                           : known    ? static_cast<BuddyPose>(mood)
                                      : BuddyPose::IdleBreathe;
    }
}

// The forest visitor waves back, says thank you, and does something of its own now and then.
void stepVisitor(Ctx &c) {
    PetWorld &w = c.w;
    if (!w.soloVisitorActive) {
        return;
    }
    if (w.visitorReplyMs != 0 && c.now >= w.visitorReplyMs) {
        w.visitorReplyMs = 0;
        w.peerPose = BuddyPose::WavingFriend;
        w.peerPoseUntilMs = c.now + 1200U;
        hearts(c, 1200);
        c.out.friendSfx = SoundEffect::PetHappyCoo;
        c.out.friendPitchMul = voicePitchMultiplier(w.soloVisitorDna, static_cast<GrowthStage>(w.soloVisitorStage));
        c.out.friendTimbre = buddyChordTimbre(w.soloVisitorDna);
        c.heat += heatFor(PeerAction::Wave);
        return;
    }
    if (c.now < w.peerPoseUntilMs) {
        return;
    }
    const uint32_t beat = c.now % 9600U;
    w.peerPose = (beat < 1200U)                      ? BuddyPose::DancingSway
                 : (beat >= 4800U && beat < 5800U)   ? BuddyPose::HappyBounce
                                                     : BuddyPose::IdleBreathe;
}

// ---- Light ----

LedMode ambientLed(const Ctx &c) {
    const PetWorld &w = c.w;
    if (w.sleeping) {
        return LedMode::Off;
    }
    if (w.activeSecret != SecretId::None && c.now < w.secretUntilMs) {
        return LedMode::Celebrate;
    }
    if (w.hasLiveBlePeer && c.now < w.coPlayGreetingUntilMs) {
        return LedMode::PeerNewlyJoined; // bright and fast, in step
    }
    if (c.now < w.heartBurstUntilMs) {
        return LedMode::Celebrate;
    }
    if (w.hasLiveBlePeer) {
        return LedMode::FireflyPeer; // slow dim breath, in step
    }
    return (w.socialJoined && c.radarNearby) ? LedMode::RadarSearching : LedMode::Off;
}

// ---- Liveliness ----
// Every console nearby sees the same actions, so the strings of lights fill up together. When the
// last bulb lights there are fireworks on all of them, and the string starts over from the middle.
void stepHeat(Ctx &c) {
    PetWorld &w = c.w;
    if (w.lastHeatMs != 0 && c.now > w.lastHeatMs) {
        w.interactionHeat = std::max(0.0f, w.interactionHeat - static_cast<float>(c.now - w.lastHeatMs) * 0.012f);
    }
    w.lastHeatMs = stamp(c.now);
    if (!coPlayActive(w)) {
        w.interactionHeat = 0.0f;
        w.heatLevel = 0;
        return;
    }
    const float before = w.interactionHeat;
    w.interactionHeat += c.heat;
    if (w.hasLiveBlePeer) {
        w.interactionHeat += heatFor(c.out.txPeerAction);
        for (size_t i = 0; i < c.eventCount; ++i) {
            if (c.events[i].valid) {
                w.interactionHeat += heatFor(c.events[i].action);
            }
        }
    }
    w.interactionHeat = std::min(w.interactionHeat, 100.0f);

    const bool rested = w.lastFireworksMs == 0 || c.now - w.lastFireworksMs > 30000U;
    // A band has its fireworks at the end of the song, all together (world_band.cpp).
    if (w.interactionHeat >= 96.0f && w.interactionHeat > before && rested && !w.sleeping && !w.bandPlaying &&
        (w.activeSecret == SecretId::None || c.now - w.secretStartMs > 2500U)) {
        startSecret(c, SecretId::FriendFireworks, SecretFrom::Child);
        w.interactionHeat = 70.0f;
    }

    // Hysteresis so the party does not flicker on and off.
    switch (w.heatLevel) {
    case 0:
        w.heatLevel = (w.interactionHeat >= 60.0f) ? 2 : (w.interactionHeat >= 25.0f) ? 1 : 0;
        break;
    case 1:
        w.heatLevel = (w.interactionHeat >= 60.0f) ? 2 : (w.interactionHeat < 15.0f) ? 0 : 1;
        break;
    default:
        w.heatLevel = (w.interactionHeat < 45.0f) ? 1 : 2;
        break;
    }
    if (w.heatLevel >= 2 && !w.sleeping) {
        if (w.mode == WorldMode::MainStage && c.now >= w.poseUntilMs) {
            w.pose = BuddyPose::DancingSway; // the renderer dances on the clock all consoles share
        }
        if (c.out.ledMode == LedMode::FireflyPeer || c.out.ledMode == LedMode::MusicBeat) {
            c.out.ledMode = LedMode::Celebrate;
        }
    }
}

} // namespace world
