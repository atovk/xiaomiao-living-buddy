#include "world_internal.h"

#include <algorithm>
#include <cmath>

#include "ui_theme.h"

namespace world {

namespace {

void moveMole(Ctx &c) {
    // Always to a different spot, so every knock visibly does something.
    const uint8_t hop = static_cast<uint8_t>(1U + nextRand(c.w) % (MOLE_SPOTS - 1U));
    c.w.moleSpot = static_cast<uint8_t>((c.w.moleSpot + hop) % MOLE_SPOTS);
    c.w.moleSpotMs = stamp(c.now);
}

void playSecretPose(Ctx &c, SecretId id, uint32_t showMs) {
    switch (id) {
    case SecretId::CoolShadesParty:
        playPose(c, BuddyPose::DancingSway, showMs);
        break;
    case SecretId::LambParade:
        playPose(c, BuddyPose::DancingSway, 3200);
        break;
    case SecretId::FireflySpell:
        playPose(c, BuddyPose::WarmGlow, 2600);
        break;
    case SecretId::PeekMaster:
        playPose(c, BuddyPose::PeekabooJump, 2400);
        break;
    case SecretId::MoleKnock:
        playPose(c, BuddyPose::CuriousTilt, 1600);
        break;
    default:
        playPose(c, BuddyPose::HappyBounce, 2400);
        break;
    }
}

} // namespace

bool startSecret(Ctx &c, SecretId id, SecretFrom from) {
    PetWorld &w = c.w;
    if (!secretValid(static_cast<uint8_t>(id))) {
        return false;
    }
    // Consoles that discover something together also tell each other about it: that is one show.
    if (w.activeSecret == id && c.now < w.secretUntilMs && c.now - w.secretStartMs < 3000U) {
        return false;
    }
    const SecretInfo &info = secretInfo(id);
    w.activeSecret = id;
    w.secretStartMs = stamp(c.now);
    w.secretUntilMs = c.now + info.showMs;
    w.hintSecret = SecretId::None;

    if (w.sleeping) {
        // The dream whale swims by without waking anybody.
        c.out.sfx = SoundEffect::None;
    } else {
        if (from != SecretFrom::Friend || !w.bandPlaying) { // in a band only the finder's console plays the jingle
            c.out.sfx = info.sfx;
            c.out.sfxPitchMul = 1.0f;
            w.tuneUntilMs = c.now + 3200U;
        }
        c.out.ledMode = LedMode::Celebrate;
        hearts(c, 2200);
        playSecretPose(c, id, info.showMs);
    }

    if (id == SecretId::FireflySpell) {
        c.save.fullness = 100;
        c.save.happiness = 100;
    } else {
        c.save.happiness = clampAdd(c.save.happiness, 18);
    }
    if (id == SecretId::GoldenApple) {
        w.giantUntilMs = w.secretUntilMs;
    } else if (id == SecretId::MoleKnock) {
        moveMole(c);
    } else if (id == SecretId::FriendFireworks) {
        w.lastFireworksMs = stamp(c.now);
    }

    if (from == SecretFrom::Child) {
        c.out.txPeerAction = PeerAction::SecretSpell; // everybody nearby sees the show too
        c.out.txPeerParam = static_cast<uint8_t>(id);
        c.out.txPeerTargetId = 0;
    }

    if ((w.secretsMask & secretBit(id)) == 0U) {
        w.secretsMask = static_cast<uint16_t>(w.secretsMask | secretBit(id));
        c.out.secretsDirty = true;
        w.cardSecret = id;
        w.cardStartMs = w.sleeping ? 0U : stamp(c.now);
        awardStars(c, 5);
    } else if (from != SecretFrom::Replay) {
        awardCareStars(c, 1);
    }
    return true;
}

void stepSecrets(Ctx &c) {
    PetWorld &w = c.w;
    if (w.activeSecret != SecretId::None && c.now >= w.secretUntilMs) {
        w.activeSecret = SecretId::None;
    }
    if (w.cardSecret != SecretId::None) {
        if (w.cardStartMs == 0) {
            if (!w.sleeping) {
                w.cardStartMs = stamp(c.now); // found while dreaming: shown after waking up
            }
        } else if (c.now - w.cardStartMs >= STICKER_CARD_MS) {
            w.cardSecret = SecretId::None;
        }
    }
    w.snowDrift = std::fmod(w.snowDrift + w.lean * 1.8f * c.dt, 160.0f);
    if (secretShowing(w, SecretId::MoleKnock, c.now) && c.now - w.moleSpotMs > 2200U) {
        moveMole(c);
    }
}

namespace {

// Keep shaking, keep snowing.
void shakeTheGlobe(Ctx &c) {
    c.w.secretUntilMs = c.now + secretInfo(SecretId::SnowGlobe).showMs;
    playPose(c, BuddyPose::DizzyStars, 900);
    say(c, SoundEffect::MaracaShake);
}

// "Knock knock": the third one brings out the mole, and then it is whack-a-mole.
bool knockKnock(Ctx &c, uint32_t windowMs) {
    PetWorld &w = c.w;
    const bool again = w.lastKnockMs != 0 && c.now - w.lastKnockMs <= windowMs;
    w.lastKnockMs = stamp(c.now);
    w.knockStreak = again ? static_cast<uint8_t>(w.knockStreak + 1U) : 1U;
    if (secretShowing(w, SecretId::MoleKnock, c.now)) {
        moveMole(c);
        w.secretUntilMs = std::max(w.secretUntilMs, c.now + 4500U);
        playPose(c, BuddyPose::CuriousTilt, 700);
        say(c, SoundEffect::PetPeekabooPop);
        return true;
    }
    if (w.knockStreak < 3U) {
        return false;
    }
    w.knockStreak = 0;
    w.partyCodeStep = 0;
    return startSecret(c, SecretId::MoleKnock, SecretFrom::Child);
}

} // namespace

bool detectButtonSecrets(Ctx &c) {
    PetWorld &w = c.w;
    if (c.btn.upPressed) {
        w.rattleStreak = 0;
        return knockKnock(c, 900U);
    }
    const uint8_t pad = c.btn.leftPressed ? PAD_LEFT : c.btn.rightPressed ? PAD_RIGHT : PAD_NONE;
    if (pad == PAD_NONE) {
        if (c.anyPress) {
            w.rattleStreak = 0;
        }
        return false;
    }
    const bool again = w.rattleStreak > 0 && pad != w.lastRattlePad && c.now - w.lastRattleMs <= 700U;
    w.rattleStreak = again ? static_cast<uint8_t>(w.rattleStreak + 1U) : 1U;
    w.lastRattlePad = pad;
    w.lastRattleMs = c.now;
    if (secretShowing(w, SecretId::SnowGlobe, c.now) && w.rattleStreak >= 3U) {
        shakeTheGlobe(c);
        return true;
    }
    if (w.rattleStreak < 6U) {
        return false;
    }
    w.rattleStreak = 0;
    return startSecret(c, SecretId::SnowGlobe, SecretFrom::Child);
}

bool detectBodySecrets(Ctx &c) {
    PetWorld &w = c.w;
    if (c.sens.strongShake) {
        const bool again = w.lastShakeMs != 0 && c.now - w.lastShakeMs <= 3500U;
        w.lastShakeMs = stamp(c.now);
        w.knockStreak = 0;
        w.shakeStreak = again ? static_cast<uint8_t>(w.shakeStreak + 1U) : 1U;
        if (secretShowing(w, SecretId::SnowGlobe, c.now)) {
            shakeTheGlobe(c);
            return true;
        }
        if (w.shakeStreak >= 2U) {
            w.shakeStreak = 0;
            return startSecret(c, SecretId::SnowGlobe, SecretFrom::Child);
        }
        return false;
    }
    return c.knock && knockKnock(c, 1600U);
}

void noteForMelody(Ctx &c, uint8_t pad) {
    PetWorld &w = c.w;
    constexpr uint8_t kCap = sizeof(w.melodyBuf);
    if (w.melodyLen > 0 && c.now - w.lastMelodyNoteMs > 5000U) {
        w.melodyLen = 0;
    }
    w.lastMelodyNoteMs = c.now;
    if (w.melodyLen == kCap) {
        std::copy(w.melodyBuf + 1, w.melodyBuf + kCap, w.melodyBuf);
        w.melodyLen--;
    }
    w.melodyBuf[w.melodyLen++] = pad;

    w.melody = matchSecretMelody(w.melodyBuf, w.melodyLen);
    if (w.melody.complete != SecretId::None) {
        const SecretId found = w.melody.complete;
        w.melodyLen = 0;
        w.melody = MelodyMatch{};
        startSecret(c, found, SecretFrom::Child);
    }
}

bool stepPartyCode(Ctx &c) {
    PetWorld &w = c.w;
    const SecretInfo &code = secretInfo(SecretId::CoolShadesParty);
    if (w.partyCodeStep > 0 && c.now - w.lastPartyCodeMs > 3000U) {
        w.partyCodeStep = 0;
    }
    const uint8_t pad = c.btn.upPressed      ? PAD_UP
                        : c.btn.leftPressed  ? PAD_LEFT
                        : c.btn.rightPressed ? PAD_RIGHT
                                             : PAD_NONE;
    if (pad == PAD_NONE) {
        if (c.anyPress) {
            w.partyCodeStep = 0;
        }
        return false;
    }
    w.lastPartyCodeMs = c.now;
    if (pad == code.seq[w.partyCodeStep]) {
        w.partyCodeStep++;
    } else if (pad == PAD_UP) {
        w.partyCodeStep = (w.partyCodeStep == 2U) ? 2U : 1U; // patting three times still counts as UP UP
    } else {
        w.partyCodeStep = 0;
    }
    if (w.partyCodeStep < code.seqLen) {
        return false;
    }
    w.partyCodeStep = 0;
    w.rattleStreak = 0;
    return startSecret(c, SecretId::CoolShadesParty, SecretFrom::Child);
}

// Left alone for a while, the Buddy day-dreams about a secret that is still to be found.
void stepHints(Ctx &c, bool idleAtHome) {
    PetWorld &w = c.w;
    const bool quiet = idleAtHome && c.now - w.lastActivityMs >= 10000U;
    if (w.hintSecret != SecretId::None) {
        if (!quiet || c.now >= w.hintUntilMs) {
            w.hintSecret = SecretId::None;
        }
        return;
    }
    if (!quiet || (w.hintStartMs != 0 && c.now - w.hintStartMs < 16000U)) {
        return;
    }
    const SecretId next = nextSecretToHint(w.secretsMask, w.lastHintSecret, coPlayActive(w));
    if (next == SecretId::None) {
        return;
    }
    w.hintSecret = next;
    w.lastHintSecret = next;
    w.hintStartMs = stamp(c.now);
    w.hintUntilMs = c.now + 5000U;
}

} // namespace world
