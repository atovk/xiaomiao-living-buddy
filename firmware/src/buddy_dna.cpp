#include "buddy_dna.h"

#include <cstring>

#ifdef ARDUINO
#include <Arduino.h>
#include <Preferences.h>
#endif

namespace {

uint64_t splitMix64(uint64_t &state) {
    uint64_t z = (state += 0x9E3779B97F4A7C15ULL);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
}

#ifdef ARDUINO
constexpr uint32_t SAVE_MAGIC = 0x584D4232UL; // "XMB2"
constexpr uint32_t ROUTINE_SAVE_INTERVAL_MS = 60000;
Preferences prefs;
bool prefsReady = false;
uint32_t lastSavedMs = 0;
PersistentSave lastWrittenSave{};
bool hasLastWritten = false;
#endif

} // namespace

uint32_t mixHardwareEntropy(const HardwareEntropy &e) {
    uint64_t acc = e.efuseMac ^ 0xA5A5F00DCAFE1234ULL;
    splitMix64(acc);
    acc ^= (static_cast<uint64_t>(e.trng) << 32) | e.humanTimingJitterUs;
    splitMix64(acc);
    const uint64_t sensorsWord =
        (static_cast<uint64_t>(e.lightAdc & 0xFFFF) << 48) |
        (static_cast<uint64_t>(e.tempAdc & 0xFFFF) << 32) |
        (static_cast<uint64_t>(static_cast<uint16_t>(e.imuX)) << 16) |
        static_cast<uint64_t>(static_cast<uint16_t>(e.imuY ^ e.imuZ));
    acc ^= sensorsWord;
    const uint64_t mixed = splitMix64(acc);
    uint32_t out = static_cast<uint32_t>((mixed >> 32) ^ (mixed & 0xFFFFFFFFULL));
    return out == 0 ? 0x6D2B79F5U : out;
}

uint32_t deriveDeviceId24(uint64_t efuseMac) {
    uint64_t s = efuseMac ^ 0x584D4255444459ULL;
    uint64_t h = splitMix64(s);
    uint32_t id = static_cast<uint32_t>(h ^ (efuseMac >> 24) ^ efuseMac) & 0x00FFFFFFU;
    return id == 0 ? 0x00584D01U : id;
}

BuddyDNA generateBuddyDna(uint32_t seed) {
    uint64_t st = (static_cast<uint64_t>(seed) << 32) ^ 0xD1B54A32D192ED03ULL;
    BuddyDNA dna;
    dna.species = static_cast<uint8_t>(splitMix64(st) % BUDDY_SPECIES_COUNT);
    dna.paletteIdx = static_cast<uint8_t>(splitMix64(st) % BUDDY_PALETTE_COUNT);
    dna.eyeStyle = static_cast<uint8_t>(splitMix64(st) % static_cast<uint8_t>(EyeStyle::Count));
    dna.headTrait = static_cast<uint8_t>(splitMix64(st) % static_cast<uint8_t>(HeadTrait::Count));
    dna.temperament = static_cast<uint8_t>(splitMix64(st) % static_cast<uint8_t>(Temperament::Count));
    dna.voicePitchStep = static_cast<uint8_t>(splitMix64(st) & 0x1FU);
    dna.birthSig = static_cast<uint16_t>(splitMix64(st) & 0x03FFU);
    return dna;
}

