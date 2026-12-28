/*
 * Test 7 - the animated face on the OLED 
 * =====================================================
 *
 * Run after Test_2_OLED. Drives the live face engine on the real display
 * and lets you poke it from the Serial Monitor. The face code (face_engine,
 * expressions, sprites) is the same code FullVersion uses; only this file
 * is test scaffolding. In the full firmware the touchpad and switches
 * replace these commands.
 *
 * COMMANDS (Serial Monitor, any line-ending setting)
 *     1 .. 19   pick an expression, same numbers as the simulator.
 *               Acts on Enter, or 300 ms after the last digit.
 *     b         toggle automatic blinking
 *     g         toggle glancing around (off also re-centres the eyes)
 *     r         toggle random expressions
 *     p         toggle animations (paused = each expression's still pose)
 *     h or ?    print the help menu
 *
 * Every 5 s while animating it prints a timing line, for example
 *     draw 3.1 ms | send 23.4 ms | 29.6 fps
 * draw + send must stay under 33 ms for the full 30 fps.
 *
 * WIRING
 *     OLED SCL  ->  GPIO7      OLED VCC  ->  3V3
 *     OLED SDA  ->  GPIO6      OLED GND  ->  GND
 *   Change PIN_I2C_SCL / PIN_I2C_SDA below if your board is wired
 *   differently. The sketch tells you at startup if it cannot find the
 *   display.
 *
 * ARDUINO IDE SETTINGS
 *     Board:              ESP32C3 Dev Module
 *     USB CDC On Boot:    ENABLED   <-- or the Serial Monitor stays blank
 *     Serial Monitor:     115200 baud
 *     Library:            U8g2 by oliver (Library Manager)
 */

#include <Arduino.h>
#include <Wire.h>
#include <U8g2lib.h>

#include "face_engine.h"
#include "expressions.h"

using namespace face;


// ---- Display -------------------------------------------------------------

const uint8_t PIN_I2C_SCL = 7;
const uint8_t PIN_I2C_SDA = 6;
const uint32_t I2C_HZ = 400000;     // try 800000 if send time is the bottleneck

// Full-buffer mode: the whole 1 KB frame lives in RAM, the face engine
// draws straight into it, and sendBuffer() ships it in one go.
U8G2_SSD1306_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, U8X8_PIN_NONE, PIN_I2C_SCL, PIN_I2C_SDA);


// ---- Tuning (same values as the simulator) --------------------------------

const uint32_t FRAME_MS        = 33;     // about 30 fps
const float    EASING          = 0.25f;  // share of the gap closed each frame
const uint32_t BLINK_MS        = 150;    // how long the eyes stay shut
const uint32_t CMD_TIMEOUT_MS  = 300;    // digits with no newline act after this
const uint32_t REPORT_MS       = 5000;   // timing line interval
const uint32_t LABEL_MS        = 1000;   // on-screen command label

// A tiny label in the top-left corner after each command, so you can test
// with the board away from the computer. Set false for a clean face.
const bool SHOW_LABELS = true;


// ---- Settings --------------------------------------------------------------

bool autoBlink  = true;
bool glance     = true;
bool randomMode = false;
bool paused     = false;

int current = 0;            // index into EXPRESSIONS; the number typed is current + 1


// ---- Face state ------------------------------------------------------------

Face state;                 // the shapes as they are right now, easing to targets
bool isBlinking = false;
int glanceX = 0;
int glanceY = 0;


// ---- Timers (all millis) -----------------------------------------------------

uint32_t lastBlinkTime  = 0;
uint32_t blinkInterval  = 3000;
uint32_t lastActionTime = 0;
uint32_t actionInterval = 2000;
uint32_t lastFrameTime  = 0;
uint32_t exprStartMs    = 0;  // drives each expression's idle motion


// ---- Serial input --------------------------------------------------------------

char cmdBuf[4];             // up to three digits plus terminator
uint8_t cmdLen = 0;
bool cmdTooLong = false;
uint32_t lastDigitMs = 0;


