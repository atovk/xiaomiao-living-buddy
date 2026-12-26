#pragma once

#include <cstdint>

constexpr uint8_t PIN_I2C_SCL = 15;
constexpr uint8_t PIN_I2C_SDA = 21;
constexpr uint8_t I2C_ADDR_IMU = 0x68;
constexpr uint8_t I2C_ADDR_GD32_LED = 0x40;
constexpr uint8_t GD32_REG_LED1 = 0xA0;
constexpr uint8_t GD32_REG_LED2 = 0xA1;

constexpr uint8_t PIN_ADC_LIGHT = 36;
constexpr uint8_t PIN_ADC_TEMP = 39;
constexpr uint8_t PIN_ADC_EXT_MIC = 26;

enum class LedMode : uint8_t {
    Off = 0,
    Heartbeat = 1,
    FireflyPeer = 2,
    MusicBeat = 3,
    Celebrate = 4,
    RadarSearching = 5,
    PeerNewlyJoined = 6
};

// Coordinates follow factory Xiaomiao PCB IMU orientation (raw16 >> 4, 1g ~= 1024):
//   z < -650 : screen facing up (normal play)
//   z > +650 : screen flipped face-down
//   y > +350 : tilted left
//   y < -350 : tilted right
//   x > +600 : tilted up
struct RawSensorSample {
    bool imuOk = false;
    int16_t accX = 0;
    int16_t accY = 0;
    int16_t accZ = -1024;
    int16_t gyroX = 0;
    int16_t gyroY = 0;
    int16_t gyroZ = 0;
    int16_t imuTempRaw = 0;
    uint16_t lightAdc = 1800; // 0..4095 (0 = dark, 4095 = bright)
    uint16_t tempAdc = 2048;  // 0..4095 (10k NTC divider)
    bool tempFresh = true;    // false while the speaker plays: it shakes the supply the NTC hangs on
    bool micPresent = false;
    uint16_t micEnvelope = 0; // peak-to-peak ADC envelope if external mic attached
};

struct SensorSnapshot {
    bool imuOnline = false;
    bool micOnline = false;
    float rollDeg = 0.0f;            // Negative = tilted left, Positive = tilted right
    float pitchDeg = 0.0f;           // Positive = tilted up
    uint8_t ambientLightPct = 60;    // 0..100 smoothed brightness
    float tempCelsius = 25.0f;       // Estimated board temperature
    bool handWarming = false;        // Child warming console in hands
    bool faceDown = false;           // Flipped screen-down
    bool lightCovered = false;       // Finger covering light sensor
    bool peekabooHidden = false;     // Either faceDown or lightCovered sustained
    bool gentleRocking = false;      // Smooth cradle-rocking motion
    bool strongShake = false;        // Rising edge of vigorous shake
    bool shellTapOrBlow = false;     // Rising edge of shell knock (IMU jerk) or mic blow/clap
    int8_t tiltDir = 0;              // -1 = left, 0 = center, +1 = right
    bool pourRight = false;          // Tilted strongly right (>= 25 deg) to pour gift berry
    bool pourLeft = false;           // Tilted strongly left (<= -25 deg)
    RawSensorSample raw{};
};

struct SensorFilterState {
    bool initialized = false;
    float rollSmooth = 0.0f;
    float pitchSmooth = 0.0f;
    float lightFast = 1800.0f;
    float lightBaseline = 1800.0f;
    float tempFastC = 25.0f;
    float tempBaselineC = 25.0f;
    uint32_t warmSinceMs = 0; // when the temperature began to differ from the usual
    int16_t prevAccX = 0;
    int16_t prevAccY = 0;
    int16_t prevAccZ = -1024;
    uint32_t lastShakeMs = 0;
    uint32_t lastTapMs = 0;
    uint32_t rockScore = 0;
    int8_t lastRockSign = 0;
    uint32_t lastRockCrossMs = 0;
    uint32_t hiddenSinceMs = 0;
};

float ntcAdcToCelsius(uint16_t adc12);
void updateSensorFilter(
    SensorFilterState &state,
    const RawSensorSample &raw,
    uint32_t nowMs,
    SensorSnapshot &out);

void sensorsInit();
SensorSnapshot sensorsPoll(uint32_t nowMs, bool speakerQuiet = true);
void sensorsSetLedMode(LedMode mode, uint32_t syncedClockMs);
void sensorsTickLedPwm(uint32_t nowUs);
