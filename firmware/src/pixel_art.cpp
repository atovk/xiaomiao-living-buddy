#include "pixel_art.h"

#include <Adafruit_GFX.h>

#include "buddy_sprites.h"
#include "scenes.h"

void renderBuddyWorld(
    Adafruit_GFX &canvas,
    const PetWorld &world,
    const PersistentSave &save,
    const SensorSnapshot &sensors,
    bool radarNearby,
    uint8_t closePeerCount,
    uint32_t nowMs,
    uint32_t syncedClockMs) {
    canvas.fillScreen(INK_BG);
    const Frame f{canvas, world,         save,  sensors,       radarNearby,
                  closePeerCount, nowMs, syncedClockMs, buddyInk(save.dna)};
    if (world.mode == WorldMode::HatchingEgg || !save.adopted) {
        drawEggScene(f);
        return;
    }
    switch (world.mode) {
    case WorldMode::GameFeedCount:
        drawFeedScene(f);
        break;
    case WorldMode::GameMusicEcho:
        drawMusicScene(f);
        break;
    case WorldMode::AlbumCard:
        drawMeScene(f);
        break;
    case WorldMode::ResetConfirm:
        drawResetScene(f);
        break;
    default:
        drawHomeScene(f);
        break;
    }
    if (world.socialHoldPct > 0 && world.mode != WorldMode::MainStage) {
        drawSocialHold(f);
    }
    drawScreenWipe(f);
}