// ---- Timing stats ----------------------------------------------------------------

uint32_t drawUsTotal = 0;
uint32_t sendUsTotal = 0;
uint32_t frameCount = 0;
uint32_t lastReportMs = 0;


// ---- On-screen label and the paused still -------------------------------------------

char label[24] = "";
uint32_t labelUntil = 0;
bool labelOnScreen = false;
bool stillDirty = false;    // paused, and the still on screen is out of date


// =============================================================================
// Drawing
// =============================================================================

// Overlays the command label, if one is live. Black box first, so it reads
// cleanly over hearts or Zs. On a yellow/blue module it sits in the yellow band.
void drawLabel(uint32_t now) {
    labelOnScreen = false;
    if (!SHOW_LABELS || label[0] == '\0' || (int32_t)(now - labelUntil) >= 0) return;

    u8g2.setFont(u8g2_font_5x7_tr);
    int w = u8g2.getStrWidth(label);
    u8g2.setDrawColor(0);
    u8g2.drawBox(0, 0, w + 2, 9);
    u8g2.setDrawColor(1);
    u8g2.drawStr(1, 7, label);
    labelOnScreen = true;
}

// One animated frame: ease, draw, send. Draw and send are timed separately.
void showLiveFrame(uint32_t now) {
    uint32_t t0 = micros();

    const Expression &ex = EXPRESSIONS[current];
    Face targets = targetsFor(ex);
    if (ex.glance) {
        targets.L.x += glanceX;
        targets.L.y += glanceY;
        targets.R.x += glanceX;
        targets.R.y += glanceY;
        targets.M.x += glanceX * 0.5f;
    }
    easeState(state, targets, EASING, isBlinking);

    uint32_t elapsed = now - exprStartMs;
    float t = (elapsed % LOOP_MS) / (float)LOOP_MS;     // position in the idle loop
    float p = smooth(elapsed / (float)FADE_MS);         // idle motion fades in
    Frame f = composeFrame(state, ex, t, p);

    Canvas screen(u8g2.getBufferPtr());
    renderFace(screen, f, ex, t, p);
    drawLabel(now);

    uint32_t t1 = micros();
    u8g2.sendBuffer();
    uint32_t t2 = micros();

    drawUsTotal += t1 - t0;
    sendUsTotal += t2 - t1;
    frameCount++;
}

// The expression's resting still, the same picture as its simulator button
void showStill() {
    Canvas screen(u8g2.getBufferPtr());
    renderPreview(screen, EXPRESSIONS[current]);
    drawLabel(millis());
    u8g2.sendBuffer();
    stillDirty = false;
}

void setLabel(const char *text) {
    if (!SHOW_LABELS) return;
    size_t i = 0;
    for (; text[i] != '\0' && i < sizeof(label) - 1; i++) label[i] = toupper((unsigned char)text[i]);
    label[i] = '\0';
    labelUntil = millis() + LABEL_MS;
    if (paused) stillDirty = true;
}


// =============================================================================
// Face control (mirrors the simulator)
// =============================================================================

void centreEyes() {
    glanceX = 0;
    glanceY = 0;
}

void saccade() {
    glanceX = random(-10, 11);
    glanceY = random(-5, 4);
}

void setExpression(int i) {
    uint32_t now = millis();
    current = i;
    exprStartMs = now;          // restart the idle motion
    centreEyes();
    lastActionTime = now;       // so random mode doesn't replace it straight away
    if (paused) stillDirty = true;
}

void togglePause() {
    uint32_t now = millis();
    paused = !paused;

    if (paused) {
        // Drop any blink or glance and put the still up. Nothing more is
        // sent until something changes, so the I2C bus goes quiet.
        isBlinking = false;
        centreEyes();
        stillDirty = true;
    } else {
        // Carry on from the still: settled shape, same loop position, motion
        // at full strength, timers restarted. Same hand-off as the simulator.
        const Expression &ex = EXPRESSIONS[current];
        state = targetsFor(ex);
        exprStartMs = now - (uint32_t)((ex.thumbT + 1) * LOOP_MS);
        lastActionTime = now;
        lastBlinkTime = now;
        lastFrameTime = now;

        // Paused time is not frame time
        drawUsTotal = sendUsTotal = frameCount = 0;
        lastReportMs = now;
    }
}


