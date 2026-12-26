#include "ble_proximity.h"

#include <cstdio>
#include <cstring>

#ifdef ARDUINO
#include <Arduino.h>
#include <esp32-hal-bt.h>
#include <esp_bt.h>
#include <esp_bt_main.h>
#include <esp_gap_ble_api.h>
#endif

namespace {

constexpr int8_t RSSI_ENTER_COPLAY_DBM = -72;
// A Buddy that already has company is let in from further away. The two ends of a link differ by several dB,
// so with one threshold a child could see a friend on the screen who does not see them back.
constexpr int8_t RSSI_ENTER_GROUP_DBM = -82;
constexpr int8_t RSSI_EXIT_COPLAY_DBM = -88;
constexpr int8_t RSSI_RADAR_NEAR_DBM = -84;
constexpr uint32_t PEER_EXPIRE_MS = 5000;
constexpr uint32_t TX_ACTION_HOLD_MS = 1650;
// A beacon holds one action, and a listener catches roughly one advertisement in four. An action is
// therefore left on the air at least this long before a less important one may take its place.
constexpr uint32_t TX_GUARD_MS = 700;
constexpr uint32_t TX_PENDING_MAX_MS = 1500;
// A clock stamp is taken off the air before the advertisement would be repeated (every 100 ms or more), so
// every stamp that is heard is fresh. Its age when the listener's next frame looks at it was measured on three
// consoles: with 20 ms here the followers were 25 ms behind the one that keeps the time.
constexpr uint32_t STAMP_ON_AIR_MS = 80;
constexpr uint32_t STAMP_AGE_MS = 44;

} // namespace

uint8_t computePacketCrc8(const uint8_t *data, size_t len) {
    uint8_t crc = 0x5AU;
    for (size_t i = 0; i < len; ++i) {
        crc ^= data[i];
        for (int b = 0; b < 8; ++b) {
            if (crc & 0x80U) {
                crc = static_cast<uint8_t>((crc << 1) ^ 0x07U);
            } else {
                crc = static_cast<uint8_t>(crc << 1);
            }
        }
    }
    return crc;
}

// Total BLE Legacy Adv PDU = 27 bytes (strictly <= 31-byte BLE 4.2 limit):
//   [0..2]  Flags AD (len=2, type=0x01, flags=0x06)
//   [3]     Mfg AD len = 23 (1 type + 2 company + 20 payload)
//   [4]     Mfg AD type = 0xFF
//   [5..6]  Company ID 0x584D little-endian (0x4D, 0x58)
//   [7]     protoVer (0x01)
//   [8..10] deviceId24 (24-bit LE)
//   [11..14]dnaPacked (32-bit LE)
//   [15]    flags: [0..1]=stage, [2]=sleeping, [3]=inCoPlay, [4..7]=mood
//   [16]    stars (clamped 0..255)
//   [17]    actSeq
//   [18]    actType
//   [19]    actParam
//   [20..22]targetId24 (24-bit LE)
//   [23]    friendsMet
//   [24]    band: [0..2]=song, [3]=playing, [4..7]=block
//   [25]    band: [0..3]=offset, [4]=keen, [5]=inMusic; [6..7]=fine bits of a clock stamp
//   [26]    crc8 over bytes [5..25]
// Older firmware sends the same without the two band bytes.
size_t encodeBleAdvPayload(const ProximityPacket &pkt, uint8_t outAdv[31]) {
    std::memset(outAdv, 0, 31);
    outAdv[0] = 0x02;
    outAdv[1] = 0x01;
    outAdv[2] = 0x06;

    outAdv[3] = 23;
    outAdv[4] = 0xFF;
    outAdv[5] = static_cast<uint8_t>(BLE_BUDDY_COMPANY_ID & 0xFFU);
    outAdv[6] = static_cast<uint8_t>((BLE_BUDDY_COMPANY_ID >> 8) & 0xFFU);

    outAdv[7] = pkt.protoVer;
    outAdv[8] = static_cast<uint8_t>(pkt.deviceId24 & 0xFFU);
    outAdv[9] = static_cast<uint8_t>((pkt.deviceId24 >> 8) & 0xFFU);
    outAdv[10] = static_cast<uint8_t>((pkt.deviceId24 >> 16) & 0xFFU);

    outAdv[11] = static_cast<uint8_t>(pkt.dnaPacked & 0xFFU);
    outAdv[12] = static_cast<uint8_t>((pkt.dnaPacked >> 8) & 0xFFU);
    outAdv[13] = static_cast<uint8_t>((pkt.dnaPacked >> 16) & 0xFFU);
    outAdv[14] = static_cast<uint8_t>((pkt.dnaPacked >> 24) & 0xFFU);

    uint8_t flags = static_cast<uint8_t>(pkt.stage & 0x03U);
    if (pkt.sleeping) flags |= 0x04U;
    if (pkt.inCoPlay) flags |= 0x08U;
    // Clamp 5-bit poses (16=WavingFriend -> 2=HappyBounce, 17=EvolvingHalo -> 13=DancingSway)
    // so they never wrap modulo-16 into 0=EggRock or 1=IdleBreathe!
    uint8_t wireMood = pkt.mood;
    if (wireMood == 16U) {
        wireMood = 2U;
    } else if (wireMood >= 17U) {
        wireMood = 13U;
    }
    flags |= static_cast<uint8_t>((wireMood & 0x0FU) << 4);
    outAdv[15] = flags;

    outAdv[16] = pkt.stars;
    outAdv[17] = pkt.actSeq;
    outAdv[18] = static_cast<uint8_t>(pkt.actType);
    outAdv[19] = pkt.actParam;

    outAdv[20] = static_cast<uint8_t>(pkt.targetId24 & 0xFFU);
    outAdv[21] = static_cast<uint8_t>((pkt.targetId24 >> 8) & 0xFFU);
    outAdv[22] = static_cast<uint8_t>((pkt.targetId24 >> 16) & 0xFFU);
    outAdv[23] = static_cast<uint8_t>((pkt.friendsMet & 0x3FU) | (pkt.socialOptOut ? 0x80U : 0x00U));
    outAdv[24] = static_cast<uint8_t>((pkt.band.song & 0x07U) | (pkt.band.playing ? 0x08U : 0U) | (pkt.band.block << 4));
    outAdv[25] = static_cast<uint8_t>((pkt.band.offset & 0x0FU) | (pkt.band.keen ? 0x10U : 0U) | (pkt.band.inMusic ? 0x20U : 0U) |
                                      (pkt.phaseFine << 6));
    outAdv[26] = computePacketCrc8(&outAdv[5], 21);
    return 27;
}

