#include <Arduino.h>
#include <cstring>
#include <esp_system.h>

#include "ble_proximity.h"
#include "buddy_dna.h"
#include "hardware.h"
#include "pet_world.h"
#include "sensors.h"
#include "sound_synth.h"

namespace {

PersistentSave gSave{};
PetWorld gWorld{};
PeerTracker gPeerTracker{};
SensorSnapshot gLastSensors{};
uint64_t gEfuseMac = 0;
uint32_t gLocalId24 = 0;
uint32_t gLastFrameMs = 0;
char gSerialCmd[32] = {};
uint8_t gSerialLen = 0;
ButtonInput gInjectedButtons{};
bool gHasInjectedButtons = false;

void printSerialStatus() {
    const NearbyPeer *cp = peerTrackerPrimaryCoPlay(gPeerTracker);
    const uint32_t syncPh = peerTrackerSyncedClockMs(gPeerTracker, millis()) % SYNC_SUPER_PERIOD_MS;
    Serial.printf(
        "[status] id=%06X adopted=%d species=%u pal=%u tim=%u stage=%u stars=%u full=%u happy=%u "
        "vol=%u social=%d buzz=%u mode=%u pose=%u peerPose=%u peerId=%06X peerRssi=%d gift=%d "
        "sec=%04X activeSec=%u syncPh=%lu friends=%u closePeers=%u frameUs=%lu "
        "imu=%d mic=%d light=%u%% temp=%.1f heap=%u late=%u band=%u.%u song=%u at=%ld%s peers=",
        static_cast<unsigned>(gLocalId24),
        gSave.adopted ? 1 : 0,
        static_cast<unsigned>(gSave.dna.species),
        static_cast<unsigned>(gSave.dna.paletteIdx),
        static_cast<unsigned>(buddyChordTimbre(gSave.dna)),
        static_cast<unsigned>(gSave.stage),
        static_cast<unsigned>(gSave.stars),
        static_cast<unsigned>(gSave.fullness),
        static_cast<unsigned>(gSave.happiness),
        static_cast<unsigned>(gSave.volumeMode),
        gWorld.socialJoined ? 1 : 0,
        static_cast<unsigned>(gWorld.ambientBuzzLevel),
        static_cast<unsigned>(gWorld.mode),
        static_cast<unsigned>(gWorld.pose),
        static_cast<unsigned>(gWorld.peerPose),
        cp ? static_cast<unsigned>(cp->deviceId24) : 0U,
        cp ? static_cast<int>(cp->rssiSmooth) : 0,
        gWorld.flyingGift.active ? (gWorld.flyingGift.incoming ? 2 : 1) : 0,
        static_cast<unsigned>(gWorld.secretsMask),
        static_cast<unsigned>(gWorld.activeSecret),
        static_cast<unsigned long>(syncPh),
        static_cast<unsigned>(gSave.friendCount),
        static_cast<unsigned>(peerTrackerCloseCount(gPeerTracker)),
        static_cast<unsigned long>(hardwareLastFrameUs()),
        gLastSensors.imuOnline ? 1 : 0,
        gLastSensors.micOnline ? 1 : 0,
        static_cast<unsigned>(gLastSensors.ambientLightPct),
        static_cast<double>(gLastSensors.tempCelsius),
        static_cast<unsigned>(ESP.getFreeHeap()),
        static_cast<unsigned>(soundLateChunks()),
        static_cast<unsigned>(gWorld.bandSize), // how many, and which of them I am
        static_cast<unsigned>(gWorld.bandRank),
        static_cast<unsigned>(gWorld.songIdx),
        static_cast<long>(gWorld.mode == WorldMode::GameMusicEcho ? songClockMs(gWorld, millis()) : -1), // ms of the song
        gWorld.bandPlaying ? "+" : "");
    // Everyone in range, joined (+) or not (-), with the signal strength.
    for (const NearbyPeer &p : gPeerTracker.peers) {
        if (p.active) {
            Serial.printf("%06X%c%d ", static_cast<unsigned>(p.deviceId24), p.closeCoPlay ? '+' : '-',
                          -static_cast<int>(p.rssiSmooth));
        }
    }
    Serial.println();
}

void pollDiagnosticSerial() {
    while (Serial.available()) {
        const char c = static_cast<char>(Serial.read());
        if (c == '\n' || c == '\r') {
            if (gSerialLen > 0) {
                gSerialCmd[gSerialLen] = '\0';
                if (std::strcmp(gSerialCmd, "status") == 0) {
                    printSerialStatus();
                } else if (std::strcmp(gSerialCmd, "coo") == 0) {
                    soundPlay(SoundEffect::PetHappyCoo,
                              voicePitchMultiplier(gSave.dna, static_cast<GrowthStage>(gSave.stage)));
                    Serial.println("[sound] played PetHappyCoo");
                } else if (std::strcmp(gSerialCmd, "tap_a") == 0) {
                    gInjectedButtons.a = true;
                    gInjectedButtons.aPressed = true;
                    gHasInjectedButtons = true;
                } else if (std::strcmp(gSerialCmd, "tap_b") == 0) {
                    gInjectedButtons.b = true;
                    gInjectedButtons.bPressed = true;
                    gHasInjectedButtons = true;
                } else if (std::strcmp(gSerialCmd, "tap_up") == 0 ||
                           std::strcmp(gSerialCmd, "wave") == 0) {
                    gInjectedButtons.up = true;
                    gInjectedButtons.upPressed = true;
                    gHasInjectedButtons = true;
                } else if (std::strcmp(gSerialCmd, "tap_down") == 0) {
                    gInjectedButtons.down = true;
                    gInjectedButtons.downPressed = true;
                    gHasInjectedButtons = true;
                } else if (std::strcmp(gSerialCmd, "tap_left") == 0) {
                    gInjectedButtons.left = true;
                    gInjectedButtons.leftPressed = true;
                    gHasInjectedButtons = true;
                } else if (std::strcmp(gSerialCmd, "tap_right") == 0) {
                    gInjectedButtons.right = true;
                    gInjectedButtons.rightPressed = true;
                    gHasInjectedButtons = true;
                } else if (std::strcmp(gSerialCmd, "gift") == 0) {
                    gWorld.mode = WorldMode::MainStage;
                    gWorld.dockIdx = DOCK_FRIENDS;
                    gInjectedButtons.a = true;
                    gInjectedButtons.aPressed = true;
                    gHasInjectedButtons = true;
                } else if (std::strcmp(gSerialCmd, "duet") == 0) {
                    gWorld.mode = WorldMode::MainStage;
                    gWorld.dockIdx = DOCK_MUSIC;
                    gInjectedButtons.a = true;
                    gInjectedButtons.aPressed = true;
                    gHasInjectedButtons = true;
                }
                gSerialLen = 0;
            }
        } else if (gSerialLen + 1 < sizeof(gSerialCmd)) {
            gSerialCmd[gSerialLen++] = c;
        } else {
            gSerialLen = 0;
        }
    }
}

} // namespace

