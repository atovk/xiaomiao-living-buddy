#include "sensors.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

#ifdef ARDUINO
#include <Arduino.h>
#include <Wire.h>
#include <driver/adc.h>
#endif

namespace {
constexpr float WARM_HAND_C = 0.6f;
constexpr uint32_t WARM_HAND_MS = 1200;
} // namespace

float ntcAdcToCelsius(uint16_t adc12) {
    if (adc12 < 64) {
        adc12 = 64;
    } else if (adc12 > 4030) {
        adc12 = 4030;
    }
    // Standard 10k NTC (Beta ~3950) voltage divider against 10k resistor
    const float ratio = static_cast<float>(adc12) / static_cast<float>(4095 - adc12);
    const float invT = (1.0f / 298.15f) + (std::log(ratio) / 3950.0f);
    const float celsius = (1.0f / invT) - 273.15f;
    if (celsius < -10.0f) {
        return -10.0f;
    }
    if (celsius > 65.0f) {
        return 65.0f;
    }
    return celsius;
}

void updateSensorFilter(
    SensorFilterState &st,
    const RawSensorSample &raw,
    uint32_t nowMs,
    SensorSnapshot &out) {
    out = SensorSnapshot{};
    out.raw = raw;
    out.imuOnline = raw.imuOk;
    out.micOnline = raw.micPresent;

    const float measuredTempC = ntcAdcToCelsius(raw.tempAdc);

    if (!st.initialized) {
        st.initialized = true;
        st.lightFast = static_cast<float>(raw.lightAdc);
        st.lightBaseline = static_cast<float>(raw.lightAdc);
        st.tempFastC = measuredTempC;
        st.tempBaselineC = measuredTempC;
        st.prevAccX = raw.accX;
        st.prevAccY = raw.accY;
        st.prevAccZ = raw.accZ;
    }

    // Light smoothing & adaptive finger-cover detection
    const float lightVal = static_cast<float>(raw.lightAdc);
    st.lightFast = st.lightFast * 0.72f + lightVal * 0.28f;
    if (lightVal >= st.lightBaseline * 0.55f) {
        st.lightBaseline = st.lightBaseline * 0.992f + lightVal * 0.008f;
    } else {
        st.lightBaseline = st.lightBaseline * 0.999f + lightVal * 0.001f;
    }

    int pct = static_cast<int>((st.lightFast / 2600.0f) * 100.0f);
    if (pct < 0) {
        pct = 0;
    } else if (pct > 100) {
        pct = 100;
    }
    out.ambientLightPct = static_cast<uint8_t>(pct);

    const bool suddenCover =
        (st.lightBaseline > 260.0f && st.lightFast < st.lightBaseline * 0.36f && st.lightFast < 420.0f) ||
        (st.lightFast < 95.0f && st.lightBaseline > 180.0f);
    out.lightCovered = suddenCover;

    // Temperature fast vs slow baseline for palm-warming detection
    // Playing a sound sways the reading by up to a degree, and that is no hug: it only counts while the
    // speaker is quiet, and when it lasts. (The console itself is often warmer than a hand, hence fabs.)
    if (raw.tempFresh) {
        st.tempFastC = st.tempFastC * 0.90f + measuredTempC * 0.10f;
        st.tempBaselineC = st.tempBaselineC * 0.9985f + measuredTempC * 0.0015f;
    }
    out.tempCelsius = st.tempFastC;
    if (!raw.tempFresh || std::fabs(st.tempFastC - st.tempBaselineC) < WARM_HAND_C) {
        st.warmSinceMs = 0;
    } else if (st.warmSinceMs == 0) {
        st.warmSinceMs = nowMs == 0 ? 1U : nowMs;
    }
    out.handWarming = st.warmSinceMs != 0 && nowMs - st.warmSinceMs >= WARM_HAND_MS;

    if (raw.imuOk) {
        const float ax = static_cast<float>(raw.accX);
        const float ay = static_cast<float>(raw.accY);
        const float az = static_cast<float>(raw.accZ);

        // Factory PCB orientation: +Y = tilted left, -Y = tilted right, -Z = face up, +Z = face down
        const float rawRoll = std::atan2(-ay, std::sqrt(ax * ax + az * az) + 1.0f) * 57.29578f;
        const float rawPitch = std::atan2(ax, std::sqrt(ay * ay + az * az) + 1.0f) * 57.29578f;

        st.rollSmooth = st.rollSmooth * 0.65f + rawRoll * 0.35f;
        st.pitchSmooth = st.pitchSmooth * 0.65f + rawPitch * 0.35f;
        out.rollDeg = st.rollSmooth;
        out.pitchDeg = st.pitchSmooth;

        if (st.rollSmooth <= -16.0f) {
            out.tiltDir = -1;
        } else if (st.rollSmooth >= 16.0f) {
            out.tiltDir = 1;
        }
        out.pourRight = st.rollSmooth >= 25.0f;
        out.pourLeft = st.rollSmooth <= -25.0f;

        out.faceDown = raw.accZ > 650;

        // High-pass jerk for vigorous shake vs crisp shell tap/knock
        const int32_t dx = static_cast<int32_t>(raw.accX) - st.prevAccX;
        const int32_t dy = static_cast<int32_t>(raw.accY) - st.prevAccY;
        const int32_t dz = static_cast<int32_t>(raw.accZ) - st.prevAccZ;
        const int32_t jerkSq = dx * dx + dy * dy + dz * dz;
        const int32_t magMax = std::max(std::abs(raw.accX), std::max(std::abs(raw.accY), std::abs(raw.accZ)));

        st.prevAccX = raw.accX;
        st.prevAccY = raw.accY;
        st.prevAccZ = raw.accZ;

        if ((magMax > 1750 || jerkSq > 1600000) && (nowMs == 0 || nowMs - st.lastShakeMs > 700)) {
            out.strongShake = true;
            st.lastShakeMs = nowMs;
            st.rockScore = 0;
        } else if (jerkSq > 220000 && jerkSq <= 1500000 && (nowMs == 0 || nowMs - st.lastTapMs > 450)) {
            out.shellTapOrBlow = true;
            st.lastTapMs = nowMs;
        }

        // Gentle cradle rocking detector: alternating left/right roll crossings within 250..1400 ms
        int8_t curSign = 0;
        if (st.rollSmooth > 10.0f) {
            curSign = 1;
        } else if (st.rollSmooth < -10.0f) {
            curSign = -1;
        }
        if (curSign != 0 && curSign != st.lastRockSign) {
            const uint32_t dt = nowMs - st.lastRockCrossMs;
            if (st.lastRockSign != 0 && dt >= 220 && dt <= 1500) {
                if (st.rockScore < 6) {
                    st.rockScore++;
                }
            } else if (dt > 2000) {
                st.rockScore = 1;
            }
            st.lastRockSign = curSign;
            st.lastRockCrossMs = nowMs;
        }
        if (nowMs - st.lastRockCrossMs > 2200) {
            st.rockScore = 0;
        }
        out.gentleRocking = st.rockScore >= 3;
    }

    if (raw.micPresent && raw.micEnvelope > 620 && (nowMs == 0 || nowMs - st.lastTapMs > 450)) {
        out.shellTapOrBlow = true;
        st.lastTapMs = nowMs;
    }

    // Peek-a-boo sustained hidden gate (>= 420 ms to prevent brief shadow flicker)
    if (out.faceDown || out.lightCovered) {
        if (st.hiddenSinceMs == 0) {
            st.hiddenSinceMs = nowMs == 0 ? 1 : nowMs;
        }
        if (nowMs >= st.hiddenSinceMs && (nowMs - st.hiddenSinceMs >= 420)) {
            out.peekabooHidden = true;
        }
    } else {
        st.hiddenSinceMs = 0;
        out.peekabooHidden = false;
    }
}