bool decodeBleAdvPayload(const uint8_t *adv, size_t len, ProximityPacket &outPkt) {
    if (adv == nullptr || len < 22) {
        return false;
    }

    size_t idx = 0;
    while (idx + 1 < len) {
        const uint8_t adLen = adv[idx];
        if (adLen == 0 || idx + 1 + adLen > len) {
            break;
        }
        const uint8_t adType = adv[idx + 1];
        if (adType == 0xFF && (adLen == 21 || adLen == 23)) {
            const uint8_t *mfg = &adv[idx + 2]; // [0..1]=company, [2..18]=payload, [19..20]=band, last=crc8
            const size_t crcAt = adLen - 2U;
            const uint16_t company =
                static_cast<uint16_t>(mfg[0]) | (static_cast<uint16_t>(mfg[1]) << 8);
            if (company != BLE_BUDDY_COMPANY_ID) {
                idx += 1 + adLen;
                continue;
            }
            const uint8_t expectedCrc = computePacketCrc8(mfg, crcAt);
            if (mfg[crcAt] != expectedCrc || mfg[2] != BLE_BUDDY_PROTO_VER) {
                return false;
            }

            outPkt = ProximityPacket{};
            outPkt.protoVer = mfg[2];
            outPkt.deviceId24 = static_cast<uint32_t>(mfg[3]) |
                                (static_cast<uint32_t>(mfg[4]) << 8) |
                                (static_cast<uint32_t>(mfg[5]) << 16);
            outPkt.dnaPacked = static_cast<uint32_t>(mfg[6]) |
                               (static_cast<uint32_t>(mfg[7]) << 8) |
                               (static_cast<uint32_t>(mfg[8]) << 16) |
                               (static_cast<uint32_t>(mfg[9]) << 24);
            const uint8_t flags = mfg[10];
            outPkt.stage = flags & 0x03U;
            outPkt.sleeping = (flags & 0x04U) != 0;
            outPkt.inCoPlay = (flags & 0x08U) != 0;
            outPkt.mood = (flags >> 4) & 0x0FU;
            outPkt.stars = mfg[11];
            outPkt.actSeq = mfg[12];
            outPkt.actType = (mfg[13] <= static_cast<uint8_t>(PeerAction::SecretSpell))
                                 ? static_cast<PeerAction>(mfg[13])
                                 : PeerAction::None;
            outPkt.actParam = mfg[14];
            outPkt.targetId24 = static_cast<uint32_t>(mfg[15]) |
                                (static_cast<uint32_t>(mfg[16]) << 8) |
                                (static_cast<uint32_t>(mfg[17]) << 16);
            outPkt.friendsMet = mfg[18] & 0x3FU;
            outPkt.socialOptOut = (mfg[18] & 0x80U) != 0U;
            if (adLen == 23) {
                outPkt.band.song = mfg[19] & 0x07U;
                outPkt.band.playing = (mfg[19] & 0x08U) != 0U;
                outPkt.band.block = mfg[19] >> 4;
                outPkt.band.offset = mfg[20] & 0x0FU;
                outPkt.band.keen = (mfg[20] & 0x10U) != 0U;
                outPkt.band.inMusic = (mfg[20] & 0x20U) != 0U;
                outPkt.phaseFine = mfg[20] >> 6;
            }
            return outPkt.deviceId24 != 0;
        }
        idx += 1 + adLen;
    }
    return false;
}

