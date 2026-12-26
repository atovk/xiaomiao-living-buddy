#pragma once

#include <cstdint>

#include "ble_proximity.h"
#include "buddy_dna.h"
#include "gesture.h"
#include "secrets.h"
#include "sensors.h"
#include "songbook.h"
#include "sound_synth.h"

// Game rules. Pure C++ (no Arduino), advanced one frame at a time by petWorldStep(); the renderer
// only reads PetWorld. See world_*.cpp for the individual screens.

struct ButtonInput {
    bool up = false;
    bool down = false;
    bool left = false;
    bool right = false;
    bool a = false;
    bool b = false;
    bool upPressed = false;
    bool downPressed = false;
    bool leftPressed = false;
    bool rightPressed = false;
    bool aPressed = false;
    bool bPressed = false;
};

enum class WorldMode : uint8_t {
    HatchingEgg = 0,
    MainStage = 1,
    GameFeedCount = 2,
    GameMusicEcho = 3,
    AlbumCard = 4,
    ResetConfirm = 5
};

enum class BuddyPose : uint8_t {
    EggRock = 0,
    IdleBreathe = 1,
    HappyBounce = 2,
    CuriousTilt = 3,
    EatingOpen = 4,
    ChewingPuff = 5,
    BellyPat = 6,
    CoverEyes = 7,
    PeekabooJump = 8,
    DizzyStars = 9,
    ChillyShiver = 10,
    WarmGlow = 11,
    SingingNote = 12,
    DancingSway = 13,
    YawnStretch = 14,
    SleepingZzz = 15,
    WavingFriend = 16,
    EvolvingHalo = 17
};

enum class NeedCue : uint8_t {
    None = 0,
    HungryBerry = 1,
    WantMusic = 2,
    WantHug = 3, // cold, or nobody has cuddled it for a while
    SleepyMoon = 4
};
constexpr uint8_t NEED_COUNT = 5;

enum class SkyPhase : uint8_t { Day = 0, Dusk = 1, Night = 2 };

// Dock items, left to right.
constexpr uint8_t DOCK_FEED = 0;
constexpr uint8_t DOCK_MUSIC = 1;
constexpr uint8_t DOCK_CARE = 2;
constexpr uint8_t DOCK_SLEEP = 3;
constexpr uint8_t DOCK_FRIENDS = 4;

// "Me" pages, left to right.
constexpr uint8_t ME_PAGE_CARD = 0;
constexpr uint8_t ME_PAGE_STICKERS = 1;
constexpr uint8_t ME_PAGE_FRIENDS = 2;
constexpr uint8_t ME_PAGE_COUNT = 3;
constexpr uint8_t STICKER_COLS = 4;

constexpr uint8_t BERRY_COUNT = 3;
constexpr uint8_t MAX_ORDER_LEN = 5;
constexpr uint8_t MOLE_SPOTS = 4;

struct FallingBerry {
    bool active = false;
    uint8_t colorIdx = 0; // 0 = circle, 1 = triangle, 2 = square
    float x = 80.0f;
    float y = 24.0f;
    float vx = 0.0f; // non-zero while it bounces off the Buddy's head
    float vy = 0.0f;
    uint32_t bounceUntilMs = 0;
};

struct FlyingGift {
    bool active = false;
    bool incoming = false; // false = rolling out to a friend, true = rolling in
    uint8_t colorIdx = 0;
    uint8_t peerSlot = 0;  // coPlayPeers[slot] that sent or receives it
    float progress = 0.0f; // 0..1
};

struct FriendSeen {
    uint32_t deviceId24 = 0;
    uint32_t dnaPacked = 0;
    uint32_t lastMs = 0;
};

constexpr uint8_t MAX_TONES = 8;

