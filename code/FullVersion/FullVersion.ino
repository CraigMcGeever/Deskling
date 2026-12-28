/*
 * FullVersion - the makeup stand's complete firmware
 * ==================================================
 *
 * Everything the OLED Face Simulator (v10) does, on the real hardware:
 *   - Faces mode: 19 animated expressions; tap for the next, hold 0.8 s
 *     for that face's chirp
 *   - Time mode: clock (hold to set the time and date), alarm (hold to
 *     set it) and a photos folder
 *   - Games mode: Flight, Stack and Robo Run, with best scores kept in flash
 *   - 07:00 good morning, 18:00 random surprise, 23:00 goodnight, night rules
 *   - Alarm with snooze (tap) and stop (hold)
 *   - Three three-position switches (animations, sound & alarm, mode); each
 *     step plays its own transition animation with a lever marker
 *   - Random expressions (switch 1 up): a new face about once a minute
 *   - Secret codes: hold the pad, move one switch four times within 6 s,
 *     let go. Switch 1: the birthday sequence. Switch 2: a random message.
 *     Switch 3: a random 18:00 animation.
 *   - Synthesised sounds through the MAX98357A (no audio files)
 *
 * The drawing, sound, game and behaviour code is a port of the simulator,
 * checked against it on a PC: the frames match pixel for pixel and the
 * sounds sample for sample. This file only connects it to the hardware.
 *
 * HARDWARE (pins in config.h)
 *   ESP32-C3 Super Mini, SSD1306 128x64 OLED (I2C), DS3231 RTC (I2C),
 *   TTP223 touchpad, MAX98357A amp + 28 mm 8 ohm speaker,
 *   3 MTS-103 ON-OFF-ON toggles
 *
 * ARDUINO IDE SETTINGS
 *   Board:            ESP32C3 Dev Module
 *   USB CDC On Boot:  Enabled   <-- required: switch 2 uses the UART pins
 *   Library:          U8g2 by oliver (Library Manager). Nothing else.
 *   Serial Monitor:   115200, any line ending
 *
 * SERIAL CONSOLE (type h for the list). Handy for trying everything
 * without waiting for 07:00:
 *   s                     status
 *   t 2026-11-15 18:30    set the clock (UK local time)
 *   a 06:45               set the alarm
 *   e  /  e0 .. e10       18:00 event now (random, or a chosen one)
 *   m  /  n               good morning / goodnight now
 *   r                     ring the alarm now
 *   b                     birthday sequence
 *   tap  /  hold          press the touchpad
 *   reset scores          clear the minigames' best scores
 */

#include <Arduino.h>
#include <Preferences.h>
#include <U8g2lib.h>
#include <Wire.h>

#include "audio.h"
#include "clock_time.h"
#include "config.h"
#include "device.h"
#include "levers.h"
#include "rtc_ds3231.h"

// ---- Display ----------------------------------------------------------------
// Full-buffer mode: the whole 1 KB frame lives in RAM, the drawing code
// writes straight into it and sendBuffer() ships it in one go.
U8G2_SSD1306_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, U8X8_PIN_NONE, PIN_I2C_SCL, PIN_I2C_SDA);
static uint8_t lastSent[face::BUF_BYTES];     // only send frames that changed
static bool haveSent = false;
static uint32_t lastFrameMs = 0;

// ---- Clock ------------------------------------------------------------------------
static bool rtcOk = false;
static clk::Seconds rtcSeconds = 0;           // as the RTC keeps it (GMT if UK_SUMMER_TIME)
static uint32_t rtcReadAtMs = 0;              // millis() when rtcSeconds was read
static uint32_t lastRtcPollMs = 0;

// ---- Alarm time and best scores, kept in flash ---------------------------------------
static Preferences prefs;
static const char *const BEST_KEYS[game::GAME_COUNT] = { "best0", "best1", "best2" };

// ---- Inputs --------------------------------------------------------------------------
struct Debounced {
    bool stable;
    bool raw;
    uint32_t changedAt;
};
static Debounced touchIn;

static LeverReader leverIn[dev::LEVER_COUNT];   // levers.h

