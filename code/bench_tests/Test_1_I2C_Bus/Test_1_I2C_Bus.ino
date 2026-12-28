/*
 * Test 1 - I2C bus scan
 * =====================
 *
 * Run this first. It lists every device answering on the I2C bus that the
 * OLED and the DS3231 clock share, and names the ones it expects:
 *     0x3C  SSD1306 OLED
 *     0x68  DS3231 real-time clock
 *     0x57  AT24C32 EEPROM on the DS3231 module (fine to see, not used)
 * It rescans every 3 s, so you can wiggle wires and watch.
 *
 * WIRING (both modules on the same two wires, both from 3V3)
 *     SDA -> GPIO6      SCL -> GPIO7      VCC -> 3V3      GND -> GND
 *
 * IF NOTHING IS FOUND
 *   - SDA and SCL swapped is the usual cause: swap them and try again.
 *   - Check 3V3 and GND reach both modules.
 *   - Both modules have pull-up resistors already; you do not need more.
 *
 * ARDUINO IDE: Board "ESP32C3 Dev Module", USB CDC On Boot "Enabled",
 * Serial Monitor at 115200.
 */

#include <Wire.h>

const uint8_t PIN_I2C_SDA = 6;
const uint8_t PIN_I2C_SCL = 7;

const char *nameFor(uint8_t address) {
    switch (address) {
        case 0x3C: return "SSD1306 OLED";
        case 0x3D: return "SSD1306 OLED (address jumper set to 0x3D: change the firmware or the jumper)";
        case 0x68: return "DS3231 real-time clock";
        case 0x57: return "AT24C32 EEPROM on the clock module (not used)";
        default:   return "unknown device";
    }
}

void scan() {
    bool oled = false, rtc = false;
    int found = 0;
    Serial.println("Scanning 0x08 to 0x77...");
    for (uint8_t a = 0x08; a <= 0x77; a++) {
        Wire.beginTransmission(a);
        uint8_t err = Wire.endTransmission();
        if (err == 0) {
            Serial.printf("  0x%02X  %s\n", a, nameFor(a));
            found++;
            if (a == 0x3C) oled = true;
            if (a == 0x68) rtc = true;
        } else if (err == 4) {
            Serial.printf("  0x%02X  error on the bus (wiring fault?)\n", a);
        }
    }
    Serial.printf("%d device(s).  OLED: %s   DS3231: %s\n", found, oled ? "OK" : "MISSING", rtc ? "OK" : "MISSING");
    if (found == 0) Serial.println("Nothing answered: check SDA/SCL are not swapped, and 3V3/GND reach the modules.");
    if (oled && rtc) Serial.println("PASS: both I2C parts are there.");
    Serial.println();
}

void setup() {
    Serial.begin(115200);
    uint32_t waitStart = millis();
    while (!Serial && millis() - waitStart < 2000) delay(10);

    Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
    Wire.setClock(100000);           // slow and forgiving for a first test
    Serial.printf("\nI2C scan on SDA GPIO%d, SCL GPIO%d\n", PIN_I2C_SDA, PIN_I2C_SCL);
}

void loop() {
    scan();
    delay(3000);
}