void peerTrackerInit(PeerTracker &tracker, uint32_t localDeviceId24) {
    tracker = PeerTracker{};
    tracker.localId24 = localDeviceId24;
}

uint32_t peerTrackerSyncedClockMs(const PeerTracker &tracker, uint32_t nowMs) {
    const int64_t shifted = static_cast<int64_t>(nowMs) + static_cast<int64_t>(tracker.clockOffsetMs);
    if (shifted < 0) {
        const int64_t mod = shifted % static_cast<int64_t>(SYNC_SUPER_PERIOD_MS);
        return static_cast<uint32_t>(mod < 0 ? mod + static_cast<int64_t>(SYNC_SUPER_PERIOD_MS) : mod);
    }
    return static_cast<uint32_t>(shifted);
}

IncomingPeerEvent peerTrackerIngest(
    PeerTracker &tracker,
    const ProximityPacket &rx,
    int8_t rssi,
    uint32_t nowMs) {
    IncomingPeerEvent ev{};
    if (rx.deviceId24 == 0 || rx.deviceId24 == tracker.localId24) {
        return ev;
    }

    int slot = -1;
    for (size_t i = 0; i < MAX_NEARBY_PEERS; ++i) {
        if (tracker.peers[i].active && tracker.peers[i].deviceId24 == rx.deviceId24) {
            slot = static_cast<int>(i);
            break;
        }
    }
    if (slot < 0) {
        for (size_t i = 0; i < MAX_NEARBY_PEERS; ++i) {
            if (!tracker.peers[i].active) {
                slot = static_cast<int>(i);
                break;
            }
        }
    }
    if (slot < 0) {
        // Replace weakest distant peer
        int weakest = 0;
        for (size_t i = 1; i < MAX_NEARBY_PEERS; ++i) {
            if (tracker.peers[i].rssiSmooth < tracker.peers[weakest].rssiSmooth) {
                weakest = static_cast<int>(i);
            }
        }
        if (rssi < tracker.peers[weakest].rssiSmooth) {
            return ev;
        }
        slot = weakest;
        tracker.peers[slot] = NearbyPeer{};
    }

    NearbyPeer &peer = tracker.peers[slot];
    const bool wasActive = peer.active;
    const bool wasCoPlay = peer.closeCoPlay;

    peer.active = true;
    peer.socialOptOut = rx.socialOptOut;
    peer.remoteInCoPlay = rx.inCoPlay && !rx.socialOptOut;
    peer.deviceId24 = rx.deviceId24;
    peer.dnaPacked = rx.dnaPacked;
    peer.dna = unpackBuddyDna(rx.dnaPacked);
    peer.stage = rx.stage == 0 ? 1 : rx.stage;
    peer.mood = rx.mood;
    peer.sleeping = rx.sleeping;
    peer.band = rx.band;
    peer.lastSeenMs = nowMs;
    if (peer.seenPackets < 250) {
        peer.seenPackets++;
    }

    if (!wasActive) {
        peer.rssiSmooth = rssi;
        peer.lastHandledActSeq = rx.actSeq;
        peer.lastObservedActSeq = rx.actSeq;
        peer.lastObservedMood = rx.mood;
        peer.lastMoodBuzzMs = nowMs;
        if (!rx.socialOptOut) {
            tracker.fastSyncPulses = 5; // Trigger rapid Kuramoto phase-lock handshake when peer appears!
        }
    } else {
        const int blended = (static_cast<int>(peer.rssiSmooth) * 3 + static_cast<int>(rssi) * 2) / 5;
        peer.rssiSmooth = static_cast<int8_t>(blended);
    }

    // Decay ambient commotion energy smoothly up to nowMs (~10 pts/sec) before scoring new activity
    if (tracker.lastBuzzDecayMs == 0) {
        tracker.lastBuzzDecayMs = nowMs;
    } else if (nowMs > tracker.lastBuzzDecayMs) {
        const uint32_t dtMs = nowMs - tracker.lastBuzzDecayMs;
        tracker.lastBuzzDecayMs = nowMs;
        const float drop = static_cast<float>(dtMs) * 0.0105f;
        tracker.buzzEnergy = (tracker.buzzEnergy > drop) ? (tracker.buzzEnergy - drop) : 0.0f;
        if (tracker.buzzEnergy < 12.0f) {
            tracker.buzzKind = AmbientBuzzKind::None;
        }
    }

    // Passive Ambient Commotion Sensing (works even when local console exited social mode!):
    // Detects nearby group interaction ("结伴互动很多") AND solo wild excitement ("单 buddy 自嗨得很厉害")!
    if (peer.rssiSmooth >= RSSI_EXIT_COPLAY_DBM && rx.stage > 0 && !rx.sleeping) {
        uint8_t pairedNearby = 0;
        for (size_t i = 0; i < MAX_NEARBY_PEERS; ++i) {
            if (tracker.peers[i].active &&
                tracker.peers[i].rssiSmooth >= RSSI_EXIT_COPLAY_DBM &&
                tracker.peers[i].remoteInCoPlay) {
                pairedNearby++;
            }
        }
        const bool isGroupActivity = (pairedNearby >= 2U) || rx.inCoPlay;
        const float groupMul = isGroupActivity ? 1.35f : 1.0f;

        if (rx.actType != PeerAction::None && rx.actSeq != 0 &&
            rx.actSeq != peer.lastObservedActSeq) {
            peer.lastObservedActSeq = rx.actSeq;
            float add = 20.0f;
            if (rx.actType == PeerAction::SecretSpell) {
                add = 64.0f;
            } else if (rx.actType == PeerAction::SingNote || rx.actType == PeerAction::DanceDuet) {
                add = 24.0f;
            } else if (rx.actType == PeerAction::GiftBerry || rx.actType == PeerAction::Wave) {
                add = 23.0f;
            }
            tracker.buzzEnergy += add * groupMul;
            if (tracker.buzzEnergy > 100.0f) tracker.buzzEnergy = 100.0f;

            if (isGroupActivity && rx.actType != PeerAction::SingNote) {
                tracker.buzzKind = AmbientBuzzKind::GroupParty;
            } else if (rx.actType == PeerAction::SingNote || rx.actType == PeerAction::DanceDuet) {
                tracker.buzzKind = isGroupActivity ? AmbientBuzzKind::GroupParty : AmbientBuzzKind::MusicJam;
            } else {
                tracker.buzzKind = isGroupActivity ? AmbientBuzzKind::GroupParty : AmbientBuzzKind::SoloWild;
            }
        }

        // Note: rx.mood is encoded in 4 bits (0..15):
        //   2=HappyBounce, 5=ChewingPuff, 6=BellyPat, 8=PeekabooJump, 9=DizzyStars, 12=SingingNote, 13=DancingSway
        const bool excitedMood =
            (rx.mood == 2U || rx.mood == 5U || rx.mood == 6U || rx.mood == 8U ||
             rx.mood == 9U || rx.mood == 12U || rx.mood == 13U);
        if (excitedMood) {
            if (rx.mood != peer.lastObservedMood) {
                tracker.buzzEnergy += 20.0f * groupMul;
                peer.lastMoodBuzzMs = nowMs;
            } else if (nowMs - peer.lastMoodBuzzMs >= 320U) {
                tracker.buzzEnergy += 17.0f * groupMul;
                peer.lastMoodBuzzMs = nowMs;
            }
            if (tracker.buzzEnergy > 100.0f) tracker.buzzEnergy = 100.0f;
            if (tracker.buzzKind == AmbientBuzzKind::None && tracker.buzzEnergy >= 35.0f) {
                tracker.buzzKind = isGroupActivity
                                       ? AmbientBuzzKind::GroupParty
                                       : ((rx.mood == 12U || rx.mood == 13U)
                                              ? AmbientBuzzKind::MusicJam
                                              : AmbientBuzzKind::SoloWild);
            }
        }
        peer.lastObservedMood = rx.mood;
    }

    // Firefly phase synchronization: every console follows the clock of the lowest id it can hear.
    // Opted-out solo consoles neither pull nor act as Grandmaster for the joined social circle.
    if (!rx.socialOptOut && rx.actType == PeerAction::None && (rx.actParam & 0x80U) != 0U) {
        uint32_t clusterMinId = tracker.localId24;
        for (size_t i = 0; i < MAX_NEARBY_PEERS; ++i) {
            if (tracker.peers[i].active && !tracker.peers[i].socialOptOut &&
                tracker.peers[i].deviceId24 != 0 &&
                tracker.peers[i].deviceId24 < clusterMinId) {
                clusterMinId = tracker.peers[i].deviceId24;
            }
        }

        if (clusterMinId != tracker.localId24) {
            const uint32_t rxSlot = (static_cast<uint32_t>(rx.actParam & 0x7FU) << 2) | rx.phaseFine; // of 512
            const uint32_t peerPhase = ((rxSlot * SYNC_SUPER_PERIOD_MS) / 512U + STAMP_AGE_MS) % SYNC_SUPER_PERIOD_MS;
            const uint32_t localPhase = peerTrackerSyncedClockMs(tracker, nowMs) % SYNC_SUPER_PERIOD_MS;

            int32_t err = static_cast<int32_t>(peerPhase) - static_cast<int32_t>(localPhase);
            const int32_t half = static_cast<int32_t>(SYNC_SUPER_PERIOD_MS / 2U);
            if (err > half) {
                err -= static_cast<int32_t>(SYNC_SUPER_PERIOD_MS);
            } else if (err < -half) {
                err += static_cast<int32_t>(SYNC_SUPER_PERIOD_MS);
            }

            // Straight to the time of the cluster Grandmaster; a 15% pull to any lower-ID relay. Once in step
            // only a gentle 25%: a stamp is good to about 15 ms, and a band hears it when the clock jitters.
            const bool inStep = err > -80 && err < 80;
            const int32_t num = (rx.deviceId24 == clusterMinId)
                                    ? (inStep ? 5 : 20)
                                    : ((rx.deviceId24 < tracker.localId24) ? (inStep ? 1 : 3) : 0);
            tracker.clockOffsetMs += (err * num) / 20;
        }
    }

    // Hysteresis gate for co-play screen join/leave (opted-out or unhatched peers never enter co-play!)
    if (rx.stage == 0 || rx.socialOptOut) {
        peer.closeCoPlay = false;
    } else if (!peer.closeCoPlay) {
        const int8_t enterDbm = rx.inCoPlay ? RSSI_ENTER_GROUP_DBM : RSSI_ENTER_COPLAY_DBM;
        if (peer.rssiSmooth >= enterDbm && peer.seenPackets >= 2) {
            peer.closeCoPlay = true;
        }
    } else if (peer.rssiSmooth < RSSI_EXIT_COPLAY_DBM) {
        peer.closeCoPlay = false;
    }

    if (peer.closeCoPlay && !wasCoPlay) {
        ev.newlyJoinedCoPlay = true;
    }

    // Check new interactive action targeted at us or broadcast
    if (peer.closeCoPlay && rx.actType != PeerAction::None && rx.actSeq != 0 &&
        rx.actSeq != peer.lastHandledActSeq) {
        peer.lastHandledActSeq = rx.actSeq;
        if (rx.targetId24 == 0 || rx.targetId24 == tracker.localId24) {
            ev.valid = true;
            ev.fromDeviceId24 = rx.deviceId24;
            ev.fromDnaPacked = rx.dnaPacked;
            ev.fromStage = peer.stage;
            ev.action = rx.actType;
            ev.param = rx.actParam;
        }
    } else if (ev.newlyJoinedCoPlay) {
        ev.fromDeviceId24 = rx.deviceId24;
        ev.fromDnaPacked = rx.dnaPacked;
        ev.fromStage = peer.stage;
    }
    return ev;
}

