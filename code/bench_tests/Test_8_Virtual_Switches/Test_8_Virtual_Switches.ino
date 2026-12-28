/*
 * Test 8 - the whole stand, with only the screen and the touchpad
 * ================================================================
 *
 * Runs exactly the same behaviour as FullVersion (the same device, face
 * and animation code), but needs only the OLED and the TTP223:
 *
 *   - The three three-position switches are typed instead: a switch number
 *     and u (up), m (middle) or d (down), then Enter, e.g. 3d. The switch
 *     animation plays and the new positions are printed. A jump from up to
 *     down passes through the middle, like the real lever. Nothing is read
 *     from the switch pins.
 *   - There is no speaker: every sound the stand would make is printed,
 *     like "[sound] Smiley". Switch 2 down (MUTE) silences them, as it would.
 *   - There is no DS3231: the clock starts at the time this sketch was
 *     compiled and keeps going while it is powered. Set it with the t
 *     command, or by holding on the clock screen (Time mode).
 *   - The minigames' best scores are kept only until power-off here.
 *
 * The switches start where the simulator starts them:
 *   1 Animations: middle (ANIM ONLY)   2 Sound & alarm: middle (SOUND ONLY)
 *   3 Mode: up (FACES)
 *
 * TRY THIS
 *   tap the pad            next face          hold 0.8 s     that face's chirp
 *   3m                     Time mode          tap            clock -> alarm -> photos
 *   hold on the clock      set time and date  hold on alarm  set the alarm
 *   hold on photos         open the folder    tap            next photo
 *   3d                     the games menu     tap / hold     next game / play
 *   2u, then r             arm and ring the alarm (tap snoozes, hold stops it)
 *   t 2026-11-17 22:59:50  goodnight 10 s later; t ... 06:59:50 for good morning
 *   e  or  e0 .. e10       the 18:00 surprise (e on its own picks one at random)
 *   Secret codes: hold the pad with one hand and move one switch four
 *   times within 6 s with the other (Enter after each), then let go:
 *     1u 1m 1u 1m   the birthday sequence
 *     2u 2m 2u 2m   a random message
 *     3m 3u 3m 3u   a random 18:00 animation
 *
 * WIRING
 *     OLED SDA -> GPIO6   OLED SCL -> GPIO7   VCC -> 3V3   GND -> GND
 *     TTP223 I/O -> GPIO10                    VCC -> 3V3   GND -> GND
 *
 * ARDUINO IDE: Board "ESP32C3 Dev Module", USB CDC On Boot "Enabled",
 * library "U8g2 by oliver", Serial Monitor at 115200 with "Newline" (any
 * line ending works; with none, commands act 0.3 s after you stop typing).
 *
 * The device files here are copies of FullVersion's. If you change one
 * there, copy it across.
 */

#include <Arduino.h>
#include <U8g2lib.h>
#include <Wire.h>

#include "assets.h"
#include "clock_time.h"
#include "device.h"

// ---- Pins (same as FullVersion/config.h) ------------------------------------
const uint8_t  PIN_I2C_SDA = 6;
const uint8_t  PIN_I2C_SCL = 7;
const uint32_t I2C_HZ      = 400000;
const uint8_t  PIN_TOUCH   = 10;
const uint32_t TOUCH_DEBOUNCE_MS = 30;

// ---- Virtual switches -----------------------------------------------------------
uint8_t levers[dev::LEVER_COUNT] = { dev::POS_MID, dev::POS_MID, dev::POS_UP };

// ---- Display -----------------------------------------------------------------------
U8G2_SSD1306_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, U8X8_PIN_NONE, PIN_I2C_SCL, PIN_I2C_SDA);
static uint8_t lastSent[face::BUF_BYTES];
static bool haveSent = false;
static uint32_t lastFrameMs = 0;

// ---- Clock: software only, from the upload time ------------------------------------
static clk::Seconds clockBase = 0;
static uint32_t clockBaseMs = 0;

static clk::Seconds localNow(uint32_t now) { return clockBase + (now - clockBaseMs) / 1000; }

static void setClock(clk::Seconds local, uint32_t now) {
    clockBase = local;
    clockBaseMs = now;
}

// ---- Pretend speaker: prints each sound and remembers how long it lasts --------------
static uint8_t soundId = art::SND_NONE;
static uint32_t soundEndsMs = 0;

static uint32_t soundLength(uint8_t id) {
    uint32_t ms = 0;
    for (int i = 0; i < art::SOUNDS[id].count; i++) ms += art::SOUNDS[id].segs[i].ms;
    return ms;
}

