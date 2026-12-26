#include "sound_synth.h"

#include "synth_engine.h"

#ifdef ARDUINO
#include <Arduino.h>
#include <driver/dac.h>
#include <driver/gpio.h>
#include <driver/i2s.h>
#include <driver/ledc.h>
#include <esp_intr_alloc.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/task.h>
#include <new>
#include <soc/ledc_struct.h>
#endif

// Output stage for the stock transistor speaker on GPIO14 and the 3-wire class-D speaker of modded
// units. Rules learned from the noisy builds:
//  1. The sample clock is locked 1:1 to the PWM carrier. LEDC latches a new duty once per carrier
//     period, so a free-running timer drops samples irregularly and beats audibly. Therefore: 11-bit
//     LEDC at exactly 80 MHz / 2048 = 39062.5 Hz, the next duty written from its overflow interrupt.
//  2. The output rests at mid-duty between notes and only ramps down after a second of silence, so
//     notes never start with a DC thump.
//  3. The worker shares core 0 with BLE and must never be late; see synth_engine.h for the budget.

namespace {

volatile uint8_t gVolumeMode = 0;
volatile uint8_t gDefaultTimbre = 0;

struct SoundRequest {
    SoundEffect effect;
    float pitchMul;
    uint8_t timbre;
    bool fromFriend;
};

#ifdef ARDUINO
constexpr uint32_t SAMPLE_RATE_I = 39062U;
constexpr uint8_t PIN_PASSIVE_BUZZER = 14;
constexpr uint8_t BUZZER_LEDC_CH = 0;      // HS group 0, channel 0 -> HS timer 0
constexpr uint32_t PWM_CARRIER_HZ = 39062; // rounds to exactly 80 MHz / 2048 (integer divider 1.0)
constexpr uint8_t PWM_RES_BITS = 11;
constexpr uint8_t PIN_SPK_BCLK = 25;
constexpr uint8_t PIN_SPK_WS = 32;
constexpr uint8_t PIN_SPK_DOUT = 33;

constexpr i2s_port_t AUDIO_PORT = I2S_NUM_0; // 3-wire Class-D I2S speaker (modded unit)
constexpr int DMA_BUF_COUNT = 4;
constexpr int DMA_BUF_LEN = 128;
constexpr size_t CHUNK_FRAMES = 128;
static_assert(CHUNK_FRAMES % SynthEngine::BLOCK == 0, "a chunk is a whole number of synth blocks");
constexpr int32_t PWM_CENTER = SynthEngine::PWM_CENTER;
constexpr uint32_t AWAKE_HOLD_MS = 1000;      // stay at mid-duty between notes (no DC thumps)
constexpr uint32_t RAMP_FRAMES = 780;         // 20 ms raised-cosine wake / sleep ramp

constexpr uint32_t PWM_RING_SIZE = 2048U;
constexpr uint32_t PWM_RING_MASK = PWM_RING_SIZE - 1U;
volatile uint16_t gPwmRing[PWM_RING_SIZE] = {};
volatile uint32_t gPwmReadIdx = 0;
volatile uint32_t gPwmWriteIdx = 0;
volatile uint16_t gPwmHoldDuty = 0;
ledc_isr_handle_t gLedcIsrHandle = nullptr;
bool gLedcIsrReady = false;

QueueHandle_t gSoundQueue = nullptr;
bool gI2sReady = false;
bool gAudioAwake = false;

int16_t gI2sChunkBuf[CHUNK_FRAMES * 2] = {};
int16_t gI2sZeroBuf[CHUNK_FRAMES * 2] = {};

const i2s_pin_config_t kI2sPins = {
    .mck_io_num = I2S_PIN_NO_CHANGE,
    .bck_io_num = PIN_SPK_BCLK,
    .ws_io_num = PIN_SPK_WS,
    .data_out_num = PIN_SPK_DOUT,
    .data_in_num = I2S_PIN_NO_CHANGE,
};

// Fires at the start of every PWM period (HS timer 0 overflow). The duty written here latches at
// the next period start, so every audio sample lasts exactly one carrier period: no drops, no beat.
void IRAM_ATTR onLedcOverflowIsr(void *) {
    if (LEDC.int_st.hstimer0_ovf == 0) {
        return;
    }
    LEDC.int_clr.val = 1U; // bit 0 = hstimer0_ovf
    const uint32_t r = gPwmReadIdx;
    uint16_t duty = gPwmHoldDuty;
    if (r != gPwmWriteIdx) {
        duty = gPwmRing[r & PWM_RING_MASK];
        gPwmHoldDuty = duty;
        gPwmReadIdx = r + 1U;
    }
    LEDC.channel_group[0].channel[BUZZER_LEDC_CH].duty.val = static_cast<uint32_t>(duty) << 4;
    LEDC.channel_group[0].channel[BUZZER_LEDC_CH].conf0.sig_out_en = 1;
    // duty_start | duty_inc | duty_num=1 | duty_cycle=1 | duty_scale=0 (same as ledc_update_duty)
    LEDC.channel_group[0].channel[BUZZER_LEDC_CH].conf1.val =
        (1U << 31) | (1U << 30) | (1U << 20) | (1U << 10);
}

inline void pushPwm(uint16_t duty) {
    while ((gPwmWriteIdx - gPwmReadIdx) >= (PWM_RING_SIZE - 16U)) {
        vTaskDelay(1);
    }
    const uint32_t w = gPwmWriteIdx;
    gPwmRing[w & PWM_RING_MASK] = duty;
    gPwmWriteIdx = w + 1U;
}

void releaseI2sPinsLow() {
    gpio_reset_pin(static_cast<gpio_num_t>(PIN_SPK_BCLK));
    gpio_reset_pin(static_cast<gpio_num_t>(PIN_SPK_WS));
    gpio_reset_pin(static_cast<gpio_num_t>(PIN_SPK_DOUT));
    pinMode(PIN_SPK_BCLK, OUTPUT);
    pinMode(PIN_SPK_WS, OUTPUT);
    pinMode(PIN_SPK_DOUT, OUTPUT);
    digitalWrite(PIN_SPK_BCLK, LOW);
    digitalWrite(PIN_SPK_WS, LOW);
    digitalWrite(PIN_SPK_DOUT, LOW);
}

void sleepAudioOutput() {
    if (gAudioAwake && gLedcIsrReady) {
        // 20 ms raised-cosine ramp from mid-duty down to 0, then wait until the ISR consumed it.
        for (uint32_t i = 0; i < RAMP_FRAMES; ++i) {
            const float r = SynthEngine::raisedCos(1.0f - static_cast<float>(i) / static_cast<float>(RAMP_FRAMES - 1U));
            pushPwm(static_cast<uint16_t>(static_cast<float>(PWM_CENTER) * r + 0.5f));
        }
        for (uint32_t i = 0; i < 16U; ++i) {
            pushPwm(0);
        }
        for (int waitMs = 0; waitMs < 200 && gPwmReadIdx != gPwmWriteIdx; ++waitMs) {
            vTaskDelay(pdMS_TO_TICKS(1));
        }
    }
    if (gAudioAwake) {
        LEDC.int_ena.hstimer0_ovf = 0;
        LEDC.int_clr.val = 1U;
        ledcWrite(BUZZER_LEDC_CH, 0);
        ledcDetachPin(PIN_PASSIVE_BUZZER);
    }
    // Keep GPIO14 driven LOW (never gpio_reset_pin: its pull-up would turn the S8050 on).
    pinMode(PIN_PASSIVE_BUZZER, OUTPUT);
    digitalWrite(PIN_PASSIVE_BUZZER, LOW);
    gPwmReadIdx = 0;
    gPwmWriteIdx = 0;
    gPwmHoldDuty = 0;

    if (gI2sReady) {
        if (gAudioAwake) {
            for (int b = 0; b <= DMA_BUF_COUNT; ++b) {
                size_t written = 0;
                i2s_write(AUDIO_PORT, gI2sZeroBuf, sizeof(gI2sZeroBuf), &written, pdMS_TO_TICKS(50));
            }
        }
        i2s_zero_dma_buffer(AUDIO_PORT);
        i2s_stop(AUDIO_PORT);
    }
    dac_output_disable(DAC_CHANNEL_1);
    releaseI2sPinsLow();
    gAudioAwake = false;
}

void wakeAudioOutput() {
    if (gAudioAwake) {
        return;
    }
    gPwmReadIdx = 0;
    gPwmWriteIdx = 0;
    gPwmHoldDuty = 0;

    if (gLedcIsrReady) {
        ledcSetup(BUZZER_LEDC_CH, PWM_CARRIER_HZ, PWM_RES_BITS);
        ledcAttachPin(PIN_PASSIVE_BUZZER, BUZZER_LEDC_CH);
        ledcWrite(BUZZER_LEDC_CH, 0);
        LEDC.int_clr.val = 1U;
        LEDC.int_ena.hstimer0_ovf = 1;
        for (uint32_t i = 0; i < RAMP_FRAMES; ++i) {
            const float r = SynthEngine::raisedCos(static_cast<float>(i) / static_cast<float>(RAMP_FRAMES - 1U));
            pushPwm(static_cast<uint16_t>(static_cast<float>(PWM_CENTER) * r + 0.5f));
        }
    }

    if (gI2sReady) {
        i2s_set_pin(AUDIO_PORT, &kI2sPins);
        i2s_zero_dma_buffer(AUDIO_PORT);
        i2s_start(AUDIO_PORT);
        for (int i = 0; i < 2; ++i) {
            size_t written = 0;
            i2s_write(AUDIO_PORT, gI2sZeroBuf, sizeof(gI2sZeroBuf), &written, portMAX_DELAY);
        }
    }
    gAudioAwake = true;
}

SynthEngine *gEngine = nullptr;

void renderChunk() {
    int16_t mono[SynthEngine::BLOCK];
    uint16_t duty[SynthEngine::BLOCK];
    for (size_t n = 0; n < CHUNK_FRAMES; n += SynthEngine::BLOCK) {
        gEngine->render(mono, duty);
        for (size_t i = 0; i < SynthEngine::BLOCK; ++i) {
            gI2sChunkBuf[2 * (n + i)] = mono[i];
            gI2sChunkBuf[2 * (n + i) + 1] = mono[i];
            if (gLedcIsrReady) {
                pushPwm(duty[i]);
            }
        }
    }
    if (gI2sReady) {
        size_t written = 0;
        i2s_write(AUDIO_PORT, gI2sChunkBuf, sizeof(gI2sChunkBuf), &written, portMAX_DELAY);
    } else if (!gLedcIsrReady) {
        vTaskDelay(pdMS_TO_TICKS(1 + (CHUNK_FRAMES * 1000U) / SAMPLE_RATE_I));
    }
}

void soundWorkerTask(void *) {
    SoundRequest req{};
    while (true) {
        // While something sounds, new requests join the mix within one chunk (3.3 ms). In silence the
        // task sleeps, and after a second of it the speaker is switched off.
        TickType_t wait = 0;
        if (gEngine->idle()) {
            wait = gAudioAwake ? pdMS_TO_TICKS(AWAKE_HOLD_MS) : portMAX_DELAY;
        }
        while (xQueueReceive(gSoundQueue, &req, wait) == pdTRUE) {
            gEngine->play(req.effect, req.pitchMul, req.timbre, req.fromFriend);
            wait = 0;
        }
        gEngine->setVolumeMode(gVolumeMode);
        if (gEngine->idle()) {
            if (gAudioAwake) {
                sleepAudioOutput();
            }
            continue;
        }
        wakeAudioOutput();
        renderChunk();
    }
}
#endif

void request(const SoundRequest &req) {
    if (req.effect == SoundEffect::None || gVolumeMode == 2) {
        return;
    }
#ifdef ARDUINO
    if (gSoundQueue != nullptr) {
        if (uxQueueSpacesAvailable(gSoundQueue) == 0) {
            SoundRequest dropped{};
            xQueueReceive(gSoundQueue, &dropped, 0);
        }
        xQueueSend(gSoundQueue, &req, 0);
    }
#endif
}

} // namespace