namespace {

uint8_t actionRank(PeerAction action) {
    switch (action) {
    case PeerAction::SecretSpell:
        return 3;
    case PeerAction::Wave:
    case PeerAction::GiftBerry:
    case PeerAction::DanceDuet:
        return 2;
    case PeerAction::SingNote:
        return 1;
    default:
        return 0;
    }
}

void putOnAir(PeerTracker &tracker, PeerAction action, uint8_t param, uint32_t targetId24, uint32_t nowMs) {
    tracker.txActSeq++;
    if (tracker.txActSeq == 0) {
        tracker.txActSeq = 1;
    }
    tracker.txActType = action;
    tracker.txActParam = param;
    tracker.txTargetId24 = targetId24;
    tracker.txStartMs = nowMs;
    tracker.txExpireMs = nowMs + TX_ACTION_HOLD_MS;
}

} // namespace

void peerTrackerPrune(PeerTracker &tracker, uint32_t nowMs) {
    if (tracker.lastBuzzDecayMs == 0) {
        tracker.lastBuzzDecayMs = nowMs;
    } else if (nowMs > tracker.lastBuzzDecayMs) {
        const uint32_t dtMs = nowMs - tracker.lastBuzzDecayMs;
        tracker.lastBuzzDecayMs = nowMs;
        const float drop = static_cast<float>(dtMs) * 0.0105f;
        tracker.buzzEnergy = (tracker.buzzEnergy > drop) ? (tracker.buzzEnergy - drop) : 0.0f;
        if (tracker.buzzEnergy < 12.0f) {
            tracker.buzzKind = AmbientBuzzKind::None;
        }
    }
    for (size_t i = 0; i < MAX_NEARBY_PEERS; ++i) {
        if (tracker.peers[i].active && (nowMs - tracker.peers[i].lastSeenMs > PEER_EXPIRE_MS)) {
            tracker.peers[i] = NearbyPeer{};
        }
    }
    if (tracker.txActType != PeerAction::None && static_cast<int32_t>(nowMs - tracker.txExpireMs) >= 0) {
        tracker.txActType = PeerAction::None;
        tracker.txActParam = 0;
        tracker.txTargetId24 = 0;
    }
    if (tracker.pendingActType != PeerAction::None &&
        (tracker.txActType == PeerAction::None || nowMs - tracker.txStartMs >= TX_GUARD_MS)) {
        if (nowMs - tracker.pendingSinceMs <= TX_PENDING_MAX_MS) {
            putOnAir(tracker, tracker.pendingActType, tracker.pendingActParam, tracker.pendingTargetId24, nowMs);
        }
        tracker.pendingActType = PeerAction::None;
    }
}

