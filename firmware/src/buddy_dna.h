#pragma once

#include <cstddef>
#include <cstdint>

enum class BuddySpecies : uint8_t { // saved in every pet: append only
    Cat = 0,
    Bunny = 1,
    Dragon = 2,
    Penguin = 3,
    Robot = 4,
    Ghost = 5,
    Axolotl = 6,
    Slime = 7,
    Cactus = 8,
    Capybara = 9,
    Chonk = 10,
    Duck = 11,
    Goose = 12,
    Mushroom = 13,
    Octopus = 14,
    Owl = 15,
    Snail = 16,
    Turtle = 17,
    Count = 18
};
constexpr uint8_t BUDDY_SPECIES_COUNT = static_cast<uint8_t>(BuddySpecies::Count);

enum class EyeStyle : uint8_t {
    RoundSparkle = 0,
    Starry = 1,
    GentleArc = 2,
    Count = 3
};

enum class HeadTrait : uint8_t {
    Ahoge = 0,
    Sprout = 1,
    StarClip = 2,
    Bowtie = 3,
    Bell = 4,
    MiniCrown = 5,
    Count = 6
};

enum class Temperament : uint8_t {
    Playful = 0,
    Gentle = 1,
    Musical = 2,
    Count = 3
};

enum class GrowthStage : uint8_t {
    Egg = 0,
    Baby = 1,
    Child = 2,
    StarBuddy = 3
};

constexpr uint8_t BUDDY_PALETTE_COUNT = 8;
constexpr size_t MAX_SAVED_FRIENDS = 8;

struct HardwareEntropy {
    uint64_t efuseMac = 0;
    uint32_t trng = 0;
    uint16_t lightAdc = 0;
    uint16_t tempAdc = 0;
    int16_t imuX = 0;
    int16_t imuY = 0;
    int16_t imuZ = 0;
    uint32_t humanTimingJitterUs = 0;
};

struct BuddyDNA {
    uint8_t species = 0;        // 0..17 (BuddySpecies)
    uint8_t paletteIdx = 0;     // 0..7
    uint8_t eyeStyle = 0;       // 0..2 (EyeStyle)
    uint8_t headTrait = 0;      // 0..5 (HeadTrait)
    uint8_t temperament = 0;    // 0..2 (Temperament)
    uint8_t voicePitchStep = 15;// 0..31 -> 0.88f..1.15f
    uint16_t birthSig = 0;      // 10-bit unique spot/birthmark signature
};

struct FriendRecord {
    bool valid = false;
    uint32_t deviceId24 = 0;
    uint32_t dnaPacked = 0;
    uint8_t stage = 1;
    uint16_t meetCount = 0;
};

// Stored in flash as one raw blob: changing its size makes every existing pet unreadable.
// Put new persistent data under its own NVS key instead (see storageLoadSecretsMask).
struct PersistentSave {
    bool adopted = false;
    BuddyDNA dna{};
    uint8_t stage = static_cast<uint8_t>(GrowthStage::Egg);
    uint8_t fullness = 75;      // 0..100
    uint8_t happiness = 80;     // 0..100
    uint16_t stars = 0;
    uint8_t volumeMode = 0;     // 0=standard, 1=soft, 3=loud (2=mute was removed from the UI)
    uint8_t friendCount = 0;
    FriendRecord friends[MAX_SAVED_FRIENDS]{};
};
static_assert(sizeof(PersistentSave) == 148, "PersistentSave layout is frozen: it is an on-flash format");

uint32_t mixHardwareEntropy(const HardwareEntropy &entropy);
uint32_t deriveDeviceId24(uint64_t efuseMac);
BuddyDNA generateBuddyDna(uint32_t seed);
uint32_t packBuddyDna(const BuddyDNA &dna);
BuddyDNA unpackBuddyDna(uint32_t packed);
float voicePitchMultiplier(const BuddyDNA &dna, GrowthStage stage);
GrowthStage stageForStars(uint16_t stars, bool hatched);

// Deterministic 0..3 acoustic chord instrument timbre derived from Buddy DNA:
//   0 = Warm Kalimba, 1 = Velvet Rhodes, 2 = Woody Harp, 3 = Crystal Celesta
inline uint8_t buddyChordTimbre(const BuddyDNA &dna) {
    return static_cast<uint8_t>((dna.species + dna.paletteIdx) & 3U);
}
bool upsertFriendRecord(
    PersistentSave &save,
    uint32_t peerId24,
    uint32_t peerDnaPacked,
    uint8_t peerStage);

void storageInit();
bool storageLoad(PersistentSave &outSave);
void storageSave(const PersistentSave &save, bool forceImmediate, uint32_t nowMs);
void storageResetAdoption(PersistentSave &save, uint32_t nowMs);
uint16_t storageLoadSecretsMask();
void storageSaveSecretsMask(uint16_t mask);