namespace {
SensorFilterState gFilter;
} // namespace

#ifdef ARDUINO
namespace {

enum class ImuChip : uint8_t {
    None = 0,
    Mpu6050Like, // 0x68 or 0x69
    Qmi8658,     // 0x6A or 0x6B (WHO_AM_I 0x00 == 0x05)
    Lsm6ds,      // 0x6A or 0x6B (WHO_AM_I 0x0F == 0x69 / 0x6A / 0x6C)
    Lis3dhSc7a20,// 0x18 or 0x19
    Msa3xx,      // 0x26
    Qma7981      // 0x12
};

ImuChip gImuChip = ImuChip::None;
uint8_t gImuAddr = I2C_ADDR_IMU;
bool gImuReady = false;
bool gGd32LedsReady = false;
bool gExtMicReady = false;
uint8_t gLastLed1 = 0xFF;
uint8_t gLastLed2 = 0xFF;
uint8_t gTargetDuty1 = 0; // 0..12 smooth PWM brightness level
uint8_t gTargetDuty2 = 0; // 0..12 smooth PWM brightness level

bool i2cWriteReg(uint8_t addr, uint8_t reg, uint8_t val) {
    Wire.beginTransmission(addr);
    Wire.write(reg);
    Wire.write(val);
    return Wire.endTransmission() == 0;
}

bool i2cReadReg(uint8_t addr, uint8_t reg, uint8_t &outVal) {
    Wire.beginTransmission(addr);
    Wire.write(reg);
    if (Wire.endTransmission(false) != 0) {
        return false;
    }
    if (Wire.requestFrom(addr, static_cast<uint8_t>(1)) != 1) {
        return false;
    }
    outVal = static_cast<uint8_t>(Wire.read());
    return true;
}

void recoverI2cBusAfterBootloader() {
    // GPIO15 (SCL) is ESP32 MTDO strapping/boot-log pin; toggling 9 clocks releases any stuck I2C slave
    pinMode(PIN_I2C_SDA, INPUT_PULLUP);
    pinMode(PIN_I2C_SCL, OUTPUT);
    for (int i = 0; i < 9; ++i) {
        digitalWrite(PIN_I2C_SCL, LOW);
        delayMicroseconds(10);
        digitalWrite(PIN_I2C_SCL, HIGH);
        delayMicroseconds(10);
    }
    delay(10);
}

void scanAndInitImu() {
    Serial.print("[sensors] I2C bus scan:");
    bool foundAny = false;
    bool acked[128] = {};
    for (uint8_t addr = 0x08; addr <= 0x77; ++addr) {
        Wire.beginTransmission(addr);
        if (Wire.endTransmission() == 0) {
            Serial.printf(" 0x%02X", addr);
            acked[addr] = true;
            foundAny = true;
        }
    }
    if (!foundAny) {
        Serial.print(" (none)");
    }
    Serial.println();

    // 1. Try MPU6050 / MPU6886 / ICM20608 at 0x68 or 0x69 (only if ACKed on bus!)
    for (uint8_t addr : {static_cast<uint8_t>(0x68), static_cast<uint8_t>(0x69)}) {
        if (!acked[addr]) continue;
        if (i2cWriteReg(addr, 0x6B, 0x00) || (delay(5), i2cWriteReg(addr, 0x6B, 0x00))) {
            uint8_t who = 0;
            i2cReadReg(addr, 0x75, who);
            gImuChip = ImuChip::Mpu6050Like;
            gImuAddr = addr;
            gImuReady = true;
            Serial.printf("[sensors] 6-axis IMU (MPU/ICM who=0x%02X) ready at 0x%02X\n", who, addr);
            return;
        }
    }

    // 2. Try QMI8658 or LSM6DS at 0x6A / 0x6B
    for (uint8_t addr : {static_cast<uint8_t>(0x6B), static_cast<uint8_t>(0x6A)}) {
        if (!acked[addr]) continue;
        uint8_t who0 = 0, whoF = 0;
        if (i2cReadReg(addr, 0x00, who0) && who0 == 0x05) {
            i2cWriteReg(addr, 0x02, 0x60); // CTRL1: addr auto-inc
            i2cWriteReg(addr, 0x03, 0x15); // CTRL2: 4g, 250Hz
            i2cWriteReg(addr, 0x04, 0x55); // CTRL3: 512dps, 250Hz
            i2cWriteReg(addr, 0x08, 0x03); // CTRL7: enable acc + gyro
            gImuChip = ImuChip::Qmi8658;
            gImuAddr = addr;
            gImuReady = true;
            Serial.printf("[sensors] 6-axis QMI8658 ready at 0x%02X\n", addr);
            return;
        }
        if (i2cReadReg(addr, 0x0F, whoF) && (whoF == 0x69 || whoF == 0x6A || whoF == 0x6C)) {
            i2cWriteReg(addr, 0x10, 0x40);
            i2cWriteReg(addr, 0x11, 0x40);
            gImuChip = ImuChip::Lsm6ds;
            gImuAddr = addr;
            gImuReady = true;
            Serial.printf("[sensors] 6-axis LSM6DS (who=0x%02X) ready at 0x%02X\n", whoF, addr);
            return;
        }
    }

    // 3. Try SC7A20 / LIS3DH at 0x18 / 0x19
    for (uint8_t addr : {static_cast<uint8_t>(0x19), static_cast<uint8_t>(0x18)}) {
        if (!acked[addr]) continue;
        uint8_t who = 0;
        if (i2cReadReg(addr, 0x0F, who) && (who == 0x11 || who == 0x33)) {
            i2cWriteReg(addr, 0x20, 0x57); // 100Hz XYZ enable
            i2cWriteReg(addr, 0x23, 0x88); // BDU + high-res
            gImuChip = ImuChip::Lis3dhSc7a20;
            gImuAddr = addr;
            gImuReady = true;
            Serial.printf("[sensors] 3-axis SC7A20/LIS3DH (who=0x%02X) ready at 0x%02X\n", who, addr);
            return;
        }
    }

    // 4. Try MSA301 / MSA311 at 0x26 or QMA7981 at 0x12
    uint8_t whoMsa = 0;
    if (acked[0x26] && i2cReadReg(0x26, 0x01, whoMsa) && whoMsa != 0x00 && whoMsa != 0xFF) {
        i2cWriteReg(0x26, 0x11, 0x00); // active mode
        gImuChip = ImuChip::Msa3xx;
        gImuAddr = 0x26;
        gImuReady = true;
        Serial.printf("[sensors] 3-axis MSA3xx (who=0x%02X) ready at 0x26\n", whoMsa);
        return;
    }
    uint8_t whoQma = 0;
    if (acked[0x12] && i2cReadReg(0x12, 0x00, whoQma) && (whoQma & 0xF0) == 0xE0) {
        i2cWriteReg(0x12, 0x11, 0x80); // active mode
        gImuChip = ImuChip::Qma7981;
        gImuAddr = 0x12;
        gImuReady = true;
        Serial.printf("[sensors] 3-axis QMA7981 (who=0x%02X) ready at 0x12\n", whoQma);
        return;
    }

    Serial.println("[sensors] No I2C IMU detected on bus");
}

void writePhysicalLedsRaw(uint8_t led1On, uint8_t led2On) {
    if (!gGd32LedsReady) {
        return;
    }
    if (led1On != gLastLed1) {
        i2cWriteReg(I2C_ADDR_GD32_LED, GD32_REG_LED1, led1On ? 1 : 0);
        gLastLed1 = led1On;
    }
    if (led2On != gLastLed2) {
        i2cWriteReg(I2C_ADDR_GD32_LED, GD32_REG_LED2, led2On ? 1 : 0);
        gLastLed2 = led2On;
    }
}

void probeExternalMicBeforeBle() {
    // Probe GPIO26 (ADC2_CH9) before BLE radio starts.
    // An active analog mic biased near mid-rail shows bounded AC variance around 500..3500,
    // whereas an unconnected floating pin sits near 0/4095 rail or shows dead flat/rail clamp.
    adc2_config_channel_atten(ADC2_CHANNEL_9, ADC_ATTEN_DB_12);
    int minV = 4095;
    int maxV = 0;
    int sum = 0;
    int validReads = 0;
    for (int i = 0; i < 32; ++i) {
        int raw = 0;
        if (adc2_get_raw(ADC2_CHANNEL_9, ADC_WIDTH_BIT_12, &raw) == ESP_OK) {
            sum += raw;
            if (raw < minV) minV = raw;
            if (raw > maxV) maxV = raw;
            validReads++;
        }
        delayMicroseconds(250);
    }
    if (validReads == 32) {
        const int mean = sum / 32;
        const int span = maxV - minV;
        // Require mid-rail bias (650..3400) and real live micro-variance (8..900)
        if (mean > 650 && mean < 3400 && span >= 8 && span <= 900) {
            gExtMicReady = true;
            Serial.printf("[sensors] External analog mic detected on GPIO26 (mean=%d span=%d)\n", mean, span);
        }
    }
}

} // namespace
#endif

