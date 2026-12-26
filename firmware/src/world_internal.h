#pragma once

#include "pet_world.h"

// Shared by the world_*.cpp files only.
namespace world {

struct Ctx {
    PetWorld &w;
    PersistentSave &save;
    const ButtonInput &btn;
    const SensorSnapshot &sens;
    const NearbyPeer *peers;
    size_t peerCount;
    bool radarNearby;
    const IncomingPeerEvent *events;
    size_t eventCount;
    uint64_t efuseMac;
    uint32_t hwTrng;
    uint32_t now;
    uint32_t sync;
    PetWorldOutput &out;
    const AmbientCommotion &commotion;

    float dt = 1.0f;    // frame time in units of 33 ms
    float pitch = 1.0f; // this Buddy's voice
    bool anyPress = false;
    bool knock = false; // shell knock that is not just a button being pressed hard
    float heat = 0.0f;  // liveliness added this frame by playing with the forest visitor
    GestureResult tapA{};
    GestureResult tapB{};
    GestureResult strokeUp{};
};

// ---- Helpers (world_common.cpp) ----
uint32_t nextRand(PetWorld &w);
uint8_t clampAdd(uint8_t value, int delta);
uint32_t stamp(uint32_t nowMs); // 0 means "never" in every *Ms field, so a stamp is never 0
void playPose(Ctx &c, BuddyPose pose, uint32_t durationMs);
void say(Ctx &c, SoundEffect sfx); // in the Buddy's own voice pitch
void clickStep(Ctx &c, int index);  // menu step: climbs the pentatonic scale from left to right
void hearts(Ctx &c, uint32_t durationMs);
// A note of a song. `atMs` may lie a little ahead: it will sound exactly then.
void playNote(Ctx &c, const PartNote &p, uint32_t atMs, uint8_t timbre, bool lead);
void releaseHolds(PetWorld &w); // the press that got us here must not count again as a tap or hold
void changeMode(Ctx &c, WorldMode mode, int originX, bool leaving = false);
void goHome(Ctx &c);
void awardStars(Ctx &c, uint8_t stars);
// For things a child can repeat endlessly (hugs, peek-a-boo, replayed secrets): at most one award
// per 45 s, so growing up takes real play instead of mashing one button.
void awardCareStars(Ctx &c, uint8_t stars);
void answerNeed(Ctx &c, NeedCue need, uint32_t quietMs);

// ---- Secrets (world_secrets.cpp) ----
enum class SecretFrom : uint8_t { Child, Friend, Replay };
bool startSecret(Ctx &c, SecretId id, SecretFrom from);
void stepSecrets(Ctx &c);          // expiry, card
bool detectBodySecrets(Ctx &c);    // shake / knock; true when one started
bool detectButtonSecrets(Ctx &c);  // the same with LEFT RIGHT ... / UP UP UP; true when the press is used up
void noteForMelody(Ctx &c, uint8_t pad);
bool stepPartyCode(Ctx &c);
void stepHints(Ctx &c, bool idleAtHome);

// ---- Screens ----
void stepEgg(Ctx &c);
void stepHome(Ctx &c);
void stepFeed(Ctx &c);
void stepMusic(Ctx &c);
void stepMe(Ctx &c);
void stepResetConfirm(Ctx &c);
void enterFeed(Ctx &c);
void enterMusic(Ctx &c, uint8_t songIdx, int originX);
void enterMe(Ctx &c);
void fallAsleep(Ctx &c, bool byChild);

// ---- Songs (world_music.cpp, world_band.cpp) ----
constexpr uint32_t SONG_AHEAD_MS = 80; // notes go to the synthesizer this long before they are due
inline uint32_t songTimeOf(const PetWorld &w, uint8_t eighth) { return w.songOriginMs + eighth * EIGHTH_MS; }
inline int32_t msUntil(const Ctx &c, uint32_t whenMs) { return static_cast<int32_t>(whenMs - c.now); }
uint8_t myTimbre(const Ctx &c);
PartNote melodyNote(const SongNote &n, Harmony h);
void showNote(Ctx &c, const SongNote &n, uint32_t atMs); // ring, sparks, cheer at the end of a phrase
void turnPage(Ctx &c, uint8_t songIdx);
void sprinkle(Ctx &c, Harmony h); // the answer to a press between the beats
void playFreeNote(Ctx &c, uint8_t degree, Harmony h);
bool stepBand(Ctx &c, uint8_t arrow); // false: nobody else is on the music screen
BandState bandNews(const Ctx &c);

// ---- Social (world_social.cpp) ----
bool stepSocialHold(Ctx &c); // true on the frame the joined state flips
void syncFriends(Ctx &c);
void handleFriendActions(Ctx &c);
void stepGift(Ctx &c);
void stepFriendPoses(Ctx &c);
void stepVisitor(Ctx &c);
void sendGift(Ctx &c, uint8_t slot, bool toEveryone);
void stepPourGesture(Ctx &c);
LedMode ambientLed(const Ctx &c);
void stepHeat(Ctx &c);

} // namespace world