// Bit layout (32 bits total):
// [0..2]   species, low 3 bits
// [3..5]   paletteIdx (3b, 0..7)
// [6..7]   eyeStyle (2b, 0..2)
// [8..10]  headTrait (3b, 0..5)
// [11..12] temperament (2b, 0..2)
// [13..17] voicePitchStep (5b, 0..31)
// [18..27] birthSig (10b, 0..1023)
// [28..31] 0x5, plus the high 2 bits of species in bits 29 and 31. They are 0 in everything that was packed
//          when there were only six kinds, so remembered friends stay who they are.
uint32_t packBuddyDna(const BuddyDNA &dna) {
    uint32_t p = 0;
    const uint32_t species = dna.species % BUDDY_SPECIES_COUNT;
    p |= species & 0x07U;
    p |= (static_cast<uint32_t>(dna.paletteIdx % 8) & 0x07U) << 3;
    p |= (static_cast<uint32_t>(dna.eyeStyle % 3) & 0x03U) << 6;
    p |= (static_cast<uint32_t>(dna.headTrait % 6) & 0x07U) << 8;
    p |= (static_cast<uint32_t>(dna.temperament % 3) & 0x03U) << 11;
    p |= (static_cast<uint32_t>(dna.voicePitchStep) & 0x1FU) << 13;
    p |= (static_cast<uint32_t>(dna.birthSig) & 0x03FFU) << 18;
    p |= 0x50000000UL | ((species >> 3) & 1U) << 29 | ((species >> 4) & 1U) << 31;
    return p;
}

BuddyDNA unpackBuddyDna(uint32_t packed) {
    BuddyDNA dna;
    const uint32_t species = (packed & 0x07U) | ((packed >> 29) & 1U) << 3 | ((packed >> 31) & 1U) << 4;
    dna.species = static_cast<uint8_t>(species % BUDDY_SPECIES_COUNT);
    dna.paletteIdx = static_cast<uint8_t>(((packed >> 3) & 0x07U) % BUDDY_PALETTE_COUNT);
    dna.eyeStyle = static_cast<uint8_t>(((packed >> 6) & 0x03U) % static_cast<uint8_t>(EyeStyle::Count));
    dna.headTrait = static_cast<uint8_t>(((packed >> 8) & 0x07U) % static_cast<uint8_t>(HeadTrait::Count));
    dna.temperament = static_cast<uint8_t>(((packed >> 11) & 0x03U) % static_cast<uint8_t>(Temperament::Count));
    dna.voicePitchStep = static_cast<uint8_t>((packed >> 13) & 0x1FU);
    dna.birthSig = static_cast<uint16_t>((packed >> 18) & 0x03FFU);
    return dna;
}

float voicePitchMultiplier(const BuddyDNA &dna, GrowthStage stage) {
    const float base = 0.88f + (static_cast<float>(dna.voicePitchStep & 0x1FU) / 31.0f) * 0.27f;
    if (stage == GrowthStage::Baby) {
        return base * 1.10f;
    }
    if (stage == GrowthStage::Egg) {
        return base * 0.85f;
    }
    return base;
}

GrowthStage stageForStars(uint16_t stars, bool hatched) {
    if (!hatched) {
        return GrowthStage::Egg;
    }
    if (stars >= 36) {
        return GrowthStage::StarBuddy;
    }
    if (stars >= 14) {
        return GrowthStage::Child;
    }
    return GrowthStage::Baby;
}

bool upsertFriendRecord(
    PersistentSave &save,
    uint32_t peerId24,
    uint32_t peerDnaPacked,
    uint8_t peerStage) {
    if (peerId24 == 0) {
        return false;
    }
    for (size_t i = 0; i < MAX_SAVED_FRIENDS; ++i) {
        if (save.friends[i].valid && save.friends[i].deviceId24 == peerId24) {
            save.friends[i].dnaPacked = peerDnaPacked;
            save.friends[i].stage = peerStage;
            if (save.friends[i].meetCount < 0xFFFEU) {
                save.friends[i].meetCount++;
            }
            return false;
        }
    }

    size_t slot = 0;
    bool foundEmpty = false;
    for (size_t i = 0; i < MAX_SAVED_FRIENDS; ++i) {
        if (!save.friends[i].valid) {
            slot = i;
            foundEmpty = true;
            break;
        }
    }
    if (!foundEmpty) {
        uint16_t minMeets = save.friends[0].meetCount;
        slot = 0;
        for (size_t i = 1; i < MAX_SAVED_FRIENDS; ++i) {
            if (save.friends[i].meetCount < minMeets) {
                minMeets = save.friends[i].meetCount;
                slot = i;
            }
        }
    } else if (save.friendCount < MAX_SAVED_FRIENDS) {
        save.friendCount++;
    }

    save.friends[slot].valid = true;
    save.friends[slot].deviceId24 = peerId24;
    save.friends[slot].dnaPacked = peerDnaPacked;
    save.friends[slot].stage = peerStage;
    save.friends[slot].meetCount = 1;
    return true;
}