struct PetWorldOutput {
    SoundEffect sfx = SoundEffect::None;
    float sfxPitchMul = 1.0f;
    SoundEffect friendSfx = SoundEffect::None; // may sound together with our own
    float friendPitchMul = 1.0f;
    uint8_t friendTimbre = 0;
    Tone tones[MAX_TONES]{}; // the notes of the song that begin around now
    uint8_t toneCount = 0;
    LedMode ledMode = LedMode::Off;
    uint32_t ledClockMs = 0; // the shared clock, or the beat of the song
    PeerAction txPeerAction = PeerAction::None;
    uint8_t txPeerParam = 0;
    uint32_t txPeerTargetId = 0;
    bool saveDirty = false;
    bool saveImmediate = false;
    bool volumeChanged = false;
    bool secretsDirty = false;
};

struct PetWorld {
    uint32_t selfId = 0; // this console among the others (set once at boot)
    WorldMode mode = WorldMode::HatchingEgg;
    BuddyPose pose = BuddyPose::EggRock;
    uint32_t rngState = 0x12345678U;
    uint32_t lastStepMs = 0;

    // ---- Egg ----
    uint8_t eggTaps = 0;
    uint32_t eggJitterAcc = 0;
    uint32_t lastEggBeatMs = 0;
    uint32_t lastEggShakeMs = 0;
    uint32_t lastEggTapMs = 0; // render: crack flash
    uint32_t hatchedMs = 0;    // render: shell burst

    // ---- Body: timed pose, sleep, moods ----
    BuddyPose timedPose = BuddyPose::IdleBreathe;
    uint32_t poseUntilMs = 0;
    bool sleeping = false;
    bool sleepByChild = false; // tucked in (button / rocking) rather than nodded off by itself
    uint32_t sleepStartMs = 0;
    bool dreamed = false;
    NeedCue needCue = NeedCue::None;
    uint32_t needSnoozeUntilMs[NEED_COUNT] = {}; // a need that was just answered stays quiet for a while
    uint32_t lastActivityMs = 0;
    uint32_t lastButtonMs = 0;
    uint32_t nextAnticMs = 0;
    uint32_t lastStatDecayMs = 0;
    uint32_t lastWarmRewardMs = 0;
    uint32_t lastCuddleMs = 0;
    uint32_t lastCareStarMs = 0;

    // ---- Stage ----
    float buddyX = 80.0f;
    int8_t gazeX = 0; // -2..+2
    float butterflyPhase = 0.0f;
    float lean = 0.0f; // smoothed left/right tilt, -1..+1 (scenery parallax, snow drift)
    SkyPhase sky = SkyPhase::Day;
    uint32_t skyChangedMs = 0;
    uint32_t dandelionUntilMs = 0;
    uint32_t warmAuraUntilMs = 0;
    uint32_t heartBurstUntilMs = 0;
    bool peekabooArmed = false;

    // ---- Dock and screen changes ----
    uint8_t dockIdx = DOCK_FEED;
    uint8_t dockPrevIdx = DOCK_FEED;
    uint32_t dockMovedMs = 0;
    uint32_t dockActivatedMs = 0;
    uint32_t modeChangedMs = 0; // wipe grows out of (or shrinks back into) modeOriginX
    int16_t modeOriginX = 80;
    bool modeLeaving = false;

    // ---- Buttons with a tap / hold distinction ----
    HoldTracker holdA{};
    HoldTracker holdB{};
    HoldTracker holdUp{};
    uint32_t lastStrokeMs = 0;
    uint8_t bTapStreak = 0;
    uint32_t lastBTapMs = 0;

    // ---- Me pages ----
    uint8_t mePage = ME_PAGE_CARD;
    uint8_t mePrevPage = ME_PAGE_CARD;
    uint32_t mePageMs = 0;
    uint8_t stickerCursor = 0;
    uint32_t stickerCursorMs = 0;
    uint32_t resetHoldStartMs = 0;
    uint8_t resetHoldPct = 0;