void peerTrackerQueueAction(
    PeerTracker &tracker,
    PeerAction action,
    uint8_t param,
    uint32_t targetId24,
    uint32_t nowMs) {
    if (action == PeerAction::None) {
        return;
    }
    const bool guarded = tracker.txActType != PeerAction::None && nowMs - tracker.txStartMs < TX_GUARD_MS &&
                         actionRank(action) < actionRank(tracker.txActType);
    if (!guarded) {
        putOnAir(tracker, action, param, targetId24, nowMs);
        return;
    }
    if (tracker.pendingActType == PeerAction::None || actionRank(action) >= actionRank(tracker.pendingActType)) {
        tracker.pendingActType = action;
        tracker.pendingActParam = param;
        tracker.pendingTargetId24 = targetId24;
        tracker.pendingSinceMs = nowMs;
    }
}

const NearbyPeer *peerTrackerPrimaryCoPlay(const PeerTracker &tracker) {
    if (tracker.selectedSlot < MAX_NEARBY_PEERS) {
        const NearbyPeer &sel = tracker.peers[tracker.selectedSlot];
        if (sel.active && sel.closeCoPlay) {
            return &sel;
        }
    }
    const NearbyPeer *best = nullptr;
    for (size_t i = 0; i < MAX_NEARBY_PEERS; ++i) {
        const NearbyPeer &p = tracker.peers[i];
        if (p.active && p.closeCoPlay) {
            if (best == nullptr || p.rssiSmooth > best->rssiSmooth) {
                best = &p;
            }
        }
    }
    return best;
}

