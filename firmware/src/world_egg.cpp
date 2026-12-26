#include "ui_theme.h"
#include "world_internal.h"

namespace world {

// Tap A, rock or shake the console five times and the egg hatches into a pet mixed from real
// hardware noise plus the timing of the child's own taps.
void stepEgg(Ctx &c) {
    PetWorld &w = c.w;
    constexpr uint8_t kTapsToHatch = 5;
    w.pose = BuddyPose::EggRock;
    c.out.ledMode = LedMode::Heartbeat;

    // Audible heartbeat only right after a touch: an egg left on the desk stays silent.
    if (c.now - w.lastActivityMs <= 5000U && c.now - w.lastEggBeatMs >= 1600U) {
        w.lastEggBeatMs = c.now;
        c.out.sfx = SoundEffect::EggHeartbeat;
    }

    bool touched = c.btn.aPressed || c.btn.upPressed;
    if (!touched && (c.sens.strongShake || c.knock || c.sens.gentleRocking) && c.now - w.lastEggShakeMs > 550U) {
        touched = true;
        w.lastEggShakeMs = c.now;
    }
    if (!touched) {
        return;
    }
    w.eggTaps++;
    w.lastEggTapMs = stamp(c.now);
    w.eggJitterAcc = (w.eggJitterAcc * 131U) ^ (c.now * 1009U) ^ c.hwTrng ^ c.sens.raw.lightAdc;
    if (w.eggTaps < kTapsToHatch) {
        c.out.sfx = SoundEffect::EggCrackTap;
        c.out.sfxPitchMul = 0.92f + 0.07f * static_cast<float>(w.eggTaps);
        return;
    }

    HardwareEntropy ent{};
    ent.efuseMac = c.efuseMac;
    ent.trng = c.hwTrng;
    ent.lightAdc = c.sens.raw.lightAdc;
    ent.tempAdc = c.sens.raw.tempAdc;
    ent.imuX = c.sens.raw.accX;
    ent.imuY = c.sens.raw.accY;
    ent.imuZ = c.sens.raw.accZ;
    ent.humanTimingJitterUs = w.eggJitterAcc ^ (c.now << 7);

    c.save.dna = generateBuddyDna(mixHardwareEntropy(ent));
    c.save.adopted = true;
    c.save.stage = static_cast<uint8_t>(GrowthStage::Baby);
    c.save.fullness = 75;
    c.save.happiness = 88;
    c.save.stars = 1;

    w.mode = WorldMode::MainStage;
    w.modeChangedMs = 0; // the shell burst is the transition
    w.sleeping = false;
    w.lastActivityMs = c.now;
    w.hatchedMs = stamp(c.now);
    w.nextAnticMs = c.now + 9000U;
    hearts(c, 2600);
    playPose(c, BuddyPose::EvolvingHalo, 2400);
    c.out.sfx = SoundEffect::HatchBloom;
    c.out.sfxPitchMul = voicePitchMultiplier(c.save.dna, GrowthStage::Baby);
    c.out.ledMode = LedMode::Celebrate;
    c.out.saveDirty = true;
    c.out.saveImmediate = true;
}

} // namespace world