// ---- Serial console --------------------------------------------------------------------
static char cmd[48];
static uint8_t cmdLen = 0;
static uint32_t lastCharMs = 0;


// =========================================================================
// Clock
// =========================================================================

// Local wall-clock time now
static clk::Seconds localNow(uint32_t now) {
    clk::Seconds base = rtcSeconds + (now - rtcReadAtMs) / 1000;
    return UK_SUMMER_TIME ? clk::gmtToUk(base) : base;
}

// Re-reads the RTC a few times a second; if a read fails, millis() carries on
static void pollRtc(uint32_t now) {
    if (!rtcOk || now - lastRtcPollMs < 250) return;
    lastRtcPollMs = now;
    clk::DateTime t;
    if (rtc::read(t)) {
        rtcSeconds = clk::toSeconds(t);
        rtcReadAtMs = now;
    }
}

// Stores a local wall-clock time in the RTC (as GMT if UK_SUMMER_TIME)
static void writeClock(clk::Seconds local, uint32_t now) {
    clk::Seconds s = UK_SUMMER_TIME ? clk::ukToGmt(local) : local;
    rtcSeconds = s;
    rtcReadAtMs = now;
    if (rtcOk && !rtc::write(clk::fromSeconds(s))) Serial.println("Could not write the DS3231");
}

// Sets the clock from the serial console
static void setLocalTime(const clk::DateTime &local, uint32_t now) {
    writeClock(clk::toSeconds(local), now);
    dev::setClock(localNow(now), now);
}

static void startClock(uint32_t now) {
    rtcOk = rtc::present();
    clk::DateTime t;
    if (rtcOk && !rtc::lostPower() && rtc::read(t)) {
        rtcSeconds = clk::toSeconds(t);
        rtcReadAtMs = now;
        return;
    }
    // No RTC, or it lost its time: start from when this sketch was compiled
    clk::DateTime built = clk::compileTime(__DATE__, __TIME__);
    clk::Seconds s = clk::toSeconds(built);
    if (UK_SUMMER_TIME) s = clk::ukToGmt(s);
    rtcSeconds = s;
    rtcReadAtMs = now;
    if (rtcOk) {
        rtc::write(clk::fromSeconds(s));
        Serial.println("DS3231 had lost the time (flat or missing coin cell?). Set it to the upload time;");
        Serial.println("correct it with: t YYYY-MM-DD HH:MM:SS");
    } else {
        Serial.printf("No DS3231 at 0x68 on SDA GPIO%d / SCL GPIO%d. Running on the upload time,\n", PIN_I2C_SDA, PIN_I2C_SCL);
        Serial.println("which resets at every power cut. Run bench_tests/Test_5_RTC to check the wiring.");
    }
}


// =========================================================================
// Hardware callbacks for the device logic
// =========================================================================
static void halPlay(uint8_t id) { audio::play(id); }
static void halStop() { audio::stop(); }
static uint8_t halCurrent() { return audio::current(); }
static long halRandom(long lo, long hi) { return random(lo, hi); }

static void halLog(const char *tag, const char *text) {
    clk::DateTime t = clk::fromSeconds(localNow(millis()));
    Serial.printf("[%02d:%02d:%02d] %-6s %s\n", t.hour, t.minute, t.second, tag, text);
}

static void halAlarmSaved(int hour, int minute) {
    prefs.putUChar("alarmH", hour);
    prefs.putUChar("alarmM", minute);
}

// The time and date were set on the clock screen
static void halClockSaved(clk::Seconds local) { writeClock(local, millis()); }

static void halBestSaved(const uint32_t best[game::GAME_COUNT]) {
    for (int i = 0; i < game::GAME_COUNT; i++) prefs.putULong(BEST_KEYS[i], best[i]);
}


// =========================================================================
// Inputs
// =========================================================================

// Accepts a new level once it has held still for `settleMs`.
// Returns true when the stable level changes.
static bool debounce(Debounced &d, bool reading, uint32_t now, uint32_t settleMs) {
    if (reading != d.raw) {
        d.raw = reading;
        d.changedAt = now;
    }
    if (d.raw != d.stable && now - d.changedAt >= settleMs) {
        d.stable = d.raw;
        return true;
    }
    return false;
}