size_t peerTrackerGetClosePeers(
    const PeerTracker &tracker,
    NearbyPeer outPeers[MAX_NEARBY_PEERS]) {
    size_t count = 0;
    for (size_t i = 0; i < MAX_NEARBY_PEERS; ++i) {
        const NearbyPeer &p = tracker.peers[i];
        if (p.active && p.closeCoPlay) {
            outPeers[count++] = p;
        }
    }
    // Stable ascending sort by deviceId24 so 3+ devices never swap left/right slots when RSSI wiggles!
    for (size_t i = 1; i < count; ++i) {
        NearbyPeer key = outPeers[i];
        size_t j = i;
        while (j > 0 && outPeers[j - 1].deviceId24 > key.deviceId24) {
            outPeers[j] = outPeers[j - 1];
            --j;
        }
        outPeers[j] = key;
    }
    return count;
}

bool peerTrackerAnyRadarNearby(const PeerTracker &tracker) {
    for (size_t i = 0; i < MAX_NEARBY_PEERS; ++i) {
        if (tracker.peers[i].active && !tracker.peers[i].socialOptOut &&
            tracker.peers[i].rssiSmooth >= RSSI_RADAR_NEAR_DBM) {
            return true;
        }
    }
    return false;
}

uint8_t peerTrackerCloseCount(const PeerTracker &tracker) {
    uint8_t cnt = 0;
    for (size_t i = 0; i < MAX_NEARBY_PEERS; ++i) {
        if (tracker.peers[i].active && tracker.peers[i].closeCoPlay) {
            cnt++;
        }
    }
    return cnt;
}

AmbientCommotion peerTrackerGetCommotion(const PeerTracker &tracker) {
    AmbientCommotion out{};
    const int e = static_cast<int>(tracker.buzzEnergy + 0.5f);
    out.energy = static_cast<uint8_t>(e < 0 ? 0 : (e > 100 ? 100 : e));
    for (size_t i = 0; i < MAX_NEARBY_PEERS; ++i) {
        if (tracker.peers[i].active && tracker.peers[i].rssiSmooth >= RSSI_EXIT_COPLAY_DBM) {
            out.activePeers++;
            if (tracker.peers[i].remoteInCoPlay) {
                out.pairedPeers++;
            }
        }
    }
    if (out.energy >= 68U) {
        out.level = 2U;
    } else if (out.energy >= 38U) {
        out.level = 1U;
    } else {
        out.level = 0U;
    }
    if (out.level > 0U) {
        out.kind = (tracker.buzzKind != AmbientBuzzKind::None)
                       ? tracker.buzzKind
                       : ((out.pairedPeers >= 2U) ? AmbientBuzzKind::GroupParty : AmbientBuzzKind::SoloWild);
    }
    return out;
}

void peerTrackerCycleSelected(PeerTracker &tracker, int8_t delta) {
    for (size_t step = 1; step <= MAX_NEARBY_PEERS; ++step) {
        const int next = (static_cast<int>(tracker.selectedSlot) +
                          (delta >= 0 ? static_cast<int>(step) : -static_cast<int>(step)) +
                          static_cast<int>(MAX_NEARBY_PEERS) * 2) %
                         static_cast<int>(MAX_NEARBY_PEERS);
        if (tracker.peers[next].active && tracker.peers[next].closeCoPlay) {
            tracker.selectedSlot = static_cast<uint8_t>(next);
            return;
        }
    }
}