// =============================================================================
// Timers
// =============================================================================

void updateBlink(uint32_t now) {
    if (isBlinking && now - lastBlinkTime > BLINK_MS) {
        isBlinking = false;
        lastBlinkTime = now;
    } else if (!isBlinking && autoBlink && now - lastBlinkTime > blinkInterval) {
        isBlinking = true;
        lastBlinkTime = now;
        blinkInterval = random(2000, 6000);
    }
}

// Every 1.5 to 4 s: maybe a new random expression, else maybe a glance
void updateActions(uint32_t now) {
    if (now - lastActionTime <= actionInterval) return;

    lastActionTime = now;
    actionInterval = random(1500, 4000);
    long action = random(0, 100);

    if (randomMode && action >= 40) {
        setExpression(random(0, EXPRESSION_COUNT));
        Serial.printf("  random -> %d %s\n", current + 1, EXPRESSIONS[current].name);
    } else if (glance) {
        if (action < 40) saccade();
        else if (action < 70) centreEyes();
    }
}

void reportTiming(uint32_t now) {
    if (now - lastReportMs < REPORT_MS) return;
    uint32_t span = now - lastReportMs;
    lastReportMs = now;
    if (frameCount == 0) return;    // paused: nothing to report

    float drawMs = drawUsTotal / 1000.0f / frameCount;
    float sendMs = sendUsTotal / 1000.0f / frameCount;
    float fps = frameCount * 1000.0f / span;
    Serial.printf("draw %.1f ms | send %.1f ms | %.1f fps%s\n", drawMs, sendMs, fps,
                  drawMs + sendMs > FRAME_MS ? "  <- over the 33 ms frame budget" : "");

    drawUsTotal = sendUsTotal = frameCount = 0;
}


// =============================================================================
// Serial commands
// =============================================================================

const char *onOff(bool v) { return v ? "ON" : "OFF"; }

void printStatus() {
    Serial.printf("Now: %d %s | blink %s | glance %s | random %s | animations %s\n",
                  current + 1, EXPRESSIONS[current].name, onOff(autoBlink), onOff(glance),
                  onOff(randomMode), paused ? "PAUSED" : "running");
}

void printHelp() {
    int rows = (EXPRESSION_COUNT + 1) / 2;
    Serial.println();
    Serial.println("Test 7: type a number, then Enter (or just wait), to pick an expression");
    for (int r = 0; r < rows; r++) {
        int j = r + rows;
        Serial.printf("  %2d %-18s", r + 1, EXPRESSIONS[r].name);
        if (j < EXPRESSION_COUNT) Serial.printf("  %2d %s", j + 1, EXPRESSIONS[j].name);
        Serial.println();
    }
    Serial.println("Letters act at once, no Enter needed:");
    Serial.printf("  b  blink automatically   (%s)\n", onOff(autoBlink));
    Serial.printf("  g  glance around         (%s)\n", onOff(glance));
    Serial.printf("  r  random expressions    (%s)\n", onOff(randomMode));
    Serial.printf("  p  pause animations      (%s)\n", paused ? "paused" : "running");
    Serial.println("  h  this help");
    printStatus();
    Serial.println();
}

// Acts on the digits collected so far, if any
void runNumber() {
    if (cmdLen == 0 && !cmdTooLong) return;

    cmdBuf[cmdLen] = '\0';
    int n = cmdTooLong ? 0 : atoi(cmdBuf);
    cmdLen = 0;
    cmdTooLong = false;

    if (n < 1 || n > EXPRESSION_COUNT) {
        Serial.printf("Pick 1 to %d\n", EXPRESSION_COUNT);
        return;
    }

    setExpression(n - 1);
    char text[24];
    snprintf(text, sizeof(text), "%d %s", n, EXPRESSIONS[current].name);
    Serial.println(text);
    setLabel(text);
}