static bool leverUpLow(int i) { return digitalRead(PIN_LEVER_UP[i]) == LOW; }
static bool leverDownLow(int i) { return digitalRead(PIN_LEVER_DOWN[i]) == LOW; }

static bool readTouch() { return digitalRead(PIN_TOUCH) == HIGH; }   // TTP223 default: HIGH while touched

static void pollInputs(uint32_t now) {
    if (debounce(touchIn, readTouch(), now, TOUCH_DEBOUNCE_MS)) {
        if (touchIn.stable) dev::padDown(now);
        else dev::padUp(now);
    }
    // While the pad is held, a switch's middle position counts as quickly as
    // its ends, so every flick of the birthday code registers (levers.h)
    for (int i = 0; i < dev::LEVER_COUNT; i++) {
        uint32_t middleMs = middleSettleMs(i, touchIn.stable);
        if (leverIn[i].update(leverUpLow(i), leverDownLow(i), now, middleMs)) dev::leverMoved(i, leverIn[i].stable, now);
    }
}


// =========================================================================
// Serial console
// =========================================================================
static void printHelp() {
    Serial.println();
    Serial.println("Makeup stand, full version. Commands:");
    Serial.println("  s                    status");
    Serial.println("  t 2026-11-15 18:30   set the clock (UK local time, seconds optional)");
    Serial.println("  a 06:45              set the alarm (switch 2 up arms it)");
    Serial.println("  e                    18:00 random event now");
    Serial.println("  e0 .. e10            a chosen one:");
    for (int i = 0; i < dev::POOL_COUNT; i++) Serial.printf("                         e%d %s\n", i, dev::POOL_NAMES[i]);
    Serial.println("  m / n                good morning / goodnight now");
    Serial.println("  r                    ring the alarm now");
    Serial.println("  b                    birthday sequence (normally: hold pad + move switch 1 four times)");
    Serial.println("  tap / hold           press the touchpad");
    Serial.println("  reset scores         clear the minigames' best scores");
    Serial.println("  h                    this help");
    Serial.println();
}

static void runCommand(char *line, uint32_t now) {
    while (*line == ' ') line++;
    if (!*line) return;
    char c = line[0];
    const char *arg = line + 1;
    while (*arg == ' ') arg++;

    if (!strcmp(line, "tap")) {
        dev::padDown(now);
        dev::padUp(now + 100);
    } else if (!strcmp(line, "hold")) {
        dev::padDown(now - dev::HOLD_MS - 1);    // already held long enough
        dev::update(now, localNow(now));
        dev::padUp(now);
    } else if (!strcmp(line, "reset scores")) {
        dev::resetBestScores();
    } else if (c == 's' && !line[1]) {
        char text[200];
        dev::statusLine(text, sizeof(text));
        Serial.println(text);
        float temp;
        if (rtcOk && rtc::temperature(temp)) Serial.printf("DS3231 %.2f C%s\n", temp, UK_SUMMER_TIME ? ", keeping GMT" : "");
        if (!rtcOk) Serial.println("No DS3231: clock is running from the upload time");
    } else if (c == 't') {
        clk::DateTime t;
        if (clk::parse(arg, t)) setLocalTime(t, now);
        else Serial.println("Use: t 2026-11-15 18:30:00");
    } else if (c == 'a') {
        int h, m;
        if (sscanf(arg, "%d:%d", &h, &m) == 2 && h >= 0 && h < 24 && m >= 0 && m < 60) dev::setAlarm(h, m);
        else Serial.println("Use: a 06:45");
    } else if (c == 'e') {
        dev::runRandomEvent(now, isdigit((unsigned char)line[1]) ? atoi(line + 1) : -1);
    } else if (c == 'm' && !line[1]) {
        dev::runGreeting(true, now);
    } else if (c == 'n' && !line[1]) {
        dev::runGreeting(false, now);
    } else if (c == 'r' && !line[1]) {
        dev::ringAlarmNow(now);
    } else if (c == 'b' && !line[1]) {
        dev::startBirthday(now);
    } else if (c == 'h' || c == '?') {
        printHelp();
    } else {
        Serial.println("Type h for help");
    }
}

