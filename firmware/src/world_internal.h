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