    // ---- Feeding ----
    uint8_t order[MAX_ORDER_LEN] = {};
    uint8_t targetBerryColor = 0; // order[fedBerryCount]
    uint8_t targetBerryCount = 3; // 1..5
    uint8_t fedBerryCount = 0;
    uint8_t ordersDone = 0; // this visit; raises the difficulty and brings the golden apple
    uint32_t feedCelebrateUntilMs = 0;
    uint32_t feedJumpMs = 0;  // A: jump and catch
    uint32_t feedCaughtMs = 0;
    float feedCaughtX = 80.0f;
    FallingBerry berries[BERRY_COUNT]{};
    FallingBerry golden{};
    uint32_t giantUntilMs = 0;

    // ---- Music ----
    // The song is a ruler of eighths. It lies still until somebody presses, and then moves on beat by beat.
    uint8_t songIdx = 0;
    uint8_t songStep = 0;      // the next note to be brought in, always on a beat
    uint32_t songOriginMs = 0; // when the song began, or would have begun, at the pace of this moment
    uint8_t songSounded = 0;   // eighths the synthesizer has got already
    uint8_t songUntil = 0;     // ... it plays on up to here and waits
    bool songQueued = false;   // pressed ahead of the beat: the next note will come by itself, in time
    uint32_t songCueMs = 0;    // the last beat that came by itself
    uint32_t lastSongPressMs = 0;
    uint8_t songPresses = 0;   // in this song, on this console
    uint8_t ornamentCount = 0;
    uint8_t activeNotePad = PAD_NONE;
    uint32_t noteHighlightUntilMs = 0;
    uint32_t noteHitMs = 0;  // render: ring on the note that just sounded
    uint8_t noteHitDegree = 0;
    uint32_t phraseClearUntilMs = 0;
    uint8_t melodyBuf[8] = {};
    uint8_t melodyLen = 0;
    uint32_t lastMelodyNoteMs = 0;
    MelodyMatch melody{};
    uint32_t bandInviteUntilMs = 0; // a friend started playing while we were busy elsewhere
    uint8_t bandInviteSong = 0;
    uint32_t tuneUntilMs = 0; // a jingle is sounding here: my part of the band rests

    // ---- Band: two or more consoles on the music screen (world_band.cpp) ----
    uint8_t bandSize = 0; // me included; 0 = on my own
    uint8_t bandRank = 0; // my place by console id
    uint8_t bandRankOf[MAX_NEARBY_PEERS] = {0xFF, 0xFF, 0xFF, 0xFF}; // 0xFF: not in the band
    bool bandPlaying = false;
    int32_t bandOriginMs = 0; // songOriginMs on the shared clock, a whole number of eighths
    uint8_t bandFrom = 0;     // where it was started last
    uint8_t bandKept = 0xFF;  // the last phrase during which somebody kept pressing
    uint8_t bandKeptByMe = 0xFF;
    uint8_t bandPlayers = 0;  // who has pressed in this song, one bit per rank
    BandState band{};         // what the others are told

    // Eighths by which my voice of a round comes in after the first one.
    uint8_t songEntry() const { return bandSize >= 2U ? bandEntry(songIdx, bandRank) : uint8_t{0}; }

    // ---- Secrets ----
    uint16_t secretsMask = 0;
    SecretId activeSecret = SecretId::None;
    uint32_t secretStartMs = 0;
    uint32_t secretUntilMs = 0;
    SecretId cardSecret = SecretId::None; // "you found something" card
    uint32_t cardStartMs = 0;             // 0 while waiting (found in a dream, shown on waking)
    SecretId hintSecret = SecretId::None; // what the Buddy is day-dreaming about
    uint32_t hintStartMs = 0;
    uint32_t hintUntilMs = 0;
    SecretId lastHintSecret = SecretId::None;
    uint8_t partyCodeStep = 0;
    uint32_t lastPartyCodeMs = 0;
    uint8_t shakeStreak = 0;
    uint32_t lastShakeMs = 0;
    uint8_t knockStreak = 0; // knocks on the shell or pats on the head
    uint32_t lastKnockMs = 0;
    uint8_t rattleStreak = 0; // LEFT RIGHT LEFT ... in quick alternation
    uint8_t lastRattlePad = PAD_NONE;
    uint32_t lastRattleMs = 0;
    uint8_t peekStreak = 0;
    uint32_t lastPeekMs = 0;
    uint8_t moleSpot = 0;
    uint32_t moleSpotMs = 0;
    float snowDrift = 0.0f;