void sensorsInit() {
#ifdef ARDUINO
    analogReadResolution(12);
    analogSetPinAttenuation(PIN_ADC_LIGHT, ADC_11db);
    analogSetPinAttenuation(PIN_ADC_TEMP, ADC_11db);

    probeExternalMicBeforeBle();

    recoverI2cBusAfterBootloader();
    Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL, 400000);
    Wire.setTimeOut(10);

    scanAndInitImu();

    if (i2cWriteReg(I2C_ADDR_GD32_LED, GD32_REG_LED1, 0) &&
        i2cWriteReg(I2C_ADDR_GD32_LED, GD32_REG_LED2, 0)) {
        gGd32LedsReady = true;
        gLastLed1 = 0;
        gLastLed2 = 0;
        Serial.println("[sensors] GD32 dual status LEDs ready at I2C 0x40");
    }
#endif
}

SensorSnapshot sensorsPoll(uint32_t nowMs, bool speakerQuiet) {
    RawSensorSample raw{};
    raw.tempFresh = speakerQuiet;
#ifdef ARDUINO
    static uint16_t sCachedLightAdc = 0;
    static uint16_t sCachedTempAdc = 2048;
    static uint32_t sLastLightReadMs = 0;
    static uint32_t sLastTempReadMs = 0;
    static bool sAdcPrimed = false;

    if (!sAdcPrimed || (nowMs - sLastLightReadMs >= 40U)) {
        sCachedLightAdc = static_cast<uint16_t>(analogRead(PIN_ADC_LIGHT));
        sLastLightReadMs = nowMs;
    }
    if (!sAdcPrimed || (speakerQuiet && nowMs - sLastTempReadMs >= 120U)) {
        sCachedTempAdc = static_cast<uint16_t>(analogRead(PIN_ADC_TEMP));
        sLastTempReadMs = nowMs;
        sAdcPrimed = true;
    }
    raw.lightAdc = sCachedLightAdc;
    raw.tempAdc = sCachedTempAdc;

    if (gImuReady) {
        if (gImuChip == ImuChip::Mpu6050Like) {
            Wire.beginTransmission(gImuAddr);
            Wire.write(0x3B);
            if (Wire.endTransmission(false) == 0 &&
                Wire.requestFrom(gImuAddr, static_cast<uint8_t>(14)) == 14) {
                uint8_t b[14];
                for (int i = 0; i < 14; ++i) b[i] = static_cast<uint8_t>(Wire.read());
                raw.accX = static_cast<int16_t>((static_cast<uint16_t>(b[0]) << 8) | b[1]) / 16;
                raw.accY = static_cast<int16_t>((static_cast<uint16_t>(b[2]) << 8) | b[3]) / 16;
                raw.accZ = static_cast<int16_t>((static_cast<uint16_t>(b[4]) << 8) | b[5]) / 16;
                raw.imuTempRaw = static_cast<int16_t>((static_cast<uint16_t>(b[6]) << 8) | b[7]);
                raw.gyroX = static_cast<int16_t>((static_cast<uint16_t>(b[8]) << 8) | b[9]);
                raw.gyroY = static_cast<int16_t>((static_cast<uint16_t>(b[10]) << 8) | b[11]);
                raw.gyroZ = static_cast<int16_t>((static_cast<uint16_t>(b[12]) << 8) | b[13]);
                raw.imuOk = true;
            }
        } else if (gImuChip == ImuChip::Qmi8658 || gImuChip == ImuChip::Lsm6ds) {
            const uint8_t reg = (gImuChip == ImuChip::Qmi8658) ? 0x35 : 0x22;
            Wire.beginTransmission(gImuAddr);
            Wire.write(reg);
            if (Wire.endTransmission(false) == 0 &&
                Wire.requestFrom(gImuAddr, static_cast<uint8_t>(12)) == 12) {
                uint8_t b[12];
                for (int i = 0; i < 12; ++i) b[i] = static_cast<uint8_t>(Wire.read());
                const int offA = (gImuChip == ImuChip::Qmi8658) ? 0 : 6;
                const int offG = (gImuChip == ImuChip::Qmi8658) ? 6 : 0;
                raw.accX = static_cast<int16_t>(b[offA] | (static_cast<uint16_t>(b[offA + 1]) << 8)) / 8;
                raw.accY = static_cast<int16_t>(b[offA + 2] | (static_cast<uint16_t>(b[offA + 3]) << 8)) / 8;
                raw.accZ = static_cast<int16_t>(b[offA + 4] | (static_cast<uint16_t>(b[offA + 5]) << 8)) / 8;
                raw.gyroX = static_cast<int16_t>(b[offG] | (static_cast<uint16_t>(b[offG + 1]) << 8));
                raw.gyroY = static_cast<int16_t>(b[offG + 2] | (static_cast<uint16_t>(b[offG + 3]) << 8));
                raw.gyroZ = static_cast<int16_t>(b[offG + 4] | (static_cast<uint16_t>(b[offG + 5]) << 8));
                raw.imuOk = true;
            }
        } else {
            const uint8_t reg = (gImuChip == ImuChip::Lis3dhSc7a20) ? (0x28 | 0x80)
                                : ((gImuChip == ImuChip::Msa3xx) ? 0x02 : 0x01);
            Wire.beginTransmission(gImuAddr);
            Wire.write(reg);
            if (Wire.endTransmission(false) == 0 &&
                Wire.requestFrom(gImuAddr, static_cast<uint8_t>(6)) == 6) {
                uint8_t b[6];
                for (int i = 0; i < 6; ++i) b[i] = static_cast<uint8_t>(Wire.read());
                raw.accX = static_cast<int16_t>(b[0] | (static_cast<uint16_t>(b[1]) << 8)) / 16;
                raw.accY = static_cast<int16_t>(b[2] | (static_cast<uint16_t>(b[3]) << 8)) / 16;
                raw.accZ = static_cast<int16_t>(b[4] | (static_cast<uint16_t>(b[5]) << 8)) / 16;
                raw.imuOk = true;
            }
        }
    }

    if (gExtMicReady) {
        int minV = 4095;
        int maxV = 0;
        int ok = 0;
        for (int i = 0; i < 8; ++i) {
            int v = 0;
            if (adc2_get_raw(ADC2_CHANNEL_9, ADC_WIDTH_BIT_12, &v) == ESP_OK) {
                if (v < minV) minV = v;
                if (v > maxV) maxV = v;
                ok++;
            }
        }
        if (ok >= 4) {
            raw.micPresent = true;
            raw.micEnvelope = static_cast<uint16_t>(maxV - minV);
        }
    }
#endif
    SensorSnapshot snap{};
    updateSensorFilter(gFilter, raw, nowMs, snap);
    return snap;
}