// ---- Touchpad -------------------------------------------------------------------------
static bool touchStable = false, touchRaw = false;
static uint32_t touchChangedAt = 0;

// ---- Serial console ------------------------------------------------------------------------
static char cmd[48];
static uint8_t cmdLen = 0;
static uint32_t lastCharMs = 0;


// =========================================================================
// Callbacks for the device logic
// =========================================================================
static void halPlay(uint8_t id) {
    soundId = id;
    soundEndsMs = millis() + soundLength(id);
    Serial.printf("           [sound] %s%s\n", art::SOUNDS[id].label, art::SOUNDS[id].loop ? " (repeats until stopped)" : "");
}

static void halStop() {
    if (soundId == art::SND_ALARM) Serial.println("           [sound] alarm sound stops");
    soundId = art::SND_NONE;
}

static uint8_t halCurrent() {
    if (soundId != art::SND_NONE && !art::SOUNDS[soundId].loop && (int32_t)(millis() - soundEndsMs) >= 0) soundId = art::SND_NONE;
    return soundId;
}

static long halRandom(long lo, long hi) { return random(lo, hi); }

static void halLog(const char *tag, const char *text) {
    clk::DateTime t = clk::fromSeconds(localNow(millis()));
    Serial.printf("[%02d:%02d:%02d] %-6s %s\n", t.hour, t.minute, t.second, tag, text);
}

static void halClockSaved(clk::Seconds local) { setClock(local, millis()); }


// =========================================================================
// Console
// =========================================================================
static void printSwitches() {
    Serial.print("Switches:");
    for (int i = 0; i < dev::LEVER_COUNT; i++) {
        Serial.printf("  %d %s %s (%s)", i + 1, dev::LEVER_NAMES[i], dev::POS_NAMES[levers[i]], dev::POS_LABELS[i][levers[i]]);
    }
    Serial.println();
}

static void printHelp() {
    Serial.println();
    Serial.println("Test 8: the whole stand with virtual switches. Commands (then Enter):");
    Serial.println("  1u 1m 1d             switch 1 Animations: up ANIM + RANDOM, middle ANIM ONLY, down ALL OFF");
    Serial.println("  2u 2m 2d             switch 2 Sound & alarm: up SOUND + ALARM, middle SOUND ONLY, down MUTE");
    Serial.println("  3u 3m 3d             switch 3 Mode: up FACES, middle TIME, down GAMES");
    Serial.println("  tap / hold           press the touchpad without touching it");
    Serial.println("  s                    status");
    Serial.println("  t 2026-11-17 18:30   set the clock (seconds optional)");
    Serial.println("  a 06:45              set the alarm (switch 2 up arms it)");
    Serial.println("  e                    18:00 random event now");
    Serial.println("  e0 .. e10            a chosen one:");
    for (int i = 0; i < dev::POOL_COUNT; i++) Serial.printf("                         e%d %s\n", i, dev::POOL_NAMES[i]);
    Serial.println("  m / n                good morning / goodnight now");
    Serial.println("  r                    ring the alarm now");
    Serial.println("  b                    birthday sequence (or: hold the pad and type 1u, 1m, 1u, 1m)");
    Serial.println("                       hold the pad + 2u 2m 2u 2m: a random message; 3m 3u 3m 3u: a random animation");
    Serial.println("  reset scores         clear the minigames' best scores");
    Serial.println("  h                    this help");
    Serial.println();
}

static void printStatus() {
    char text[200];
    dev::statusLine(text, sizeof(text));
    Serial.println(text);
    printSwitches();
}