ProximityPacket peerTrackerComposeBeacon(
    PeerTracker &tracker,
    const PersistentSave &save,
    uint8_t currentMood,
    bool sleeping,
    bool socialJoined,
    uint32_t nowMs) {
    const bool acting = tracker.txActType != PeerAction::None;
    if (!socialJoined || acting) {
        tracker.phaseWindowOpen = false;
    } else if (tracker.phaseWindowOpen) {
        tracker.phaseWindowOpen = nowMs - tracker.phaseStampMs < STAMP_ON_AIR_MS;
    } else {
        const bool anyPeer = peerTrackerAnyRadarNearby(tracker) || peerTrackerCloseCount(tracker) > 0;
        const uint32_t intervalMs = (tracker.fastSyncPulses > 0) ? 420U : (tracker.band.inMusic ? 900U : anyPeer ? 1800U : 3600U);
        if (tracker.phaseStampMs == 0 || nowMs - tracker.phaseStampMs >= intervalMs) {
            tracker.phaseWindowOpen = true;
            tracker.phaseStampMs = nowMs;
            const uint32_t slot = (peerTrackerSyncedClockMs(tracker, nowMs) % SYNC_SUPER_PERIOD_MS) * 512U / SYNC_SUPER_PERIOD_MS;
            tracker.phaseByte = static_cast<uint8_t>(0x80U | (slot >> 2));
            tracker.phaseFine = slot & 3U;
            if (tracker.fastSyncPulses > 0) {
                tracker.fastSyncPulses--;
            }
        }
    }

    ProximityPacket tx{};
    tx.protoVer = BLE_BUDDY_PROTO_VER;
    tx.deviceId24 = tracker.localId24;
    tx.dnaPacked = packBuddyDna(save.dna);
    tx.stage = save.adopted ? save.stage : 0;
    tx.mood = currentMood;
    tx.sleeping = sleeping;
    tx.inCoPlay = socialJoined && (peerTrackerPrimaryCoPlay(tracker) != nullptr);
    tx.stars = static_cast<uint8_t>(save.stars > 255U ? 255U : save.stars);
    tx.actSeq = acting ? tracker.txActSeq : 0;
    tx.actType = tracker.txActType;
    tx.actParam = acting ? tracker.txActParam : (tracker.phaseWindowOpen ? tracker.phaseByte : 0U);
    tx.phaseFine = !acting && tracker.phaseWindowOpen ? tracker.phaseFine : 0U;
    tx.targetId24 = tracker.txTargetId24;
    tx.friendsMet = save.friendCount;
    tx.socialOptOut = !socialJoined;
    if (socialJoined) {
        tx.band = tracker.band;
    }
    return tx;
}

#ifdef ARDUINO
namespace {

struct RxBeaconItem {
    ProximityPacket pkt;
    int8_t rssi;
};

constexpr size_t RX_RING_CAP = 24;
RxBeaconItem gRxRing[RX_RING_CAP];
volatile uint8_t gRxHead = 0;
volatile uint8_t gRxTail = 0;
portMUX_TYPE gRxMux = portMUX_INITIALIZER_UNLOCKED;

bool gBleReady = false;
uint8_t gLastAdvBytes[31] = {};
size_t gLastAdvLen = 0;
uint32_t gLastAdvUpdateMs = 0;

esp_ble_adv_params_t gAdvParams = {
    .adv_int_min = 0x00A0, // 100 ms
    .adv_int_max = 0x00E0, // 140 ms (gentle on 3.3V rail, <150ms peer responsiveness)
    .adv_type = ADV_TYPE_SCAN_IND,
    .own_addr_type = BLE_ADDR_TYPE_PUBLIC,
    .peer_addr = {0},
    .peer_addr_type = BLE_ADDR_TYPE_PUBLIC,
    .channel_map = ADV_CHNL_ALL,
    .adv_filter_policy = ADV_FILTER_ALLOW_SCAN_ANY_CON_ANY,
};

esp_ble_scan_params_t gScanParams = {
    .scan_type = BLE_SCAN_TYPE_PASSIVE,
    .own_addr_type = BLE_ADDR_TYPE_PUBLIC,
    .scan_filter_policy = BLE_SCAN_FILTER_ALLOW_ALL,
    .scan_interval = 0x0100, // 160 ms
    .scan_window = 0x0048,   // 45 ms (~28% duty cycle: snappy 3-5 device discovery, low RF ripple)
    .scan_duplicate = BLE_SCAN_DUPLICATE_DISABLE,
};

void pushRxBeacon(const ProximityPacket &pkt, int8_t rssi) {
    portENTER_CRITICAL(&gRxMux);
    const uint8_t next = static_cast<uint8_t>((gRxHead + 1U) % RX_RING_CAP);
    if (next != gRxTail) {
        gRxRing[gRxHead].pkt = pkt;
        gRxRing[gRxHead].rssi = rssi;
        gRxHead = next;
    }
    portEXIT_CRITICAL(&gRxMux);
}

bool popRxBeacon(RxBeaconItem &out) {
    portENTER_CRITICAL(&gRxMux);
    if (gRxHead == gRxTail) {
        portEXIT_CRITICAL(&gRxMux);
        return false;
    }
    out = gRxRing[gRxTail];
    gRxTail = static_cast<uint8_t>((gRxTail + 1U) % RX_RING_CAP);
    portEXIT_CRITICAL(&gRxMux);
    return true;
}

void gapEventHandler(esp_gap_ble_cb_event_t event, esp_ble_gap_cb_param_t *param) {
    switch (event) {
    case ESP_GAP_BLE_ADV_DATA_RAW_SET_COMPLETE_EVT:
        esp_ble_gap_start_advertising(&gAdvParams);
        break;
    case ESP_GAP_BLE_SCAN_PARAM_SET_COMPLETE_EVT:
        esp_ble_gap_start_scanning(0);
        break;
    case ESP_GAP_BLE_SCAN_STOP_COMPLETE_EVT:
        esp_ble_gap_start_scanning(0);
        break;
    case ESP_GAP_BLE_SCAN_RESULT_EVT:
        if (param->scan_rst.search_evt == ESP_GAP_SEARCH_INQ_RES_EVT &&
            param->scan_rst.adv_data_len > 0) {
            ProximityPacket decoded{};
            if (decodeBleAdvPayload(
                    param->scan_rst.ble_adv,
                    param->scan_rst.adv_data_len,
                    decoded)) {
                pushRxBeacon(decoded, static_cast<int8_t>(param->scan_rst.rssi));
            }
        } else if (param->scan_rst.search_evt == ESP_GAP_SEARCH_INQ_CMPL_EVT) {
            esp_ble_gap_start_scanning(0);
        }
        break;
    default:
        break;
    }
}

} // namespace
#endif

