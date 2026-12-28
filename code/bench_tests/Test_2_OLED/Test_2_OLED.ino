/*
 * Test 2 - OLED display (SSD1306, 128x64, I2C)
 * ============================================
 *
 * Cycles through four test screens, 3 s each, and reports the speed:
 *   1. Every pixel on      look for dead pixels or dark rows
 *   2. Frame and text      the edges should just touch the border
 *   3. Checkerboard        fine pattern: shows any smearing or noise
 *   4. Bouncing ball       animation speed, as the face firmware draws
 * During the ball it prints the time to send one frame. The face needs
 * draw + send under 33 ms for 30 fps; sending is about 23 ms at 400 kHz.
 *
 * WIRING
 *     OLED SDA -> GPIO6      OLED VCC -> 3V3
 *     OLED SCL -> GPIO7      OLED GND -> GND
 *
 * A yellow/blue module shows the top 16 rows in yellow: that is normal.
 *
 * ARDUINO IDE: Board "ESP32C3 Dev Module", USB CDC On Boot "Enabled",
 * library "U8g2 by oliver", Serial Monitor at 115200.
 */

#include <Wire.h>
#include <U8g2lib.h>

const uint8_t PIN_I2C_SDA = 6;
const uint8_t PIN_I2C_SCL = 7;
const uint32_t I2C_HZ = 400000;

U8G2_SSD1306_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, U8X8_PIN_NONE, PIN_I2C_SCL, PIN_I2C_SDA);

const uint32_t SCREEN_MS = 3000;
int screen = 0;
uint32_t screenStart = 0;

// Ball state and timing for screen 4
float bx = 20, by = 20, vx = 2.3f, vy = 1.6f;
uint32_t frames = 0, sendUs = 0;

void drawFull() {
    u8g2.clearBuffer();
    u8g2.drawBox(0, 0, 128, 64);
    u8g2.sendBuffer();
}

void drawFrameAndText() {
    u8g2.clearBuffer();
    u8g2.drawFrame(0, 0, 128, 64);
    u8g2.setFont(u8g2_font_6x10_tr);
    u8g2.drawStr(6, 14, "OLED test");
    u8g2.drawStr(6, 28, "SDA GPIO6, SCL GPIO7");
    u8g2.drawStr(6, 42, "I2C address 0x3C");
    u8g2.drawStr(6, 56, "All four edges lit?");
    u8g2.sendBuffer();
}

void drawChecker() {
    u8g2.clearBuffer();
    for (int y = 0; y < 64; y++)
        for (int x = (y & 1); x < 128; x += 2) u8g2.drawPixel(x, y);
    u8g2.sendBuffer();
}

void drawBall() {
    bx += vx;
    by += vy;
    if (bx < 6 || bx > 121) vx = -vx;
    if (by < 6 || by > 57) vy = -vy;
    u8g2.clearBuffer();
    u8g2.drawFrame(0, 0, 128, 64);
    u8g2.drawDisc((int)bx, (int)by, 6);
    uint32_t t0 = micros();
    u8g2.sendBuffer();
    sendUs += micros() - t0;
    frames++;
}

void startScreen(int s) {
    screen = s;
    screenStart = millis();
    static const char *const NAMES[4] = { "every pixel on", "frame and text", "checkerboard", "bouncing ball" };
    Serial.printf("Screen %d: %s\n", s + 1, NAMES[s]);
    if (s == 0) drawFull();
    if (s == 1) drawFrameAndText();
    if (s == 2) drawChecker();
    if (s == 3) { frames = 0; sendUs = 0; }
}

void setup() {
    Serial.begin(115200);
    uint32_t waitStart = millis();
    while (!Serial && millis() - waitStart < 2000) delay(10);

    u8g2.setBusClock(I2C_HZ);
    u8g2.begin();
    Wire.beginTransmission(0x3C);
    if (Wire.endTransmission() != 0) {
        Serial.println("\nFAIL: nothing at 0x3C. Run Test_1_I2C_Bus, check SDA/SCL and power.");
    } else {
        Serial.println("\nOLED found at 0x3C.");
    }
    startScreen(0);
}

void loop() {
    uint32_t now = millis();
    if (screen == 3) {
        drawBall();
        delay(5);
    }
    if (now - screenStart >= SCREEN_MS) {
        if (screen == 3 && frames) {
            float sendMs = sendUs / 1000.0f / frames;
            Serial.printf("  %lu frames in %lu ms: %.1f fps, sending takes %.1f ms a frame%s\n",
                          (unsigned long)frames, (unsigned long)(now - screenStart), frames * 1000.0f / (now - screenStart),
                          sendMs, sendMs < 30 ? "  (PASS: fast enough for 30 fps)" : "  (slow: check I2C_HZ)");
        }
        startScreen((screen + 1) % 4);
    }
}