void storageInit() {
#ifdef ARDUINO
    if (!prefsReady) {
        prefsReady = prefs.begin("xmbuddy", false);
    }
#endif
}

bool storageLoad(PersistentSave &outSave) {
    outSave = PersistentSave{};
#ifdef ARDUINO
    storageInit();
    if (!prefsReady) {
        return false;
    }
    const uint32_t magic = prefs.getUInt("magic", 0);
    if (magic != SAVE_MAGIC) {
        return false;
    }
    if (prefs.getBytesLength("blob") != sizeof(PersistentSave)) {
        return false;
    }
    prefs.getBytes("blob", &outSave, sizeof(PersistentSave));
    if (outSave.volumeMode > 3 || outSave.volumeMode == 2) {
        outSave.volumeMode = 0; // mute was removed from the kids' UI
    }
    // One-time recovery from accidental B-button muting so both machines restore normal sound
    if (!prefs.getBool("v2vol", false)) {
        outSave.volumeMode = 0;
        prefs.putBool("v2vol", true);
        prefs.putBytes("blob", &outSave, sizeof(PersistentSave));
    }
    if (outSave.friendCount > MAX_SAVED_FRIENDS) {
        outSave.friendCount = MAX_SAVED_FRIENDS;
    }
    lastWrittenSave = outSave;
    hasLastWritten = true;
    return outSave.adopted;
#else
    return false;
#endif
}

void storageSave(const PersistentSave &save, bool forceImmediate, uint32_t nowMs) {
#ifdef ARDUINO
    storageInit();
    if (!prefsReady) {
        return;
    }
    if (!forceImmediate && hasLastWritten && (nowMs - lastSavedMs < ROUTINE_SAVE_INTERVAL_MS)) {
        return;
    }
    if (hasLastWritten && std::memcmp(&lastWrittenSave, &save, sizeof(PersistentSave)) == 0) {
        lastSavedMs = nowMs;
        return;
    }
    prefs.putUInt("magic", SAVE_MAGIC);
    prefs.putBytes("blob", &save, sizeof(PersistentSave));
    lastWrittenSave = save;
    hasLastWritten = true;
    lastSavedMs = nowMs;
#else
    (void)save;
    (void)forceImmediate;
    (void)nowMs;
#endif
}

void storageResetAdoption(PersistentSave &save, uint32_t nowMs) {
    const uint8_t vol = save.volumeMode;
    const uint8_t fCount = save.friendCount;
    FriendRecord savedFriends[MAX_SAVED_FRIENDS];
    std::memcpy(savedFriends, save.friends, sizeof(savedFriends));

    save = PersistentSave{};
    save.adopted = false;
    save.stage = static_cast<uint8_t>(GrowthStage::Egg);
    save.volumeMode = vol;
    save.friendCount = fCount;
    std::memcpy(save.friends, savedFriends, sizeof(savedFriends));
    storageSave(save, true, nowMs);
}

uint16_t storageLoadSecretsMask() {
#ifdef ARDUINO
    storageInit();
    if (!prefsReady) {
        return 0;
    }
    // "sec" (6 secrets, one byte) is the format of earlier builds: carry those finds over.
    return static_cast<uint16_t>((prefs.getUShort("sec16", 0) | (prefs.getUChar("sec", 0) & 0x3FU)) & 0x0FFFU);
#else
    return 0;
#endif
}

void storageSaveSecretsMask(uint16_t mask) {
#ifdef ARDUINO
    storageInit();
    if (!prefsReady) {
        return;
    }
    const uint16_t clean = mask & 0x0FFFU;
    if (prefs.getUShort("sec16", 0) != clean) {
        prefs.putUShort("sec16", clean);
    }
#else
    (void)mask;
#endif
}