void runLetter(char ch) {
    switch (tolower((unsigned char)ch)) {
        case 'b':
            autoBlink = !autoBlink;
            Serial.printf("Blink automatically: %s\n", onOff(autoBlink));
            setLabel(autoBlink ? "blink on" : "blink off");
            break;

        case 'g':
            glance = !glance;
            if (!glance) centreEyes();
            Serial.printf("Glance around: %s\n", onOff(glance));
            setLabel(glance ? "glance on" : "glance off");
            break;

        case 'r':
            randomMode = !randomMode;
            Serial.printf("Random expressions: %s\n", onOff(randomMode));
            setLabel(randomMode ? "random on" : "random off");
            break;

        case 'p':
            togglePause();
            Serial.println(paused ? "Animations: PAUSED (still pose; numbers still switch)"
                                  : "Animations: running");
            setLabel(paused ? "paused" : "play");
            break;

        case 'h':
        case '?':
            printHelp();
            break;

        default:
            Serial.println("type h for help");
            break;
    }
}

// Never blocks: reads whatever has arrived and returns. Serial.parseInt()
// would freeze the face for up to a second, so it is not used.
void readSerial(uint32_t now) {
    while (Serial.available() > 0) {
        char ch = Serial.read();

        if (ch >= '0' && ch <= '9') {
            if (cmdLen < sizeof(cmdBuf) - 1) cmdBuf[cmdLen++] = ch;
            else cmdTooLong = true;
            lastDigitMs = now;
            continue;
        }

        // Anything else ends a pending number first, so commands keep their order
        runNumber();

        if (ch == '\n' || ch == '\r' || ch == ' ' || ch == '\t') continue;
        runLetter(ch);
    }

    // No newline coming (Serial Monitor set to "No line ending")
    if ((cmdLen > 0 || cmdTooLong) && now - lastDigitMs > CMD_TIMEOUT_MS) runNumber();
}


// =============================================================================
// setup / loop
// =============================================================================

void setup() {
    Serial.begin(115200);

    // Native USB: wait for the Serial Monitor, but never forever, so the
    // board still runs with nothing plugged in.
    uint32_t waitStart = millis();
    while (!Serial && millis() - waitStart < 2000) delay(10);

    u8g2.setBusClock(I2C_HZ);
    u8g2.begin();               // also starts Wire on the pins above

    // Is anything answering at the SSD1306 address?
    Wire.beginTransmission(0x3C);
    if (Wire.endTransmission() != 0) {
        Serial.printf("\nNo OLED found at 0x3C on SDA GPIO%d / SCL GPIO%d. Check the wiring and pins.\n",
                      PIN_I2C_SDA, PIN_I2C_SCL);
    }

    setExpression(0);           // Smiley
    state = targetsFor(EXPRESSIONS[0]);   // snap straight to it, no easing in

    uint32_t now = millis();
    lastBlinkTime = now;
    lastActionTime = now;
    lastFrameTime = now;
    lastReportMs = now;

    printHelp();
}

void loop() {
    uint32_t now = millis();

    // 1. Commands
    readSerial(now);

    if (!paused) {
        // 2. Behaviour timers
        updateBlink(now);
        updateActions(now);

        // 3. Frame-limited ease, draw, send
        if (now - lastFrameTime >= FRAME_MS) {
            lastFrameTime = now;
            showLiveFrame(now);
        }
    } else {
        // Paused: the still is already on screen. Only redraw when the
        // expression changes or a label appears or expires.
        if (labelOnScreen && (int32_t)(now - labelUntil) >= 0) stillDirty = true;
        if (stillDirty) showStill();
    }

    // 4. Timing line every 5 s
    reportTiming(now);
}