void soundInit() {
#ifdef ARDUINO
    pinMode(PIN_PASSIVE_BUZZER, OUTPUT);
    digitalWrite(PIN_PASSIVE_BUZZER, LOW);
    dac_output_disable(DAC_CHANNEL_1);

    // LEDC overflow ISR (IRAM, keeps running during NVS flash writes) on this core (core 1).
    gLedcIsrReady =
        (ledc_isr_register(&onLedcOverflowIsr, nullptr, ESP_INTR_FLAG_IRAM, &gLedcIsrHandle) == ESP_OK);

    i2s_config_t cfg0 = {};
    cfg0.mode = static_cast<i2s_mode_t>(I2S_MODE_MASTER | I2S_MODE_TX);
    cfg0.sample_rate = SAMPLE_RATE_I;
    cfg0.bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT;
    cfg0.channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT;
    cfg0.communication_format = I2S_COMM_FORMAT_STAND_I2S;
    cfg0.intr_alloc_flags = 0;
    cfg0.dma_buf_count = DMA_BUF_COUNT;
    cfg0.dma_buf_len = DMA_BUF_LEN;
    cfg0.use_apll = true;
    cfg0.tx_desc_auto_clear = true;

    esp_err_t err = i2s_driver_install(AUDIO_PORT, &cfg0, 0, nullptr);
    if (err != ESP_OK) {
        cfg0.use_apll = false;
        err = i2s_driver_install(AUDIO_PORT, &cfg0, 0, nullptr);
    }
    if (err == ESP_OK) {
        if (i2s_set_pin(AUDIO_PORT, &kI2sPins) == ESP_OK) {
            gI2sReady = true;
        } else {
            i2s_driver_uninstall(AUDIO_PORT);
        }
    }

    sleepAudioOutput();
    gEngine = new (std::nothrow) SynthEngine();
    const bool synthReady = gEngine != nullptr && SynthEngine::init();
    Serial.printf("[sound] GPIO14 11-bit LEDC @39062.5Hz (ovf-ISR locked=%d) + I2S %luHz (ok=%d apll=%d) synth=%d\n",
                  gLedcIsrReady ? 1 : 0, static_cast<unsigned long>(SAMPLE_RATE_I),
                  gI2sReady ? 1 : 0, cfg0.use_apll ? 1 : 0, synthReady ? 1 : 0);
    if (!synthReady) {
        return; // no memory: a silent pet is better than a crashing one
    }
    gSoundQueue = xQueueCreate(6, sizeof(SoundRequest));
    if (gSoundQueue != nullptr) {
        xTaskCreatePinnedToCore(soundWorkerTask, "buddy_voice", 6144, nullptr, 2, nullptr, 0);
    }
#endif
}

void soundSetVolumeMode(uint8_t mode) {
    gVolumeMode = (mode > 3) ? 0 : mode;
}

uint8_t soundGetVolumeMode() {
    return gVolumeMode;
}

void soundSetTimbre(uint8_t timbreIdx) {
    gDefaultTimbre = timbreIdx & 3U;
}

void soundPlay(SoundEffect effect, float pitchMul) {
    request(SoundRequest{effect, pitchMul, gDefaultTimbre, false});
}

void soundPlayFriend(SoundEffect effect, float pitchMul, uint8_t timbreIdx) {
    request(SoundRequest{effect, pitchMul, static_cast<uint8_t>(timbreIdx & 3U), true});
}