// Never blocks. Acts on Enter, or 300 ms after the last character when
// the Serial Monitor sends no line ending.
static void readSerial(uint32_t now) {
    while (Serial.available() > 0) {
        char ch = Serial.read();
        lastCharMs = now;
        if (ch == '\n' || ch == '\r') {
            cmd[cmdLen] = '\0';
            runCommand(cmd, now);
            cmdLen = 0;
        } else if (cmdLen < sizeof(cmd) - 1) {
            cmd[cmdLen++] = ch;
        }
    }
    if (cmdLen > 0 && now - lastCharMs > 300) {
        cmd[cmdLen] = '\0';
        runCommand(cmd, now);
        cmdLen = 0;
    }
}


// =========================================================================
// setup / loop
// =========================================================================
void setup() {
    Serial.begin(115200);
    uint32_t waitStart = millis();
    while (!Serial && millis() - waitStart < 1500) delay(10);   // never wait forever
    randomSeed(esp_random());

    // Inputs
    pinMode(PIN_TOUCH, INPUT);                                  // the TTP223 drives its pin
    for (int i = 0; i < dev::LEVER_COUNT; i++) {
        pinMode(PIN_LEVER_UP[i], INPUT_PULLUP);
        pinMode(PIN_LEVER_DOWN[i], INPUT_PULLUP);
    }
    delay(5);
    uint32_t now = millis();
    uint8_t levers[dev::LEVER_COUNT];
    for (int i = 0; i < dev::LEVER_COUNT; i++) {
        leverIn[i].begin(leverUpLow(i), leverDownLow(i), now);
        levers[i] = leverIn[i].stable;
    }
    bool touching = readTouch();
    touchIn = { touching, touching, now };                     // a finger already down is ignored until lifted

    // I2C: display and RTC
    Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
    Wire.setClock(I2C_HZ);
    u8g2.setBusClock(I2C_HZ);
    u8g2.begin();
    Wire.beginTransmission(0x3C);
    if (Wire.endTransmission() != 0) {
        Serial.printf("No OLED at 0x3C on SDA GPIO%d / SCL GPIO%d. Run bench_tests/Test_2_OLED.\n", PIN_I2C_SDA, PIN_I2C_SCL);
    }
    startClock(now);

    // Sound
    if (!audio::begin(PIN_I2S_BCLK, PIN_I2S_LRC, PIN_I2S_DIN, VOLUME)) Serial.println("I2S did not start: no sound");

    // Behaviour
    prefs.begin("stand", false);
    int alarmH = prefs.getUChar("alarmH", 6);
    int alarmM = prefs.getUChar("alarmM", 45);
    uint32_t best[game::GAME_COUNT];
    for (int i = 0; i < game::GAME_COUNT; i++) best[i] = prefs.getULong(BEST_KEYS[i], 0);
    dev::Hal hal = { halPlay, halStop, halCurrent, halRandom, halLog, halAlarmSaved, halClockSaved, halBestSaved };
    dev::begin(hal, levers, now, localNow(now), alarmH, alarmM, best);

    printHelp();
    char text[200];
    dev::statusLine(text, sizeof(text));
    Serial.println(text);
}

void loop() {
    uint32_t now = millis();

    readSerial(now);
    pollInputs(now);
    pollRtc(now);
    dev::update(now, localNow(now));

    if (now - lastFrameMs >= dev::FRAME_MS) {
        lastFrameMs = now;
        uint8_t *buf = u8g2.getBufferPtr();
        face::Canvas screen(buf);
        dev::render(screen, now);
        // Static screens (clock, still faces) only go over the bus when they change
        if (!haveSent || memcmp(buf, lastSent, sizeof(lastSent)) != 0) {
            u8g2.sendBuffer();
            memcpy(lastSent, buf, sizeof(lastSent));
            haveSent = true;
        }
    }
}
