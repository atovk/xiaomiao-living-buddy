#include "world_internal.h"

#include <algorithm>
#include <iterator>
#include <cmath>

#include "ui_theme.h"

namespace world {

namespace {

constexpr float SPAWN_Y = 22.0f;
constexpr float MISSED_Y = 97.0f;
constexpr uint32_t JUMP_MS = 450;
constexpr uint32_t CELEBRATE_MS = 1600;
constexpr float LANES[] = {30.0f, 55.0f, 80.0f, 105.0f, 130.0f};
constexpr uint8_t LANE_COUNT = 5;

// "Three circles", then "circle, triangle, circle...", then "circle, circle, triangle...":
// counting first, patterns once that is easy.
void planOrder(Ctx &c) {
    PetWorld &w = c.w;
    const bool grownUp = c.save.stage >= static_cast<uint8_t>(GrowthStage::Child);
    const uint8_t maxCount = grownUp ? MAX_ORDER_LEN : 3U;
    const uint8_t a = static_cast<uint8_t>(nextRand(w) % 3U);
    const uint8_t b = static_cast<uint8_t>((a + 1U + nextRand(w) % 2U) % 3U);
    uint8_t period = 0; // 0 = all the same
    if (grownUp && w.ordersDone >= 3U && (nextRand(w) & 1U)) {
        period = 3;
    } else if (grownUp && w.ordersDone >= 1U && (nextRand(w) % 3U) != 0U) {
        period = 2;
    }
    const uint8_t minCount = (period == 0) ? 1U : static_cast<uint8_t>(period + 1U);
    w.targetBerryCount = static_cast<uint8_t>(minCount + nextRand(w) % (maxCount - minCount + 1U));
    for (uint8_t i = 0; i < MAX_ORDER_LEN; ++i) {
        w.order[i] = (period != 0 && (i % period) == period - 1U) ? b : a;
    }
    w.fedBerryCount = 0;
    w.targetBerryColor = w.order[0];
    w.feedCelebrateUntilMs = 0;
}

float freeLane(PetWorld &w, const FallingBerry *self) {
    uint8_t lane = static_cast<uint8_t>(nextRand(w) % LANE_COUNT);
    for (uint8_t tries = 0; tries < LANE_COUNT; ++tries, lane = static_cast<uint8_t>((lane + 1U) % LANE_COUNT)) {
        const bool taken = std::any_of(std::begin(w.berries), std::end(w.berries), [&](const FallingBerry &b) {
            return &b != self && b.active && std::fabs(b.x - LANES[lane]) < 12.0f;
        });
        if (!taken) {
            break;
        }
    }
    return LANES[lane];
}

// The shape the Buddy is waiting for is always on its way, so nobody has to wait for luck.
void dropBerry(PetWorld &w, FallingBerry &fb, float y) {
    const bool neededAlready =
        std::any_of(std::begin(w.berries), std::end(w.berries), [&](const FallingBerry &b) {
            return &b != &fb && b.active && b.bounceUntilMs == 0 && b.colorIdx == w.targetBerryColor;
        });
    fb.active = true;
    fb.x = freeLane(w, &fb);
    fb.y = y;
    fb.vx = 0.0f;
    fb.vy = 0.0f;
    fb.bounceUntilMs = 0;
    fb.colorIdx = neededAlready ? static_cast<uint8_t>(nextRand(w) % 3U) : w.targetBerryColor;
}

void startOrder(Ctx &c) {
    PetWorld &w = c.w;
    planOrder(c);
    for (FallingBerry &b : w.berries) {
        b.active = false;
    }
    for (uint8_t i = 0; i < BERRY_COUNT; ++i) {
        dropBerry(w, w.berries[i], SPAWN_Y + static_cast<float>(BERRY_COUNT - 1U - i) * 15.0f);
    }
    // Two orders served: something golden may come down. Until it is caught it keeps coming back.
    const bool known = (w.secretsMask & secretBit(SecretId::GoldenApple)) != 0U;
    if (w.ordersDone >= 2U && (!known || nextRand(w) % 6U == 0U)) {
        w.golden = FallingBerry{};
        w.golden.active = true;
        w.golden.x = freeLane(w, &w.golden);
        w.golden.y = SPAWN_Y;
    }
}

SoundEffect munchSound(uint8_t count) { // rises with every bite: counting you can hear
    static const SoundEffect kSteps[MAX_ORDER_LEN] = {
        SoundEffect::PetMunchStep1, SoundEffect::PetMunchStep2, SoundEffect::PetMunchStep3,
        SoundEffect::PetMunchStep4, SoundEffect::PetMunchStep5,
    };
    return kSteps[std::clamp<int>(count - 1, 0, MAX_ORDER_LEN - 1)];
}

void eat(Ctx &c, FallingBerry &fb) {
    PetWorld &w = c.w;
    w.fedBerryCount++;
    w.feedCaughtMs = stamp(c.now);
    w.feedCaughtX = fb.x;
    fb.active = false;
    c.save.fullness = clampAdd(c.save.fullness, 12);
    c.save.happiness = clampAdd(c.save.happiness, 6);
    c.out.saveDirty = true;
    playPose(c, BuddyPose::ChewingPuff, 420);
    say(c, munchSound(w.fedBerryCount));
    if (w.fedBerryCount >= w.targetBerryCount) {
        w.ordersDone = static_cast<uint8_t>(std::min(w.ordersDone + 1, 250));
        w.feedCelebrateUntilMs = c.now + CELEBRATE_MS;
        hearts(c, CELEBRATE_MS);
        say(c, SoundEffect::PetBellyFull);
        awardStars(c, 3);
        return;
    }
    w.targetBerryColor = w.order[w.fedBerryCount];
    dropBerry(w, fb, SPAWN_Y); // sees to it that the next shape, which may be a new one, is coming
}

// Wrong shape: it bops off the head and rolls away. Funny, never a punishment.
void bounceOff(Ctx &c, FallingBerry &fb) {
    fb.vx = (fb.x >= c.w.buddyX) ? 2.4f : -2.4f;
    fb.vy = -2.8f;
    fb.bounceUntilMs = c.now + 620U;
    playPose(c, BuddyPose::CuriousTilt, 380);
    say(c, SoundEffect::PetCuriousTilt);
}

} // namespace

void enterFeed(Ctx &c) {
    c.w.ordersDone = 0;
    c.w.golden = FallingBerry{};
    c.w.feedJumpMs = 0;
    c.w.feedCaughtMs = 0;
    startOrder(c);
    changeMode(c, WorldMode::GameFeedCount, dockIconX(DOCK_FEED));
}

void stepFeed(Ctx &c) {
    PetWorld &w = c.w;
    if (c.btn.bPressed) {
        goHome(c);
        say(c, SoundEffect::UiCancel);
        return;
    }
    if (w.feedCelebrateUntilMs != 0) {
        w.pose = (c.now < w.poseUntilMs && w.timedPose == BuddyPose::EvolvingHalo) ? w.timedPose
                                                                                  : BuddyPose::BellyPat;
        c.out.ledMode = LedMode::Celebrate;
        if (c.now >= w.feedCelebrateUntilMs) {
            startOrder(c);
        }
        return;
    }

    if (c.btn.left) {
        w.buddyX -= 4.0f * c.dt;
    } else if (c.btn.right) {
        w.buddyX += 4.0f * c.dt;
    } else if (std::fabs(c.sens.rollDeg) > 6.0f) {
        w.buddyX += std::clamp(c.sens.rollDeg * 0.15f, -4.0f, 4.0f) * c.dt;
    }
    w.buddyX = std::clamp(w.buddyX, 24.0f, 136.0f);

    if (c.btn.aPressed) {
        w.feedJumpMs = stamp(c.now);
        playPose(c, BuddyPose::EatingOpen, 300);
    }
    const bool jumping = w.feedJumpMs != 0 && c.now - w.feedJumpMs < JUMP_MS;
    const bool giant = c.now < w.giantUntilMs;
    const float topY = (jumping || giant) ? 54.0f : 64.0f;
    const float bottomY = (jumping || giant) ? 92.0f : 88.0f;
    const float reach = giant ? 40.0f : jumping ? 30.0f : 18.0f;
    const auto caught = [&](const FallingBerry &b) {
        return b.y >= topY && b.y <= bottomY && std::fabs(b.x - w.buddyX) <= reach;
    };

    const float speed = 1.15f + 0.08f * static_cast<float>(std::min<uint8_t>(w.ordersDone, 5));
    for (FallingBerry &fb : w.berries) {
        if (!fb.active) {
            continue;
        }
        if (fb.bounceUntilMs != 0) {
            fb.x += fb.vx * c.dt;
            fb.y += fb.vy * c.dt;
            fb.vy += 0.32f * c.dt;
            if (c.now >= fb.bounceUntilMs) {
                dropBerry(w, fb, SPAWN_Y);
            }
            continue;
        }
        fb.y += speed * c.dt;
        if (caught(fb)) {
            if (fb.colorIdx == w.targetBerryColor || giant) { // a giant swallows whatever comes
                eat(c, fb);
                if (w.feedCelebrateUntilMs != 0) {
                    return;
                }
            } else {
                bounceOff(c, fb);
            }
        } else if (fb.y > MISSED_Y) {
            dropBerry(w, fb, SPAWN_Y);
        }
    }

    if (w.golden.active) {
        FallingBerry &g = w.golden;
        g.y += 0.95f * c.dt;
        g.x = std::clamp(g.x + std::sin(g.y * 0.16f) * 1.1f * c.dt, 24.0f, 136.0f);
        if (caught(g)) {
            g.active = false;
            w.feedCaughtMs = stamp(c.now);
            w.feedCaughtX = g.x;
            startSecret(c, SecretId::GoldenApple, SecretFrom::Child);
        } else if (g.y > MISSED_Y) {
            g.active = false;
        }
    }

    w.pose = (c.now < w.poseUntilMs) ? w.timedPose : BuddyPose::EatingOpen;
}

} // namespace world