void bleProximityInit(uint32_t localDeviceId24) {
#ifdef ARDUINO
    if (gBleReady) {
        return;
    }
    if (!btStarted() && !btStart()) {
        Serial.println("[ble] btStart failed");
        return;
    }
    if (esp_bluedroid_get_status() == ESP_BLUEDROID_STATUS_UNINITIALIZED) {
        if (esp_bluedroid_init() != ESP_OK) {
            Serial.println("[ble] bluedroid_init failed");
            return;
        }
    }
    if (esp_bluedroid_get_status() != ESP_BLUEDROID_STATUS_ENABLED) {
        if (esp_bluedroid_enable() != ESP_OK) {
            Serial.println("[ble] bluedroid_enable failed");
            return;
        }
    }

    esp_ble_tx_power_set(ESP_BLE_PWR_TYPE_ADV, ESP_PWR_LVL_N0);
    esp_ble_tx_power_set(ESP_BLE_PWR_TYPE_SCAN, ESP_PWR_LVL_N0);
    esp_ble_tx_power_set(ESP_BLE_PWR_TYPE_DEFAULT, ESP_PWR_LVL_N0);

    esp_ble_gap_register_callback(gapEventHandler);

    // Configure scan response with human-readable name "XM-Buddy-XXXX"
    char nameBuf[18];
    std::snprintf(nameBuf, sizeof(nameBuf), "XM-Buddy-%04X", static_cast<unsigned>(localDeviceId24 & 0xFFFFU));
    const uint8_t nameLen = static_cast<uint8_t>(std::strlen(nameBuf));
    uint8_t scanRsp[24] = {};
    scanRsp[0] = static_cast<uint8_t>(nameLen + 1);
    scanRsp[1] = 0x09; // Complete Local Name
    std::memcpy(&scanRsp[2], nameBuf, nameLen);
    esp_ble_gap_config_scan_rsp_data_raw(scanRsp, static_cast<uint32_t>(nameLen + 2));

    esp_ble_gap_set_scan_params(&gScanParams);
    gBleReady = true;
    Serial.printf("[ble] Proximity mesh ready as %s (id=%06X)\n", nameBuf, static_cast<unsigned>(localDeviceId24));
#else
    (void)localDeviceId24;
#endif
}

void bleProximitySync(
    PeerTracker &tracker,
    const PersistentSave &save,
    uint8_t currentMood,
    bool sleeping,
    uint32_t nowMs,
    IncomingPeerEvent *outEvents,
    size_t maxEvents,
    size_t &outEventCount,
    bool socialJoined) {
    outEventCount = 0;
#ifdef ARDUINO
    if (!gBleReady) {
        return;
    }

    RxBeaconItem item{};
    while (popRxBeacon(item)) {
        IncomingPeerEvent ev = peerTrackerIngest(tracker, item.pkt, item.rssi, nowMs);
        if (socialJoined && (ev.valid || ev.newlyJoinedCoPlay) &&
            outEvents != nullptr && outEventCount < maxEvents) {
            outEvents[outEventCount++] = ev;
        }
    }

    peerTrackerPrune(tracker, nowMs);

    const ProximityPacket tx =
        peerTrackerComposeBeacon(tracker, save, currentMood, sleeping, socialJoined, nowMs);
    uint8_t rawAdv[31];
    const size_t advLen = encodeBleAdvPayload(tx, rawAdv);
    const bool changed = (advLen != gLastAdvLen) || (std::memcmp(rawAdv, gLastAdvBytes, advLen) != 0);
    if (changed || gLastAdvLen == 0) {
        std::memcpy(gLastAdvBytes, rawAdv, advLen);
        gLastAdvLen = advLen;
        gLastAdvUpdateMs = nowMs;
        esp_ble_gap_config_adv_data_raw(rawAdv, static_cast<uint32_t>(advLen));
    }
#else
    (void)tracker;
    (void)save;
    (void)currentMood;
    (void)sleeping;
    (void)nowMs;
    (void)outEvents;
    (void)maxEvents;
    (void)socialJoined;
#endif
}
