#pragma once

#include <cstddef>
#include <cstdint>

#include "buddy_dna.h"

constexpr uint16_t BLE_BUDDY_COMPANY_ID = 0x584D; // "MX" / "XM" little-endian 0x4D, 0x58
constexpr uint8_t BLE_BUDDY_PROTO_VER = 0x01;
constexpr size_t MAX_NEARBY_PEERS = 4;
constexpr uint32_t SYNC_SUPER_PERIOD_MS = 4800U; // Divisible by 2400(breath), 1600(radar), 1200(duet), 480(sparkle)

enum class PeerAction : uint8_t {
    None = 0,
    Wave = 1,
    GiftBerry = 2,
    SingNote = 3,
    HeartReply = 4,
    DanceDuet = 5,
    SecretSpell = 6
};

enum class AmbientBuzzKind : uint8_t {
    None = 0,
    SoloWild = 1,   // Single nearby buddy going wild by itself ("单 buddy 自嗨")
    MusicJam = 2,   // Nearby chord/melody jamming
    GroupParty = 3  // Multiple nearby buddies paired up & interacting ("结伴互动很多")
};

struct AmbientCommotion {
    uint8_t energy = 0;  // 0..100 smoothed nearby excitement score
    uint8_t level = 0;   // 0=quiet, 1=lively curiosity (>=38), 2=wild party contagion (>=70)
    AmbientBuzzKind kind = AmbientBuzzKind::None;
    uint8_t activePeers = 0;
    uint8_t pairedPeers = 0;
};

// Music screen: where a console is in its song. With the shared clock this is all the others need to play
// along; every beacon says it again, so it does not matter that most of them get lost.
struct BandState {
    bool inMusic = false;
    bool playing = false; // false: waiting at the beginning of `block`
    bool keen = false;    // a child has been pressing here: the song goes on after this phrase
    uint8_t song = 0;     // 0..7
    uint8_t block = 0;    // 0..15, bars of 8 eighths
    uint8_t offset = 0;   // 0..15, eighth of the shared clock on which the song began
};

struct ProximityPacket {
    uint8_t protoVer = BLE_BUDDY_PROTO_VER;
    uint32_t deviceId24 = 0;
    uint32_t dnaPacked = 0;
    uint8_t stage = 1;
    uint8_t mood = 0;
    bool sleeping = false;
    bool inCoPlay = false;
    uint8_t stars = 0;
    uint8_t actSeq = 0;
    PeerAction actType = PeerAction::None;
    uint8_t actParam = 0;
    uint32_t targetId24 = 0; // 0 = broadcast to all nearby peers
    uint8_t friendsMet = 0;
    bool socialOptOut = false; // true when player held B >5s to exit social co-play
    uint8_t phaseFine = 0;     // two more bits for the clock stamp in actParam
    BandState band{};
};

struct NearbyPeer {
    bool active = false;
    bool closeCoPlay = false;
    bool socialOptOut = false;
    bool remoteInCoPlay = false;
    uint32_t deviceId24 = 0;
    uint32_t dnaPacked = 0;
    BuddyDNA dna{};
    uint8_t stage = 1;
    uint8_t mood = 0;
    bool sleeping = false;
    int8_t rssiSmooth = -100;
    uint8_t seenPackets = 0;
    uint32_t lastSeenMs = 0;
    uint8_t lastHandledActSeq = 0;
    uint8_t lastObservedActSeq = 0;
    uint8_t lastObservedMood = 0;
    uint32_t lastMoodBuzzMs = 0;
    BandState band{}; // as of lastSeenMs
};

struct IncomingPeerEvent {
    bool valid = false;
    bool newlyJoinedCoPlay = false;
    uint32_t fromDeviceId24 = 0;
    uint32_t fromDnaPacked = 0;
    uint8_t fromStage = 1;
    PeerAction action = PeerAction::None;
    uint8_t param = 0;
};

struct PeerTracker {
    uint32_t localId24 = 0;
    NearbyPeer peers[MAX_NEARBY_PEERS]{};
    uint8_t selectedSlot = 0;
    uint8_t txActSeq = 0;
    PeerAction txActType = PeerAction::None;
    uint8_t txActParam = 0;
    uint32_t txTargetId24 = 0;
    uint32_t txStartMs = 0;
    uint32_t txExpireMs = 0;
    PeerAction pendingActType = PeerAction::None; // waits until a more important one has been heard
    uint8_t pendingActParam = 0;
    uint32_t pendingTargetId24 = 0;
    uint32_t pendingSinceMs = 0;
    BandState band{}; // what the music screen wants to be known
    int32_t clockOffsetMs = 0;
    uint8_t fastSyncPulses = 4;
    bool phaseWindowOpen = false; // the beacon carries a fresh clock stamp right now
    uint8_t phaseByte = 0;
    uint8_t phaseFine = 0;
    uint32_t phaseStampMs = 0;
    float buzzEnergy = 0.0f;
    AmbientBuzzKind buzzKind = AmbientBuzzKind::None;
    uint32_t lastBuzzDecayMs = 0;
};

uint8_t computePacketCrc8(const uint8_t *data, size_t len);
size_t encodeBleAdvPayload(const ProximityPacket &pkt, uint8_t outAdv[31]);
bool decodeBleAdvPayload(const uint8_t *adv, size_t len, ProximityPacket &outPkt);

void peerTrackerInit(PeerTracker &tracker, uint32_t localDeviceId24);
IncomingPeerEvent peerTrackerIngest(
    PeerTracker &tracker,
    const ProximityPacket &rx,
    int8_t rssi,
    uint32_t nowMs);
void peerTrackerPrune(PeerTracker &tracker, uint32_t nowMs);
void peerTrackerQueueAction(
    PeerTracker &tracker,
    PeerAction action,
    uint8_t param,
    uint32_t targetId24,
    uint32_t nowMs);
const NearbyPeer *peerTrackerPrimaryCoPlay(const PeerTracker &tracker);
size_t peerTrackerGetClosePeers(
    const PeerTracker &tracker,
    NearbyPeer outPeers[MAX_NEARBY_PEERS]);
bool peerTrackerAnyRadarNearby(const PeerTracker &tracker);
uint8_t peerTrackerCloseCount(const PeerTracker &tracker);
AmbientCommotion peerTrackerGetCommotion(const PeerTracker &tracker);
uint32_t peerTrackerSyncedClockMs(const PeerTracker &tracker, uint32_t nowMs);
void peerTrackerCycleSelected(PeerTracker &tracker, int8_t delta);
// What this console advertises at this moment.
ProximityPacket peerTrackerComposeBeacon(
    PeerTracker &tracker,
    const PersistentSave &save,
    uint8_t currentMood,
    bool sleeping,
    bool socialJoined,
    uint32_t nowMs);

void bleProximityInit(uint32_t localDeviceId24);
void bleProximitySync(
    PeerTracker &tracker,
    const PersistentSave &save,
    uint8_t currentMood,
    bool sleeping,
    uint32_t nowMs,
    IncomingPeerEvent *outEvents,
    size_t maxEvents,
    size_t &outEventCount,
    bool socialJoined = true);
