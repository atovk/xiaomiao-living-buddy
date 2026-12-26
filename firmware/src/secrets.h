#pragma once

#include <cstddef>
#include <cstdint>

#include "sound_synth.h"

// The 12 collectible secrets ("stickers").
//
// Every secret has a pictogram hint, because the players cannot read: the Buddy day-dreams about one
// it has not found yet, and the sticker book shows the same pictogram for each empty slot.
// Many consoles have no motion sensor, so everything that can be shaken or knocked out of the console
// can be done with the buttons too, and the hints show whichever works.
// Ids go over the air in PeerAction::SecretSpell, so never renumber them.
enum class SecretId : uint8_t {
    None = 0,
    TigerSprint = 1,     // music: 1-2-3-1-1-2
    LambParade = 2,      // music: 3-2-1-2-3-3
    MeteorShower = 3,    // music: 1-1-5-5-3-1
    FireflySpell = 4,    // music: 3-5-2-3-5-2
    CoolShadesParty = 5, // home: UP UP LEFT RIGHT LEFT RIGHT
    SyncSupernova = 6,   // home: B B B, or two friends waving / playing the same chord together
    SnowGlobe = 7,       // home: shake twice, or rattle LEFT RIGHT LEFT RIGHT LEFT RIGHT; tilt / arrows steer the snow
    MoleKnock = 8,       // home: knock three times, or pat UP UP UP; more of it makes the mole pop up elsewhere
    PeekMaster = 9,      // home: play peek-a-boo three times in a row
    DreamWhale = 10,     // put the Buddy to bed and wait quietly
    GoldenApple = 11,    // feeding: finish two orders, then catch the golden apple
    FriendFireworks = 12 // together: keep playing until the string of lights is full
};
constexpr uint8_t SECRET_COUNT = 12;
constexpr uint16_t ALL_SECRETS_MASK = (1U << SECRET_COUNT) - 1U;

enum class SecretHint : uint8_t { Melody, ArrowCode, Shake, Knock, Peek, TapB, Sleep, Feed, Friends };

struct SecretInfo {
    SecretHint hint;
    uint16_t showMs; // length of the show on stage
    SoundEffect sfx;
    uint8_t seqLen;  // arrow sequence for Melody / ArrowCode hints
    uint8_t seq[6];
};

const SecretInfo &secretInfo(SecretId id);
constexpr uint16_t secretBit(SecretId id) {
    return static_cast<uint16_t>(1U << (static_cast<uint8_t>(id) - 1U));
}
constexpr bool secretValid(uint8_t raw) { return raw >= 1U && raw <= SECRET_COUNT; }

// Looks for a secret melody at the end of the last few arrow presses.
struct MelodyMatch {
    SecretId complete = SecretId::None;  // all 6 notes played
    SecretId candidate = SecretId::None; // on its way (3 or more opening notes played)
    uint8_t matched = 0;                 // how many notes of the candidate are done
    uint8_t nextPad = 0xFF;              // arrow that continues it
};
MelodyMatch matchSecretMelody(const uint8_t *pads, uint8_t len);

// Next secret worth hinting at after `after`, skipping found ones and those that need a friend
// nearby when there is none. None when there is nothing left to hint.
SecretId nextSecretToHint(uint16_t foundMask, SecretId after, bool friendsAround);