void setup() {
    Serial.begin(115200);
    delay(80);

    gEfuseMac = ESP.getEfuseMac();
    gLocalId24 = deriveDeviceId24(gEfuseMac);

    storageInit();
    const bool hadSave = storageLoad(gSave);

    hardwareInit();
    // Initialize onboard sensors BEFORE BLE starts so GPIO26 ADC2 mic auto-probe runs cleanly
    sensorsInit();
    gLastSensors = sensorsPoll(millis());

    soundInit();
    soundSetVolumeMode(gSave.volumeMode);
    soundSetTimbre(buddyChordTimbre(gSave.dna));

    peerTrackerInit(gPeerTracker, gLocalId24);
    bleProximityInit(gLocalId24);

    gWorld.selfId = gLocalId24;
    petWorldInit(gWorld, gSave, esp_random(), millis());
    gWorld.secretsMask = storageLoadSecretsMask();

    if (hadSave) {
        soundPlay(SoundEffect::PetHappyCoo,
                  voicePitchMultiplier(gSave.dna, static_cast<GrowthStage>(gSave.stage)));
    } else {
        soundPlay(SoundEffect::EggHeartbeat, 1.0f);
    }

    Serial.println("[boot] Xiaomiao Living Buddy v2 booted");
    printSerialStatus();
}