    // ---- Social: joining (hold B 5 s to leave nearby, hold A 5 s to come back) ----
    bool socialJoined = true;
    uint32_t socialHoldStartMs = 0;
    uint8_t socialHoldPct = 0;
    bool socialHoldJoining = false; // false = holding B to leave, true = holding A to join
    bool socialHoldLatched = false;
    uint8_t ambientBuzzLevel = 0; // while not joined: 0 calm, 1 something is going on, 2 party next door
    AmbientBuzzKind ambientBuzzKind = AmbientBuzzKind::None;

    // ---- Social: friends on stage ----
    bool hasLiveBlePeer = false;
    uint8_t coPlayPeerCount = 0;
    NearbyPeer coPlayPeers[MAX_NEARBY_PEERS]{};
    BuddyPose coPlayPoses[MAX_NEARBY_PEERS] = {
        BuddyPose::IdleBreathe, BuddyPose::IdleBreathe, BuddyPose::IdleBreathe, BuddyPose::IdleBreathe,
    };
    uint32_t coPlayPoseUntilMs[MAX_NEARBY_PEERS] = {};
    uint32_t coPlayGreetingUntilMs = 0;
    FriendSeen recentlySeen[MAX_NEARBY_PEERS]{}; // who was here just now: a beacon gap is no reunion
    bool soloVisitorActive = false; // forest visitor, when no real friend is around
    BuddyDNA soloVisitorDna{};
    uint8_t soloVisitorStage = 2;
    BuddyPose peerPose = BuddyPose::IdleBreathe; // visitor's pose
    uint32_t peerPoseUntilMs = 0;
    uint32_t lastPourGiftMs = 0;
    int8_t pourDoneDir = 0; // tilt side that already poured; level out to pour again
    uint8_t giftRoundRobinIdx = 0;
    FlyingGift flyingGift{};
    uint8_t lastActorSlot = 0xFF; // friend who acted last
    uint32_t lastActorMs = 0;
    uint32_t lastWaveSentMs = 0;
    uint8_t lastPeerRxPad = PAD_NONE;
    uint32_t lastPeerRxPadMs = 0;
    uint32_t recentChordPeerIds[2] = {};
    uint32_t recentChordPeerMs[2] = {};
    uint32_t visitorReplyMs = 0; // when the forest visitor answers back

    // ---- Social: how lively it is right now ----
    float interactionHeat = 0.0f; // 0..100, cools ~12/s; drawn as the string of lights
    uint32_t lastHeatMs = 0;
    uint8_t heatLevel = 0;        // 0 calm, 1 lively, 2 party
    uint32_t lastFireworksMs = 0;
};

void petWorldInit(PetWorld &world, const PersistentSave &save, uint32_t seedSalt, uint32_t nowMs);

void petWorldStep(
    PetWorld &world,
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
    uint32_t syncMs, // the clock shared with the consoles nearby
    PetWorldOutput &out,
    const AmbientCommotion &commotion = AmbientCommotion{});

inline bool secretShowing(const PetWorld &w, SecretId id, uint32_t nowMs) {
    return w.activeSecret == id && nowMs < w.secretUntilMs;
}
// Where the song is, in ms from its beginning. Stands still while it waits for a press.
inline int32_t songClockMs(const PetWorld &w, uint32_t nowMs) {
    const int32_t t = static_cast<int32_t>(nowMs - w.songOriginMs), end = static_cast<int32_t>(w.songUntil * EIGHTH_MS);
    return t < end ? t : end;
}
inline bool coPlayActive(const PetWorld &w) { return w.hasLiveBlePeer || w.soloVisitorActive; }

// Dock item that answers a need, 0xFF for none.
uint8_t needCueDockIndex(NeedCue cue);
// Volume bars 1..3 for the stored volume modes (1 = soft, 0 = standard, 3 = loud).
uint8_t volumeBars(uint8_t volumeMode);
