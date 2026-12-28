/*
 * Test 3 - TTP223 touchpad
 * ========================
 *
 * Prints every touch gesture the firmware understands, with timings:
 *   TAP                 a short touch (the firmware acts on release)
 *   HOLD                0.8 s or longer (fires while the finger is still down)
 *   HOLD RELEASED
 * Runs of quick taps are also counted (DOUBLE TAP, TRIPLE TAP...), which
 * the firmware does not use but helps you judge how reliable the pad is.
 * Each line shows how long the press lasted, so you can see how much
 * margin there is around the 0.8 s hold.
 *
 * WIRING
 *     TTP223 I/O -> GPIO10     VCC -> 3V3     GND -> GND
 *
 * Default module (no solder pads A/B bridged): output HIGH while touched,
 * push-pull at 3V3, so no pull resistor. If it reads backwards (HIGH when
 * not touched), pad A is bridged: set ACTIVE_HIGH to false or clear pad A.
 * If touches stay on until you touch again, pad B (toggle mode) is bridged.
 *
 * ARDUINO IDE: Board "ESP32C3 Dev Module", USB CDC On Boot "Enabled",
 * Serial Monitor at 115200.
 */

const int PIN_TOUCH = 10;
const bool ACTIVE_HIGH = true;

const unsigned long DEBOUNCE_MS = 30;    // same as the firmware
const unsigned long HOLD_MS     = 800;   // same as the firmware
const unsigned long TAP_GAP_MS  = 400;   // quiet gap that ends a run of taps (this test only)

bool touchState = false;
bool lastReading = false;
unsigned long lastChangeMs = 0;

bool wasTouching = false;
unsigned long pressStartMs = 0;
bool holdReported = false;
int tapCount = 0;
unsigned long lastReleaseMs = 0;
unsigned long touches = 0;

bool readTouch() {
    bool reading = (digitalRead(PIN_TOUCH) == HIGH) == ACTIVE_HIGH;
    if (reading != lastReading) {
        lastReading = reading;
        lastChangeMs = millis();
    }
    if (millis() - lastChangeMs > DEBOUNCE_MS) touchState = reading;
    return touchState;
}

void report(const char *gesture) {
    Serial.printf("[%8lu ms]  %s\n", millis(), gesture);
}

void reportRun(int count) {
    if (count < 2) return;
    char text[24];
    snprintf(text, sizeof(text), count == 2 ? "  (double tap)" : count == 3 ? "  (triple tap)" : "  (%d taps)", count);
    report(text);
}

void setup() {
    Serial.begin(115200);
    unsigned long waitStart = millis();
    while (!Serial && millis() - waitStart < 2000) delay(10);

    pinMode(PIN_TOUCH, INPUT);       // the TTP223 drives this pin itself
    delay(5);
    Serial.printf("\nTTP223 test on GPIO%d. The pin reads %s now (should be %s with no finger).\n",
                  PIN_TOUCH, digitalRead(PIN_TOUCH) ? "HIGH" : "LOW", ACTIVE_HIGH ? "LOW" : "HIGH");
    Serial.println("The module calibrates for about 0.5 s at power-up: keep fingers off then.");
    Serial.println("Touch the pad: tap, then hold for a second.\n");
}

void loop() {
    bool touching = readTouch();
    unsigned long now = millis();

    if (touching && !wasTouching) {
        pressStartMs = now;
        holdReported = false;
        touches++;
    }

    if (touching && !holdReported && now - pressStartMs >= HOLD_MS) {
        if (tapCount > 0) {
            reportRun(tapCount);
            tapCount = 0;
        }
        report("HOLD");
        holdReported = true;
    }

    if (!touching && wasTouching) {
        unsigned long length = now - pressStartMs;
        if (holdReported) {
            report("HOLD RELEASED");
        } else {
            report("TAP");
            tapCount++;
            lastReleaseMs = now;
        }
        Serial.printf("              pressed %lu ms%s   (%lu touches so far)\n", length,
                      !holdReported && length > HOLD_MS - 150 ? "  <- close to a hold" : "", touches);
    }

    if (tapCount > 0 && !touching && now - lastReleaseMs > TAP_GAP_MS) {
        reportRun(tapCount);
        tapCount = 0;
    }

    wasTouching = touching;
    delay(2);
}