void loop() {
    const uint32_t nowMs = millis();
    // 1000Hz button edge latching + instant event-driven frame wakeup on button press
    hardwarePollButtons(nowMs);
    sensorsTickLedPwm(micros());
    pollDiagnosticSerial();
    // Asleep there is little to draw: ten pictures a second, and the processor rests in between.
    const bool resting = gWorld.sleeping && gWorld.activeSecret == SecretId::None;
    if (!hardwareHasPendingPress() && !gHasInjectedButtons && (nowMs - gLastFrameMs < (resting ? 100U : 20U))) {
        if (resting) {
            delay(1);
        } else {
            delayMicroseconds(500);
        }
        return;
    }
    gLastFrameMs = nowMs;

    ButtonInput buttons = hardwareReadButtons(nowMs);
    if (gHasInjectedButtons) {
        buttons.up |= gInjectedButtons.up;
        buttons.down |= gInjectedButtons.down;
        buttons.left |= gInjectedButtons.left;
        buttons.right |= gInjectedButtons.right;
        buttons.a |= gInjectedButtons.a;
        buttons.b |= gInjectedButtons.b;
        buttons.upPressed |= gInjectedButtons.upPressed;
        buttons.downPressed |= gInjectedButtons.downPressed;
        buttons.leftPressed |= gInjectedButtons.leftPressed;
        buttons.rightPressed |= gInjectedButtons.rightPressed;
        buttons.aPressed |= gInjectedButtons.aPressed;
        buttons.bPressed |= gInjectedButtons.bPressed;
        gInjectedButtons = ButtonInput{};
        gHasInjectedButtons = false;
    }
    gLastSensors = sensorsPoll(nowMs, soundQuiet(nowMs));

    gPeerTracker.band = gWorld.band;
    IncomingPeerEvent peerEvents[8]{};
    size_t peerEventCount = 0;
    bleProximitySync(
        gPeerTracker,
        gSave,
        static_cast<uint8_t>(gWorld.pose),
        gWorld.sleeping,
        nowMs,
        peerEvents,
        8,
        peerEventCount,
        gWorld.socialJoined);

    for (size_t i = 0; i < peerEventCount; ++i) {
        Serial.printf(
            "[ble-rx] from=%06X joined=%d valid=%d act=%u param=%u\n",
            static_cast<unsigned>(peerEvents[i].fromDeviceId24),
            peerEvents[i].newlyJoinedCoPlay ? 1 : 0,
            peerEvents[i].valid ? 1 : 0,
            static_cast<unsigned>(peerEvents[i].action),
            static_cast<unsigned>(peerEvents[i].param));
    }
    NearbyPeer closePeers[MAX_NEARBY_PEERS]{};
    const size_t closePeerCount = peerTrackerGetClosePeers(gPeerTracker, closePeers);
    const bool radarNearby = peerTrackerAnyRadarNearby(gPeerTracker);
    const AmbientCommotion commotion = peerTrackerGetCommotion(gPeerTracker);

    const uint32_t syncedClockMs = peerTrackerSyncedClockMs(gPeerTracker, nowMs);
    PetWorldOutput worldOut{};
    petWorldStep(
        gWorld,
        gSave,
        buttons,
        gLastSensors,
        closePeers,
        closePeerCount,
        radarNearby,
        peerEvents,
        peerEventCount,
        gEfuseMac,
        esp_random(),
        nowMs,
        syncedClockMs,
        worldOut,
        commotion);

    if (worldOut.volumeChanged) {
        soundSetVolumeMode(gSave.volumeMode);
    }
    soundSetTimbre(buddyChordTimbre(gSave.dna));
    if (worldOut.sfx != SoundEffect::None) {
        soundPlay(worldOut.sfx, worldOut.sfxPitchMul);
    }
    if (worldOut.friendSfx != SoundEffect::None) {
        soundPlayFriend(worldOut.friendSfx, worldOut.friendPitchMul, worldOut.friendTimbre);
    }
    for (uint8_t i = 0; i < worldOut.toneCount; ++i) {
        soundPlayTone(worldOut.tones[i], nowMs);
    }
    if (worldOut.txPeerAction != PeerAction::None) {
        Serial.printf(
            "[ble-tx] act=%u param=%u target=%06X\n",
            static_cast<unsigned>(worldOut.txPeerAction),
            static_cast<unsigned>(worldOut.txPeerParam),
            static_cast<unsigned>(worldOut.txPeerTargetId));
        peerTrackerQueueAction(
            gPeerTracker,
            worldOut.txPeerAction,
            worldOut.txPeerParam,
            worldOut.txPeerTargetId,
            nowMs);
    }
    sensorsSetLedMode(worldOut.ledMode, worldOut.ledClockMs);

    if (worldOut.secretsDirty) {
        storageSaveSecretsMask(gWorld.secretsMask);
        worldOut.saveImmediate = true; // the sticker and its stars belong together
    }
    if (worldOut.saveDirty || worldOut.saveImmediate) {
        storageSave(gSave, worldOut.saveImmediate, nowMs);
    }

    hardwareRenderAndPresent(
        gWorld,
        gSave,
        gLastSensors,
        radarNearby,
        peerTrackerCloseCount(gPeerTracker),
        nowMs,
        syncedClockMs);
    sensorsTickLedPwm(micros());
}
