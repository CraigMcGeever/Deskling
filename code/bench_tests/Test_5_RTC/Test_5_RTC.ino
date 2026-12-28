/*
 * Test 5 - DS3231 real-time clock
 * ===============================
 *
 * Checks the clock answers, says whether it lost its time (flat or
 * missing coin cell), prints the time every second with the chip's own
 * temperature, and lets you set it. Setting the time here is also the
 * easiest way to set it for the full firmware.
 *
 * The firmware keeps GMT in the DS3231 and adds the hour for British
 * Summer Time itself, so the alarm never drifts when the clocks change.
 * This test does the same: you type UK local time, it stores GMT.
 *
 * SERIAL COMMANDS (any line ending)
 *     t 2026-11-15 18:30:00     set the clock to this UK local time
 *     c                         set it to the time this sketch was compiled
 *     p                         pause / resume the once-a-second print
 *
 * CHECKS
 *   - Unplug the USB for a minute and plug it back in: the time should
 *     carry on, and "lost power" should say no. If it says yes, the coin
 *     cell is flat or missing.
 *   - Compare with your phone after a day: the DS3231 should be within a
 *     second or two.
 *
 * WIRING (shares the I2C bus with the OLED)
 *     SDA -> GPIO6     SCL -> GPIO7     VCC -> 3V3     GND -> GND
 * The HW-084 board has a charging diode for the coin cell, meant for a
 * rechargeable LIR2032. Powered from 3V3 it barely charges anything, so a
 * normal CR2032 is fine here.
 *
 * ARDUINO IDE: Board "ESP32C3 Dev Module", USB CDC On Boot "Enabled",
 * Serial Monitor at 115200.
 */

#include <Arduino.h>
#include <Wire.h>
#include "clock_time.h"
#include "rtc_ds3231.h"

const uint8_t PIN_I2C_SDA = 6;
const uint8_t PIN_I2C_SCL = 7;
const bool UK_SUMMER_TIME = true;          // same as FullVersion/config.h

bool printing = true;
int lastSecond = -1;
char cmd[48];
uint8_t cmdLen = 0;
unsigned long lastCharMs = 0;

void setLocal(const clk::DateTime &local) {
    clk::Seconds s = clk::toSeconds(local);
    if (UK_SUMMER_TIME) s = clk::ukToGmt(s);
    if (rtc::write(clk::fromSeconds(s))) Serial.println("Clock set.");
    else Serial.println("FAIL: could not write the DS3231.");
}

void runCommand() {
    cmd[cmdLen] = '\0';
    cmdLen = 0;
    char *p = cmd;
    while (*p == ' ') p++;
    if (!*p) return;
    if (p[0] == 't') {
        clk::DateTime t;
        if (clk::parse(p + 1 + strspn(p + 1, " "), t)) setLocal(t);
        else Serial.println("Use: t 2026-11-15 18:30:00");
    } else if (p[0] == 'c') {
        setLocal(clk::compileTime(__DATE__, __TIME__));
    } else if (p[0] == 'p') {
        printing = !printing;
    } else {
        Serial.println("Commands: t YYYY-MM-DD HH:MM:SS   c   p");
    }
}

void setup() {
    Serial.begin(115200);
    unsigned long waitStart = millis();
    while (!Serial && millis() - waitStart < 2000) delay(10);

    Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
    Wire.setClock(400000);
    Serial.println("\nDS3231 test");
    if (!rtc::present()) {
        Serial.println("FAIL: nothing at 0x68. Run Test_1_I2C_Bus and check the wiring.");
        return;
    }
    bool lost = rtc::lostPower();
    Serial.printf("DS3231 found. Lost power since it was last set: %s\n", lost ? "YES (set it with t or c)" : "no");
    Serial.println("Commands: t YYYY-MM-DD HH:MM:SS   c (compile time)   p (pause printing)\n");
}

void loop() {
    while (Serial.available() > 0) {
        char ch = Serial.read();
        lastCharMs = millis();
        if (ch == '\n' || ch == '\r') runCommand();
        else if (cmdLen < sizeof(cmd) - 1) cmd[cmdLen++] = ch;
    }
    if (cmdLen > 0 && millis() - lastCharMs > 300) runCommand();

    clk::DateTime t;
    if (!rtc::read(t)) {
        static unsigned long lastWarn = 0;
        if (millis() - lastWarn > 2000) {
            lastWarn = millis();
            Serial.println("FAIL: could not read the DS3231");
        }
        delay(50);
        return;
    }
    if (t.second == lastSecond) {
        delay(20);
        return;
    }
    lastSecond = t.second;
    if (!printing) return;

    static const char *const DAYS[7] = { "Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat" };
    clk::Seconds stored = clk::toSeconds(t);
    clk::Seconds local = UK_SUMMER_TIME ? clk::gmtToUk(stored) : stored;
    clk::DateTime l = clk::fromSeconds(local);
    float temp = 0;
    rtc::temperature(temp);
    Serial.printf("%s %04d-%02d-%02d %02d:%02d:%02d UK %s   (chip holds %02d:%02d:%02d%s)   %.2f C\n",
                  DAYS[clk::weekday(local)], l.year, l.month, l.day, l.hour, l.minute, l.second,
                  UK_SUMMER_TIME && clk::ukSummerTime(stored) ? "BST" : "GMT",
                  t.hour, t.minute, t.second, UK_SUMMER_TIME ? " GMT" : "", temp);
}
