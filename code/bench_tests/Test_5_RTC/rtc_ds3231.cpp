// rtc_ds3231.cpp - just enough of the DS3231 real-time clock
#include <Arduino.h>
#include <Wire.h>
#include "rtc_ds3231.h"

namespace rtc {

static const uint8_t REG_TIME = 0x00;     // 7 registers: s, m, h, weekday, date, month, year
static const uint8_t REG_CONTROL = 0x0E;
static const uint8_t REG_STATUS = 0x0F;
static const uint8_t REG_TEMP = 0x11;

static uint8_t fromBcd(uint8_t v) { return (v & 0x0F) + 10 * (v >> 4); }
static uint8_t toBcd(uint8_t v) { return (uint8_t)(((v / 10) << 4) | (v % 10)); }

static bool readRegs(uint8_t reg, uint8_t *out, uint8_t count) {
    Wire.beginTransmission(ADDRESS);
    Wire.write(reg);
    if (Wire.endTransmission(false) != 0) return false;
    if (Wire.requestFrom(ADDRESS, count) != count) return false;
    for (uint8_t i = 0; i < count; i++) out[i] = Wire.read();
    return true;
}

static bool writeReg(uint8_t reg, uint8_t value) {
    Wire.beginTransmission(ADDRESS);
    Wire.write(reg);
    Wire.write(value);
    return Wire.endTransmission() == 0;
}

bool present() {
    Wire.beginTransmission(ADDRESS);
    return Wire.endTransmission() == 0;
}

bool read(clk::DateTime &out) {
    uint8_t r[7];
    if (!readRegs(REG_TIME, r, 7)) return false;
    clk::DateTime t;
    t.second = fromBcd(r[0] & 0x7F);
    t.minute = fromBcd(r[1] & 0x7F);
    if (r[2] & 0x40) {
        // 12-hour mode (only if something else set it): convert
        int h = fromBcd(r[2] & 0x1F) % 12;
        t.hour = h + ((r[2] & 0x20) ? 12 : 0);
    } else {
        t.hour = fromBcd(r[2] & 0x3F);
    }
    t.day = fromBcd(r[4] & 0x3F);
    t.month = fromBcd(r[5] & 0x1F);
    t.year = 2000 + fromBcd(r[6]);
    if (!clk::valid(t)) return false;
    out = t;
    return true;
}

bool write(const clk::DateTime &t) {
    if (!clk::valid(t)) return false;
    int weekday = clk::weekday(clk::toSeconds(t));          // 0 = Sunday
    Wire.beginTransmission(ADDRESS);
    Wire.write(REG_TIME);
    Wire.write(toBcd(t.second));
    Wire.write(toBcd(t.minute));
    Wire.write(toBcd(t.hour));                              // bit 6 clear = 24-hour mode
    Wire.write(toBcd(weekday + 1));                         // 1..7
    Wire.write(toBcd(t.day));
    Wire.write(toBcd(t.month));                             // century bit clear
    Wire.write(toBcd(t.year - 2000));
    if (Wire.endTransmission() != 0) return false;

    uint8_t v;
    if (readRegs(REG_CONTROL, &v, 1)) writeReg(REG_CONTROL, v & ~0x80);   // EOSC clear: keep running on battery
    if (readRegs(REG_STATUS, &v, 1)) writeReg(REG_STATUS, v & ~0x80);     // clear OSF ("lost power")
    return true;
}

bool lostPower() {
    uint8_t v;
    return readRegs(REG_STATUS, &v, 1) && (v & 0x80);
}

bool temperature(float &celsius) {
    uint8_t r[2];
    if (!readRegs(REG_TEMP, r, 2)) return false;
    celsius = (int8_t)r[0] + (r[1] >> 6) * 0.25f;
    return true;
}

}  // namespace rtc
