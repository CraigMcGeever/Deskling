/*
 * Test 6 - MAX98357A amplifier and speaker
 * ========================================
 *
 * Plays, in order:
 *   1. A 1 kHz beep, 0.5 s       is anything coming out at all?
 *   2. A sweep 300 Hz to 6 kHz   the 28 mm speaker is quiet below ~500 Hz
 *   3. Every sound in the firmware, with its name, 1 s apart
 * then waits for commands. The sounds are synthesised exactly as in the
 * full firmware (and the simulator), so this is what the stand will sound
 * like.
 *
 * SERIAL COMMANDS (any line ending)
 *     0 .. 40    play one sound (l lists them)
 *     a          play them all again
 *     b / w      beep / sweep
 *     + / -      volume up / down (0.05 steps, 0.5 at most)
 *     s          stop
 *
 * WIRING
 *     MAX98357A BCLK -> GPIO3     VIN -> 5V   (5 V gives the most headroom)
 *     MAX98357A LRC  -> GPIO4     GND -> GND
 *     MAX98357A DIN  -> GPIO5     SD and GAIN unconnected (on, 9 dB)
 *     Speaker to the amp's + and - terminals. Never connect either
 *     speaker wire to GND: the outputs are bridged.
 *
 * IF IT IS SILENT: check VIN and GND first, then BCLK/LRC swapped.
 * IF IT BUZZES OR CRACKLES: turn the volume down with -, keep the speaker
 * wires away from the I2S wires, and give the amp its own GND wire back
 * to the board.
 *
 * ARDUINO IDE: Board "ESP32C3 Dev Module", USB CDC On Boot "Enabled",
 * Serial Monitor at 115200. No libraries beyond the ESP32 core.
 */

#include <Arduino.h>
#include "assets.h"
#include "audio.h"
#include "synth.h"

const uint8_t PIN_I2S_BCLK = 3;
const uint8_t PIN_I2S_LRC  = 4;
const uint8_t PIN_I2S_DIN  = 5;
float volume = 0.3f;                        // same as FullVersion/config.h

// Test sounds, written the same way as the firmware's
static const art::Seg BEEP_SEGS[] = { { 1000, 1000, 500, art::WAVE_TRIANGLE, 7, 0, 0 } };
static const art::SoundDef BEEP = { "1 kHz beep", BEEP_SEGS, 1, false };
static const art::Seg SWEEP_SEGS[] = {
    { 300, 1200, 1000, art::WAVE_TRIANGLE, 7, 0, 0 },
    { 1200, 6000, 1000, art::WAVE_TRIANGLE, 7, 0, 0 },
};
static const art::SoundDef SWEEP = { "sweep 300 Hz - 6 kHz", SWEEP_SEGS, 2, false };

int playAllNext = -1;                       // next sound in the play-everything run, -1 = off
unsigned long nextAt = 0;
char cmd[16];
uint8_t cmdLen = 0;
unsigned long lastCharMs = 0;

void playOne(int id) {
    if (id < 0 || id >= art::SOUND_COUNT) return;
    Serial.printf("  %2d  %-22s %4lu ms%s\n", id, art::SOUNDS[id].label, (unsigned long)snd::lengthMs(id),
                  art::SOUNDS[id].loop ? " (repeats until stopped)" : "");
    audio::play(id);
}

void listSounds() {
    for (int i = 0; i < art::SOUND_COUNT; i++) Serial.printf("  %2d  %s\n", i, art::SOUNDS[i].label);
}

void runCommand() {
    cmd[cmdLen] = '\0';
    cmdLen = 0;
    if (!cmd[0]) return;
    if (isdigit((unsigned char)cmd[0])) {
        playAllNext = -1;
        playOne(atoi(cmd));
        return;
    }
    switch (cmd[0]) {
        case 'a': playAllNext = 0; nextAt = 0; Serial.println("All sounds:"); break;
        case 'b': playAllNext = -1; Serial.println("1 kHz beep"); audio::playDef(&BEEP); break;
        case 'w': playAllNext = -1; Serial.println("Sweep"); audio::playDef(&SWEEP); break;
        case 's': playAllNext = -1; audio::stop(); break;
        case 'l': listSounds(); break;
        case '+':
        case '-':
            volume += cmd[0] == '+' ? 0.05f : -0.05f;
            if (volume > 0.5f) volume = 0.5f;
            if (volume < 0.05f) volume = 0.05f;
            audio::setVolume(volume);
            Serial.printf("Volume %.2f\n", volume);
            break;
        default: Serial.println("Commands: 0-40, a, b, w, s, l, +, -"); break;
    }
}

void setup() {
    Serial.begin(115200);
    unsigned long waitStart = millis();
    while (!Serial && millis() - waitStart < 2000) delay(10);

    Serial.println("\nSpeaker test");
    if (!audio::begin(PIN_I2S_BCLK, PIN_I2S_LRC, PIN_I2S_DIN, volume)) {
        Serial.println("FAIL: I2S did not start");
        return;
    }
    Serial.println("1. 1 kHz beep");
    audio::playDef(&BEEP);
    delay(900);
    Serial.println("2. Sweep, 300 Hz to 6 kHz");
    audio::playDef(&SWEEP);
    delay(2400);
    Serial.println("3. Every firmware sound:");
    playAllNext = 0;
}

void loop() {
    while (Serial.available() > 0) {
        char ch = Serial.read();
        lastCharMs = millis();
        if (ch == '\n' || ch == '\r') runCommand();
        else if (cmdLen < sizeof(cmd) - 1) cmd[cmdLen++] = ch;
    }
    if (cmdLen > 0 && millis() - lastCharMs > 300) runCommand();

    // Play everything, one after another, 1 s apart. The alarm repeats,
    // so it gets 3 s and is then stopped.
    if (playAllNext >= 0 && millis() >= nextAt && audio::current() == art::SND_NONE) {
        if (playAllNext >= art::SOUND_COUNT) {
            playAllNext = -1;
            Serial.println("Done. Commands: 0-40 play one, a all, b beep, w sweep, + / - volume, s stop, l list");
        } else {
            playOne(playAllNext);
            uint32_t len = art::SOUNDS[playAllNext].loop ? 3000 : snd::lengthMs(playAllNext);
            nextAt = millis() + len + 1000;
            if (art::SOUNDS[playAllNext].loop) {
                delay(3000);
                audio::stop();
            }
            playAllNext++;
        }
    }
    delay(5);
}