void sensorsSetLedMode(LedMode mode, uint32_t syncedClockMs) {
#ifdef ARDUINO
    constexpr uint8_t kMaxDuty = 12;
    uint8_t d1 = 0;
    uint8_t d2 = 0;

    switch (mode) {
    case LedMode::Off:
        d1 = 0;
        d2 = 0;
        break;

    case LedMode::Heartbeat: {
        // Gentle womb lub-dub pulse (1400ms cycle)
        const uint32_t ph = syncedClockMs % 1400U;
        if (ph < 180U) {
            const float s = std::sin((static_cast<float>(ph) / 180.0f) * 3.14159265f);
            d1 = static_cast<uint8_t>(s * 10.0f + 0.5f);
        } else if (ph >= 250U && ph < 450U) {
            const float s = std::sin((static_cast<float>(ph - 250U) / 200.0f) * 3.14159265f);
            d1 = static_cast<uint8_t>(s * 6.0f + 0.5f);
            d2 = static_cast<uint8_t>(s * 12.0f + 0.5f);
        }
        break;
    }

    case LedMode::RadarSearching: {
        // Distant peer detected (-85..-73 dBm): gentle 1600ms radar double-ping (moderate brightness)
        const uint32_t ph = syncedClockMs % 1600U;
        if (ph < 140U) {
            d1 = 4;
        } else if (ph >= 220U && ph < 380U) {
            d1 = 6;
            d2 = 6;
        }
        break;
    }

    case LedMode::PeerNewlyJoined: {
        // Newly paired greeting (first ~4.5s): bright (12/12) & fast (300ms = 3.3Hz) synchronized flash!
        // 300ms divides 4800ms super-period cleanly (4800 / 300 = 16) so both devices flash in exact unison.
        const uint32_t ph = syncedClockMs % 300U;
        if (ph < 155U) {
            d1 = kMaxDuty;
            d2 = kMaxDuty;
        } else {
            d1 = 1;
            d2 = 1;
        }
        break;
    }

    case LedMode::FireflyPeer: {
        // Settled paired companionship: low brightness (max 3/12 = 25%) & slow serene 4800ms breath!
        const uint32_t ph = syncedClockMs % 4800U;
        if (ph < 3200U) {
            const float u = static_cast<float>(ph) / 3200.0f;
            const float s = std::sin(u * 3.14159265f);
            const float breath = s * s; // Smooth organic sin^2 inhale/exhale curve
            const uint8_t level = static_cast<uint8_t>(breath * 3.0f + 0.45f); // Soft 0..3 glow
            d1 = level;
            d2 = level;
        }
        break;
    }

    case LedMode::MusicBeat: {
        // Synchronized 100 BPM (1200ms = 2 x 600ms beats) gentle metronome (capped at 5/12 brightness)
        const uint32_t ph = syncedClockMs % 1200U;
        const bool firstBeat = (ph < 600U);
        const uint32_t sub = firstBeat ? ph : (ph - 600U);
        const float decay = std::max(0.0f, 1.0f - static_cast<float>(sub) / 420.0f);
        const uint8_t level = static_cast<uint8_t>(decay * decay * 5.0f + 0.4f);
        d1 = firstBeat ? level : 0;
        d2 = firstBeat ? 0 : level;
        break;
    }

    case LedMode::Celebrate: {
        // Synchronized 480ms sparkling wave across both consoles
        const uint32_t slot = (syncedClockMs / 120U) % 4U;
        d1 = (slot == 0 || slot == 1) ? kMaxDuty : 2;
        d2 = (slot == 1 || slot == 2) ? kMaxDuty : 2;
        break;
    }
    }

    gTargetDuty1 = d1;
    gTargetDuty2 = d2;
    sensorsTickLedPwm(micros());
#else
    (void)mode;
    (void)syncedClockMs;
#endif
}

void sensorsTickLedPwm(uint32_t nowUs) {
#ifdef ARDUINO
    if (!gGd32LedsReady) {
        return;
    }
    // 80 Hz (12,000 us period) 12-step flicker-free software PWM over 400kHz I2C
    // Only writes I2C on the 2 transition edges per 12ms cycle (0 writes when 0% or 100%).
    constexpr uint32_t kPeriodUs = 12000U;
    const uint32_t slot = (nowUs % kPeriodUs) / 1000U; // 0..11
    const uint8_t on1 = (slot < gTargetDuty1) ? 1U : 0U;
    const uint8_t on2 = (slot < gTargetDuty2) ? 1U : 0U;
    writePhysicalLedsRaw(on1, on2);
#else
    (void)nowUs;
#endif
}
