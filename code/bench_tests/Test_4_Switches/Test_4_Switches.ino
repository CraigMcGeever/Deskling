/*
 * Test 4 - the three three-position toggle switches
 * =================================================
 *
 * Prints all three switches at the start and again whenever one moves,
 * with both of its pins and how many times the contacts bounced. Use it to:
 *   1. Check every switch is wired: each of its three positions should
 *      show up, and only its own line should change.
 *   2. See which way round each reads. Put a lever UP: the "lever" column
 *      should say UP. If it says DOWN, swap that switch's two numbers in
 *      PIN_LEVER_UP / PIN_LEVER_DOWN (here and in FullVersion/config.h),
 *      or swap its two outer wires. A toggle's lever closes the leg on the
 *      OPPOSITE side, so this happens a lot and is nothing to worry about.
 *   3. Spot a fault: both pins LOW at once can't happen with an ON-OFF-ON
 *      switch, so it means a short or a wire on the wrong leg.
 *
 * WIRING (MTS-103 ON-OFF-ON, 3 legs)
 *     middle leg -> GND        the two outer legs -> the two GPIOs below
 *     Switch 1 Animations      GPIO1 (up)  and GPIO0 (down)
 *     Switch 2 Sound & alarm   GPIO21 (up) and GPIO20 (down)
 *     Switch 3 Mode            GPIO2 (up)  and GPIO8 (down)
 * The internal pull-ups hold both pins HIGH with the lever in the middle;
 * at either end one of them reads LOW. No resistors needed.
 * GPIO8 also drives the board's blue LED: it lights with switch 3 down. That
 * is normal. GPIO2 is a boot pin: if the board ever won't start, move
 * switch 3 to the middle (TIME) and press reset.
 *
 * ARDUINO IDE: Board "ESP32C3 Dev Module", USB CDC On Boot "Enabled"
 * (required: GPIO20/21 are the UART pins), Serial Monitor at 115200.
 */

const int COUNT = 3;
const uint8_t PIN_LEVER_UP[COUNT]   = { 1, 21, 2 };    // reads LOW with the lever up
const uint8_t PIN_LEVER_DOWN[COUNT] = { 0, 20, 8 };    // reads LOW with the lever down
const char *const NAMES[COUNT] = { "Animations", "Sound & alarm", "Mode" };
const char *const LABELS[COUNT][3] = {
    { "ANIM + RANDOM", "ANIM ONLY", "ALL OFF" },
    { "SOUND + ALARM", "SOUND ONLY", "MUTE" },
    { "FACES", "TIME", "GAMES" },
};
const char *const POS_TEXT[4] = { "UP", "middle", "DOWN", "FAULT" };

// Same as the firmware: 30 ms at either end, 120 ms in the middle
const unsigned long DEBOUNCE_MS = 30;
const unsigned long MIDDLE_MS = 120;

enum { UP, MID, DOWN, FAULT };
int stable[COUNT], raw[COUNT];
unsigned long changedAt[COUNT];
int bounces[COUNT];
unsigned long moves[COUNT];

int readLever(int i) {
    bool up = digitalRead(PIN_LEVER_UP[i]) == LOW;
    bool down = digitalRead(PIN_LEVER_DOWN[i]) == LOW;
    if (up && down) return FAULT;
    return up ? UP : down ? DOWN : MID;
}

void printAll(const char *why) {
    Serial.printf("\n%s\n", why);
    Serial.println("  #  name            pins (up/down)   levels      lever   firmware sees   moves");
    for (int i = 0; i < COUNT; i++) {
        int p = stable[i];
        char pins[20], levels[16];
        snprintf(pins, sizeof(pins), "GPIO%d / GPIO%d", PIN_LEVER_UP[i], PIN_LEVER_DOWN[i]);
        snprintf(levels, sizeof(levels), "%s / %s", digitalRead(PIN_LEVER_UP[i]) == LOW ? "LOW" : "HIGH",
                 digitalRead(PIN_LEVER_DOWN[i]) == LOW ? "LOW" : "HIGH");
        Serial.printf("  %d  %-14s  %-15s  %-10s  %-6s  %-14s  %lu\n", i + 1, NAMES[i], pins, levels, POS_TEXT[p],
                      p == FAULT ? "(wiring fault)" : LABELS[i][p], moves[i]);
    }
}

void setup() {
    Serial.begin(115200);
    unsigned long waitStart = millis();
    while (!Serial && millis() - waitStart < 2000) delay(10);

    for (int i = 0; i < COUNT; i++) {
        pinMode(PIN_LEVER_UP[i], INPUT_PULLUP);
        pinMode(PIN_LEVER_DOWN[i], INPUT_PULLUP);
    }
    delay(5);
    for (int i = 0; i < COUNT; i++) {
        stable[i] = raw[i] = readLever(i);
        changedAt[i] = millis();
    }
    printAll("Switch test. Move each lever through all three positions in turn.");
}

void loop() {
    unsigned long now = millis();
    for (int i = 0; i < COUNT; i++) {
        int reading = readLever(i);
        if (reading != raw[i]) {
            raw[i] = reading;
            changedAt[i] = now;
            bounces[i]++;
        }
        unsigned long settle = raw[i] == MID ? MIDDLE_MS : DEBOUNCE_MS;
        if (raw[i] != stable[i] && now - changedAt[i] >= settle) {
            stable[i] = raw[i];
            moves[i]++;
            char why[112];
            if (stable[i] == FAULT) {
                snprintf(why, sizeof(why), "Switch %d (%s): BOTH pins LOW. Check the wiring: middle leg to GND, outer legs to the GPIOs.",
                         i + 1, NAMES[i]);
            } else {
                snprintf(why, sizeof(why), "Switch %d (%s) moved %s: %s, %d bounce(s) filtered", i + 1, NAMES[i],
                         POS_TEXT[stable[i]], LABELS[i][stable[i]], bounces[i] > 1 ? bounces[i] - 1 : 0);
            }
            bounces[i] = 0;
            printAll(why);
        }
    }
    delay(1);
}
