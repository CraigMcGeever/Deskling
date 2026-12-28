// audio.cpp - plays the synthesised sounds through the MAX98357A (I2S)
#include <Arduino.h>
#include <ESP_I2S.h>
#include "audio.h"
#include "synth.h"

namespace audio {

static constexpr int BLOCK = 256;                // samples per write, about 12 ms
static constexpr uint8_t CUSTOM_ID = 254;        // current() while a playDef() sound plays

static I2SClass i2s;
static TaskHandle_t taskHandle = nullptr;
static portMUX_TYPE lock = portMUX_INITIALIZER_UNLOCKED;

// Request from the main loop, picked up by the task between blocks
static const art::SoundDef *pendingDef = nullptr;
static uint8_t pendingId = art::SND_NONE;
static bool pending = false;

static volatile uint8_t nowPlaying = art::SND_NONE;
static volatile float gain = 0.3f;
static snd::Voice voice;

static void audioTask(void *) {
    static float mono[BLOCK];
    static int16_t stereo[BLOCK * 2];

    for (;;) {
        // 1. A new request replaces whatever is playing
        bool take = false;
        const art::SoundDef *def = nullptr;
        uint8_t id = art::SND_NONE;
        portENTER_CRITICAL(&lock);
        if (pending) {
            take = true;
            def = pendingDef;
            id = pendingId;
            pending = false;
        }
        portEXIT_CRITICAL(&lock);
        if (take) {
            if (def) snd::startDef(voice, def, id);
            else voice.active = false;
        }

        // 2. Nothing to play: report quiet and sleep until play() wakes us
        if (!voice.active) {
            bool sleep = false;
            portENTER_CRITICAL(&lock);
            if (!pending) {
                nowPlaying = art::SND_NONE;
                sleep = true;
            }
            portEXIT_CRITICAL(&lock);
            if (sleep) ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
            continue;
        }

        // 3. Synthesise a block and queue it. write() blocks while the DMA
        //    buffers are full, which is what paces this loop.
        snd::render(voice, mono, BLOCK);
        float g = gain * 32767.0f;
        for (int i = 0; i < BLOCK; i++) {
            float v = mono[i] * g;
            if (v > 32767) v = 32767;
            if (v < -32768) v = -32768;
            int16_t s = (int16_t)lrintf(v);
            stereo[2 * i] = s;           // left and right the same, so the amp's
            stereo[2 * i + 1] = s;       // channel setting (SD pin) never matters
        }
        i2s.write((const uint8_t *)stereo, sizeof(stereo));
    }
}

static void request(const art::SoundDef *def, uint8_t id) {
    portENTER_CRITICAL(&lock);
    pendingDef = def;
    pendingId = id;
    pending = true;
    nowPlaying = def ? id : (uint8_t)art::SND_NONE;
    portEXIT_CRITICAL(&lock);
    if (taskHandle) xTaskNotifyGive(taskHandle);
}

bool begin(int pinBclk, int pinLrc, int pinDin, float volume) {
    gain = volume;
    i2s.setPins(pinBclk, pinLrc, pinDin);
    if (!i2s.begin(I2S_MODE_STD, art::SOUND_RATE, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO)) return false;
    // Above the Arduino loop (priority 1), so sound never stutters while
    // the screen is being drawn or sent
    return xTaskCreate(audioTask, "audio", 4096, nullptr, 3, &taskHandle) == pdPASS;
}

void play(uint8_t id) {
    if (id >= art::SOUND_COUNT) {
        stop();
        return;
    }
    request(&art::SOUNDS[id], id);
}

void playDef(const art::SoundDef *def) { request(def, CUSTOM_ID); }
void stop() { request(nullptr, art::SND_NONE); }
uint8_t current() { return nowPlaying; }
void setVolume(float volume) { gain = volume; }

}  // namespace audio