static void runCommand(char *line, uint32_t now) {
    while (*line == ' ') line++;
    size_t len = strlen(line);
    while (len && line[len - 1] == ' ') line[--len] = '\0';
    if (!len) return;
    char c = line[0];
    const char *arg = line + 1;
    while (*arg == ' ') arg++;

    static const char POS_KEYS[] = "umd";                // up, middle, down
    const char *pos = len == 2 && c >= '1' && c <= '3' ? strchr(POS_KEYS, line[1]) : nullptr;
    if (pos) {
        int i = c - '1';
        levers[i] = (uint8_t)(pos - POS_KEYS);
        Serial.printf("Switch %d (%s) -> %s: %s\n", i + 1, dev::LEVER_NAMES[i], dev::POS_NAMES[levers[i]],
                      dev::POS_LABELS[i][levers[i]]);
        dev::leverMoved(i, levers[i], now);
        printSwitches();
    } else if (len == 1 && c >= '1' && c <= '5') {
        Serial.println("The stand now has three three-position switches: type 1u, 1m, 1d, 2u ... 3d (h for help)");
    } else if (!strcmp(line, "reset scores")) {
        dev::resetBestScores();
    } else if (!strcmp(line, "tap")) {
        dev::padDown(now);
        dev::padUp(now + 100);
    } else if (!strcmp(line, "hold")) {
        dev::padDown(now - dev::HOLD_MS - 1);    // already held long enough
        dev::update(now, localNow(now));
        dev::padUp(now);
    } else if (c == 's' && len == 1) {
        printStatus();
    } else if (c == 't') {
        clk::DateTime t;
        if (clk::parse(arg, t)) {
            setClock(clk::toSeconds(t), now);
            dev::setClock(localNow(now), now);
        } else {
            Serial.println("Use: t 2026-11-17 18:30:00");
        }
    } else if (c == 'a') {
        int h, m;
        if (sscanf(arg, "%d:%d", &h, &m) == 2 && h >= 0 && h < 24 && m >= 0 && m < 60) dev::setAlarm(h, m);
        else Serial.println("Use: a 06:45");
    } else if (c == 'e') {
        dev::runRandomEvent(now, isdigit((unsigned char)line[1]) ? atoi(line + 1) : -1);
    } else if (c == 'm' && len == 1) {
        dev::runGreeting(true, now);
    } else if (c == 'n' && len == 1) {
        dev::runGreeting(false, now);
    } else if (c == 'r' && len == 1) {
        dev::ringAlarmNow(now);
    } else if (c == 'b' && len == 1) {
        dev::startBirthday(now);
    } else if (c == 'h' || c == '?') {
        printHelp();
    } else {
        Serial.println("Type h for help");
    }
}

// Never blocks. Acts on Enter, or 300 ms after the last character.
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

// TTP223: HIGH while touched. A new level counts once it has held for 30 ms.
static void pollTouch(uint32_t now) {
    bool reading = digitalRead(PIN_TOUCH) == HIGH;
    if (reading != touchRaw) {
        touchRaw = reading;
        touchChangedAt = now;
    }
    if (touchRaw != touchStable && now - touchChangedAt >= TOUCH_DEBOUNCE_MS) {
        touchStable = touchRaw;
        if (touchStable) dev::padDown(now);
        else dev::padUp(now);
    }
}


// =========================================================================
// setup / loop
// =========================================================================
void setup() {
    Serial.begin(115200);
    uint32_t waitStart = millis();
    while (!Serial && millis() - waitStart < 2000) delay(10);
    randomSeed(esp_random());

    pinMode(PIN_TOUCH, INPUT);
    delay(5);
    touchStable = touchRaw = digitalRead(PIN_TOUCH) == HIGH;   // a finger already down is ignored until lifted

    Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
    Wire.setClock(I2C_HZ);
    u8g2.setBusClock(I2C_HZ);
    u8g2.begin();
    Wire.beginTransmission(0x3C);
    bool oled = Wire.endTransmission() == 0;

    uint32_t now = millis();
    setClock(clk::toSeconds(clk::compileTime(__DATE__, __TIME__)), now);

    dev::Hal hal = { halPlay, halStop, halCurrent, halRandom, halLog, nullptr, halClockSaved, nullptr };
    dev::begin(hal, levers, now, localNow(now), 6, 45);

    printHelp();
    if (!oled) Serial.printf("WARNING: no OLED at 0x3C on SDA GPIO%d / SCL GPIO%d. Run Test_2_OLED.\n", PIN_I2C_SDA, PIN_I2C_SCL);
    Serial.printf("Touchpad on GPIO%d reads %s (should be LOW with no finger on it).\n", PIN_TOUCH, touchRaw ? "HIGH" : "LOW");
    Serial.println("No speaker or clock module needed: sounds are printed, the clock starts at the upload time.");
    printStatus();
    Serial.println();
}

void loop() {
    uint32_t now = millis();

    readSerial(now);
    pollTouch(now);
    dev::update(now, localNow(now));

    if (now - lastFrameMs >= dev::FRAME_MS) {
        lastFrameMs = now;
        uint8_t *buf = u8g2.getBufferPtr();
        face::Canvas screen(buf);
        dev::render(screen, now);
        if (!haveSent || memcmp(buf, lastSent, sizeof(lastSent)) != 0) {
            u8g2.sendBuffer();
            memcpy(lastSent, buf, sizeof(lastSent));
            haveSent = true;
        }
    }
}
