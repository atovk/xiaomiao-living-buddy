#pragma once

#include <cstdint>

#include "buddy_dna.h"
#include "pet_world.h"
#include "sensors.h"
#include "ui_theme.h"

class Adafruit_GFX;

// Everything a scene may look at for one frame. Scenes only read; all state lives in PetWorld.
struct Frame {
    Adafruit_GFX &g;
    const PetWorld &w;
    const PersistentSave &save;
    const SensorSnapshot &sens;
    bool radar;         // somebody is around, but not close enough to play
    uint8_t closePeers;
    uint32_t now;
    uint32_t sync;      // clock shared with the consoles nearby
    uint16_t ink;       // this Buddy's own colour

    bool showing(SecretId id) const { return secretShowing(w, id, now); }
    // With friends around everybody moves on the shared clock, so the dance is in step.
    uint32_t dance() const { return w.hasLiveBlePeer ? sync : now; }
};

// ---- Scenes ----
void drawEggScene(const Frame &f);
void drawHomeScene(const Frame &f);
void drawFeedScene(const Frame &f);
void drawMusicScene(const Frame &f);
void drawMeScene(const Frame &f);
void drawResetScene(const Frame &f);

// ---- Shared pieces ----
struct BuddyLook;
BuddyLook myLook(const Frame &f); // this Buddy with its current pose, party gear and clock
void drawEggShell(Adafruit_GFX &g, int cx, int footY, int halfW, int halfH, float leanRad, uint8_t cracks, uint16_t col);

void drawStatusBar(const Frame &f);
void drawDock(const Frame &f);
void drawSocialHold(const Frame &f);
void drawScreenWipe(const Frame &f);
void drawGround(const Frame &f, int y);
void drawRisingHearts(const Frame &f, int cx, int topY, int spread);

// ---- Secrets (scene_secrets.cpp) ----
void drawSecretBehind(const Frame &f, int cx, int cy); // behind the Buddy standing around (cx, cy)
void drawSecretFront(const Frame &f);
void drawStickerCard(const Frame &f);
// Wordless "this is how you do it" pictogram, 12 px high.
int secretHintWidth(SecretId id);
void drawSecretHint(Adafruit_GFX &g, SecretId id, int x, int y, uint32_t clockMs, uint16_t ink,
                    const SensorSnapshot &sens); // shows shaking and knocking only where it can be felt
