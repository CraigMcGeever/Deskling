// Scenario tests for device.cpp: drives the real logic with a fake clock,
// fake touchpad and levers, and checks the outcomes the simulator gives.
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include "device.h"
#include "assets.h"
#include "expressions.h"
#include "anims.h"
#include "levers.h"

using namespace dev;

// ---- Fake hardware ------------------------------------------------------
static uint8_t soundNow = art::SND_NONE;
static std::vector<int> soundsPlayed;
static std::vector<std::string> logLines;
static int savedH = -1, savedM = -1;
static uint32_t savedBest[game::GAME_COUNT];
static int bestSaves = 0;
static uint32_t rng = 12345;
static bool verbose = false;

static void hPlay(uint8_t id) { soundNow = id; soundsPlayed.push_back(id); }
static void hStop() { soundNow = art::SND_NONE; }
static uint8_t hCurrent() { return soundNow; }
static long hRandom(long lo, long hi) { rng = rng * 1103515245u + 12345u; return lo + (long)((rng >> 8) % (uint32_t)(hi - lo)); }
static void hLog(const char *tag, const char *text) {
    logLines.push_back(std::string(tag) + ": " + text);
    if (verbose) printf("      [%s] %s\n", tag, text);
}
static void hSaved(int h, int m) { savedH = h; savedM = m; }
static void hBest(const uint32_t best[game::GAME_COUNT]) {
    memcpy(savedBest, best, sizeof(savedBest));
    bestSaves++;
}

// ---- Fake time ------------------------------------------------------------
static uint32_t ms = 1000;
static clk::Seconds clockS;
static uint32_t msAtLastSecond;
static clk::Seconds savedClock = -1;

// Like the board: the time set on the clock screen goes into the RTC
static void hClockSaved(clk::Seconds s) { savedClock = s; clockS = s; msAtLastSecond = ms; }
static uint8_t page[face::BUF_BYTES];
static uint32_t lastRender = 0;
static int litPixels = 0;

static void run(uint32_t forMs) {
    uint32_t end = ms + forMs;
    while (ms < end) {
        ms += 10;
        if (ms - msAtLastSecond >= 1000) { clockS++; msAtLastSecond += 1000; }
        update(ms, clockS);
        if (ms - lastRender >= FRAME_MS) {
            lastRender = ms;
            face::Canvas c(page);
            render(c, ms);
            litPixels = 0;
            for (int i = 0; i < face::BUF_BYTES; i++) litPixels += __builtin_popcount(page[i]);
        }
    }
}

static bool pixel(int x, int y) { face::Canvas c(page); return c.getPx(x, y); }

static void at(int h, int m, int s) {
    clk::DateTime t = { 2026, 11, 16, h, m, s };
    clockS = clk::toSeconds(t);
    msAtLastSecond = ms;
    setClock(clockS, ms);
}

static void tap() { padDown(ms); run(120); padUp(ms); run(50); }
static void holdPad(uint32_t forMs = 1000) { padDown(ms); run(forMs); padUp(ms); run(50); }
static void lever(int which, uint8_t pos) { leverMoved(which, pos, ms); run(40); }

// ---- Checks -------------------------------------------------------------------
static int failures = 0, checks = 0;
#define CHECK(cond, ...) do { checks++; if (!(cond)) { failures++; printf("  FAIL %s:%d  %s  -- ", __FILE__, __LINE__, #cond); printf(__VA_ARGS__); printf("\n"); } } while (0)

static bool played(int id) { for (int s : soundsPlayed) if (s == id) return true; return false; }
static bool playedAnyGameSound() { for (int s : soundsPlayed) if (s >= art::SND_G_MOVE && s <= art::SND_G_BEST) return true; return false; }
static bool logged(const char *text) { for (auto &l : logLines) if (l.find(text) != std::string::npos) return true; return false; }
static int countLogged(const char *text) { int n = 0; for (auto &l : logLines) if (l.find(text) != std::string::npos) n++; return n; }
static void clearHistory() { soundsPlayed.clear(); logLines.clear(); }
static Snapshot S() { return snapshot(); }

// ---- A real hand on a switch ---------------------------------------------------
// Moves switch `which` through `path`, staying `dwellMs` in each position,
// while holding the pad, and reads it through LeverReader exactly as
// FullVersion.ino does (every millisecond). Each contact change chatters
// for 3 ms, like a real toggle. The pad is held `holdFirstMs` before the
// first move. Returns true if the birthday sequence starts.
// oldReader: the 20 Nov reader, which wanted 120 ms in the middle even here.
struct Step { uint8_t pos; int dwellMs; };
static std::string codeResult;          // what the last code did: birthday, message, animation or ""

static bool handOnSwitch(int which, const Step *path, int n, bool oldReader, int holdFirstMs = 300) {
    LeverReader r;
    uint8_t at = S().levers[which];
    r.begin(at == POS_UP, at == POS_DOWN, ms);
    auto tick = [&](uint8_t reading) {
        ms += 1;
        if (ms - msAtLastSecond >= 1000) { clockS++; msAtLastSecond += 1000; }
        bool padHeld = true;
        uint32_t middle = oldReader ? SWITCH_MIDDLE_MS : middleSettleMs(which, padHeld);
        if (r.update(reading == POS_UP, reading == POS_DOWN, ms, middle)) leverMoved(which, r.stable, ms);
        update(ms, clockS);
    };
    padDown(ms);
    for (int i = 0; i < holdFirstMs; i++) tick(at);
    for (int k = 0; k < n; k++) {
        for (int i = 0; i < 3; i++) tick(i % 2 ? at : path[k].pos);   // contact bounce
        for (int i = 0; i < path[k].dwellMs; i++) tick(path[k].pos);
        at = path[k].pos;
    }
    for (int i = 0; i < 300; i++) tick(at);
    padUp(ms);
    run(50);
    bool started = S().birthday;
    codeResult = started ? "birthday"
               : S().eventActive && strstr(S().eventLabel, "Secret message: ") == S().eventLabel ? "message"
               : S().eventActive && strstr(S().eventLabel, "Secret animation: ") == S().eventLabel ? "animation" : "";
    for (int i = 0; i < 10 && S().birthday; i++) { tap(); run(2000); }
    if (S().eventActive) run(6000);
    return started;
}

static bool handOnSwitch1(const Step *path, int n, bool oldReader) { return handOnSwitch(LEVER_ANIMATIONS, path, n, oldReader); }

static void powerOn(const uint8_t levers[LEVER_COUNT], int h, int m, const uint32_t *best = nullptr) {
    clk::DateTime t = { 2026, 11, 16, h, m, 0 };
    clockS = clk::toSeconds(t);
    msAtLastSecond = ms;
    soundNow = art::SND_NONE;
    Hal hal = { hPlay, hStop, hCurrent, hRandom, hLog, hSaved, hClockSaved, hBest };
    begin(hal, levers, ms, clockS, 6, 45, best);
    clearHistory();
}

int main(int argc, char **argv) {
    verbose = argc > 1;
    // The simulator's start-up levers: switch 1 middle, switch 2 middle, switch 3 up
    const uint8_t defaults[LEVER_COUNT] = { POS_MID, POS_MID, POS_UP };

    printf("1. Faces mode: tap cycles faces, hold plays the face's chirp\n");
    powerOn(defaults, 12, 0);
    run(500);
    CHECK(S().expression == face::EXPR_SMILEY, "expr %d", S().expression);
    CHECK(S().features[F_ANIMATIONS] && !S().features[F_RANDOM] && S().features[F_SOUND] && !S().features[F_ALARM] &&
          S().features[F_MODE] && !S().features[F_GAMES], "start-up features");
    tap();
    CHECK(S().expression == 1, "after tap expr %d", S().expression);
    holdPad();
    CHECK(soundNow == art::SND_FACE_FIRST + 1, "hold chirp %d", soundNow);
    CHECK(S().expression == 1, "hold must not change the face");
    for (int i = 0; i < face::EXPRESSION_COUNT - 1; i++) tap();
    CHECK(S().expression == 0, "wraps to Smiley, got %d", S().expression);
    CHECK(litPixels > 100, "face drawn (%d px)", litPixels);

    printf("2. Switch 3 to TIME, screens and setting the alarm\n");
    clearHistory();
    lever(LEVER_MODE, POS_MID);
    CHECK(S().eventActive && strstr(S().eventLabel, "Switch 3: TIME"), "switch animation: %s", S().eventLabel);
    CHECK(S().transition == anim::TR_MODE && !S().reversed, "mode animation forwards (%d)", S().transition);
    CHECK(pixel(119, 20) && pixel(121, 29) && !pixel(121, 22), "lever marker in the middle");
    CHECK(played(art::SND_MODE_TIME), "mode sound");
    run(1700);
    CHECK(!S().eventActive, "switch animation ends after 1.6 s");
    CHECK(S().screen == 0, "clock screen first");
    tap();
    CHECK(S().screen == 1, "tap -> alarm screen, got %d", S().screen);
    holdPad();
    CHECK(S().editing == anim::EDIT_HOUR, "hold starts editing the hour");
    tap(); tap();
    CHECK(S().alarmHour == 8, "two taps add two hours: %d", S().alarmHour);
    holdPad();
    CHECK(S().editing == anim::EDIT_MINUTE, "hold moves to minutes");
    tap();
    CHECK(S().alarmMinute == 50, "tap adds 5 min: %d", S().alarmMinute);
    holdPad();
    CHECK(S().editing == anim::EDIT_NONE && savedH == 8 && savedM == 50, "saved %02d:%02d", savedH, savedM);
    CHECK(logged("but switch 2 isn't up so it won't ring"), "warns the alarm isn't armed");
    tap();
    CHECK(S().screen == 2, "tap -> photos, got %d", S().screen);

    printf("3. Photos folder\n");
    holdPad();
    CHECK(S().photo == 0, "hold opens photo 1, got %d", S().photo);
    tap();
    CHECK(S().photo == 1, "tap -> photo 2");
    holdPad();
    CHECK(S().photo == -1, "hold closes the folder");
    holdPad();
    lever(LEVER_MODE, POS_UP);
    CHECK(S().photo == -1, "Faces mode closes the folder");
    CHECK(S().transition == anim::TR_MODE && S().reversed, "back to Faces plays it backwards");
    run(2000);

    printf("4. Edit times out after 15 s\n");
    lever(LEVER_MODE, POS_MID); run(1700);
    tap(); tap();                                          // photos -> clock -> alarm (the screen is remembered)
    CHECK(S().screen == 1, "back on the alarm screen (%d)", S().screen);
    holdPad();
    CHECK(S().editing == anim::EDIT_HOUR, "editing");
    run(16000);
    CHECK(S().editing == anim::EDIT_NONE && logged("saved after 15 s"), "timed out and saved");
    lever(LEVER_MODE, POS_UP); run(1700);

    printf("5. Alarm rings, snooze, rings again, hold stops it (daytime)\n");
    setAlarm(14, 30);
    clearHistory();
    lever(LEVER_SOUND, POS_UP);
    CHECK(S().features[F_ALARM] && played(art::SND_ALARM_ARMED), "switch 2 up arms it");
    CHECK(S().transition == anim::TR_ALARM && S().reversed && strstr(S().eventLabel, "SOUND + ALARM (alarm 14:30)"),
          "alarm animation backwards: %s", S().eventLabel);
    run(1700);
    at(14, 29, 55);
    clearHistory();
    run(6000);
    CHECK(S().ringing && soundNow == art::SND_ALARM, "ringing (sound %d)", soundNow);
    lever(LEVER_ANIMATIONS, POS_UP);
    CHECK(S().ringing && logged("skipped"), "switch animation can't interrupt the alarm");
    run(500);
    CHECK(soundNow == art::SND_ALARM, "nothing talks over the alarm");
    tap();
    CHECK(!S().ringing && S().snoozed && played(art::SND_SNOOZE), "tap snoozes");
    run(2000);
    run(5 * 60 * 1000);
    CHECK(S().ringing, "rings again after 5 min");
    holdPad();
    CHECK(!S().ringing && !S().snoozed && played(art::SND_ALARM_STOPPED), "hold stops it");
    CHECK(strstr(S().eventLabel, "Alarm stopped"), "daytime: 'stopped' animation (%s)", S().eventLabel);
    run(2000);

    printf("6. Alarm stops by itself after 5 min untouched\n");
    at(14, 29, 58);
    run(4000);
    CHECK(S().ringing, "ringing");
    run(5 * 60 * 1000 + 500);
    CHECK(!S().ringing && logged("rang for 5 min"), "auto stop");
    run(2000);

    printf("7. Snoozed + hold cancels; switch 2 to the middle silences\n");
    at(14, 29, 58);
    run(4000);
    tap();
    run(2500);
    holdPad();
    CHECK(!S().snoozed && logged("snooze cancelled"), "hold cancels the snooze");
    run(2000);
    at(14, 29, 58);
    run(4000);
    CHECK(S().ringing, "ringing again");
    lever(LEVER_SOUND, POS_MID);
    CHECK(!S().ringing && soundNow != art::SND_ALARM && logged("silenced by switch 2"), "switch 2 silences");
    CHECK(S().features[F_SOUND] && !S().features[F_ALARM], "sound only");
    run(2000);

    printf("8. Goodnight, night rules, fall back asleep after 30 min\n");
    lever(LEVER_ANIMATIONS, POS_MID); run(1700);
    at(22, 59, 50);
    clearHistory();
    run(12000);
    CHECK(S().nightMode && S().expression == face::EXPR_SLEEPY, "asleep (%d)", S().expression);
    CHECK(played(art::SND_GOODNIGHT), "goodnight sound");
    run(4000);
    tap();
    CHECK(S().expression == face::EXPR_SLEEPY + 1, "tap at night changes the face");
    lever(LEVER_ANIMATIONS, POS_UP); run(1700);
    run(60000);
    CHECK(S().expression == face::EXPR_SLEEPY + 1, "no random faces at night (%d)", S().expression);
    run(30 * 60 * 1000);
    CHECK(S().expression == face::EXPR_SLEEPY, "back asleep after 30 min (%d)", S().expression);
    lever(LEVER_ANIMATIONS, POS_MID); run(1700);

    printf("9. Night alarm: stopping it plays good morning; 07:00 then skips\n");
    setAlarm(6, 45);
    lever(LEVER_SOUND, POS_UP); run(1700);
    at(6, 44, 58);
    clearHistory();
    run(4000);
    CHECK(S().ringing && S().nightMode, "rings at night");
    holdPad();
    CHECK(!S().nightMode && S().expression == face::EXPR_SMILEY && played(art::SND_GOOD_MORNING), "good morning on stop");
    run(16 * 60 * 1000);                                  // let the clock run on past 07:00
    CHECK(logged("already awake"), "07:00 skipped");

    printf("10. 07:00 while ringing waits for the alarm\n");
    at(22, 59, 58); run(5000);                            // night again
    setAlarm(6, 58);
    at(6, 57, 58);
    clearHistory();
    run(130000);                                          // rings at 06:58, still ringing at 07:00
    CHECK(S().ringing && logged("waiting until the alarm is stopped") && S().nightMode, "morning waits");
    holdPad();
    CHECK(!S().nightMode && played(art::SND_GOOD_MORNING), "good morning after stopping");
    lever(LEVER_SOUND, POS_MID); run(1700);

    printf("11. 18:00 random event\n");
    at(17, 59, 57);
    clearHistory();
    run(4000);
    CHECK(S().eventActive && strstr(S().eventLabel, "18:00"), "18:00 event (%s)", S().eventLabel);
    CHECK(litPixels > 0 || strstr(S().eventLabel, "message") , "event drawn (%d px)", litPixels);
    tap();
    CHECK(!S().eventActive, "touch ends it early");
    for (int i = 0; i < POOL_COUNT; i++) {
        runRandomEvent(ms, i);
        run(1500);
        CHECK(S().eventActive && litPixels > 0, "pool %d (%s) drawn: %d px", i, POOL_NAMES[i], litPixels);
        bool banner = !strcmp(POOL_NAMES[i], "Banner flyby");
        run(banner ? 8000 : 4000);                         // the flyby crosses the whole screen
        CHECK(!S().eventActive, "pool %d ends", i);
    }
    CHECK(POOL_COUNT == 11 && !strcmp(POOL_NAMES[0], "Banner flyby"), "the banner flyby joins the pool, first");
    // The flyby: a duck or a plane, a banner message, its own sound, and it lasts as long as the flight
    int ducks = 0, planes = 0, timedRight = 0;
    for (int k = 0; k < 12; k++) {
        clearHistory();
        runRandomEvent(ms, 0);
        uint32_t startMs = ms;
        bool duck = strstr(S().eventLabel, "Banner flyby (duck): \"") != nullptr;
        bool plane = strstr(S().eventLabel, "Banner flyby (plane): \"") != nullptr;
        if (duck && played(art::SND_QUACK)) ducks++;
        if (plane && played(art::SND_PROPELLER)) planes++;
        const char *q = strchr(S().eventLabel, '"');
        uint32_t expect = 0;
        for (int m = 0; q && m < art::MESSAGE_COUNTS[art::MSG_CUTE]; m++) {
            const art::Message &msg = art::MESSAGES[art::MSG_CUTE][m];
            if (!strncmp(q + 1, msg.text, strlen(msg.text)) && q[1 + strlen(msg.text)] == '"' && anim::bannerFits(msg)) expect = anim::flybyMs(msg, duck);
        }
        while (S().eventActive && ms - startMs < 20000) run(10);
        if (expect && ms - startMs >= expect && ms - startMs <= expect + 20) timedRight++;
    }
    CHECK(ducks > 0 && planes > 0 && ducks + planes == 12, "ducks %d, planes %d, each with its sound", ducks, planes);
    CHECK(timedRight == 12, "each flyby lasts its flight, a banner message each time (%d of 12)", timedRight);

    printf("12. Switch 2 down mutes; the alarm can't be armed then, but never goes quiet once ringing\n");
    clearHistory();
    lever(LEVER_SOUND, POS_DOWN);
    CHECK(!S().features[F_SOUND] && played(art::SND_SOUND_OFF), "off chime still plays");
    CHECK(S().transition == anim::TR_SOUND && !S().reversed && strstr(S().eventLabel, "Switch 2: MUTE"), "%s", S().eventLabel);
    run(1700);
    clearHistory();
    holdPad();
    CHECK(!played(art::SND_FACE_FIRST + S().expression) && logged("muted"), "face chirp muted");
    setAlarm(15, 0);
    at(14, 59, 58);
    run(4000);
    CHECK(!S().ringing, "switch 2 down: no alarm");
    ringAlarmNow(ms);
    run(500);
    CHECK(S().ringing && soundNow == art::SND_ALARM, "a ringing alarm still sounds");
    holdPad(); run(2000);
    clearHistory();
    lever(LEVER_SOUND, POS_UP);                           // a jump: through SOUND ONLY quietly
    CHECK(S().features[F_SOUND] && S().features[F_ALARM], "sound and alarm on");
    CHECK(S().transition == anim::TR_ALARM && countLogged("playing") == 1 && logged("switch 2: SOUND ONLY"),
          "a jump plays only the last step (%d)", S().transition);
    CHECK(!played(art::SND_SOUND_ON) && played(art::SND_ALARM_ARMED), "only the last step's sound");
    run(1700);
    clearHistory();
    lever(LEVER_SOUND, POS_DOWN);
    CHECK(S().transition == anim::TR_SOUND && !played(art::SND_ALARM_DISARMED) && played(art::SND_SOUND_OFF),
          "jump down: mute animation, no disarmed chime");
    run(1700);
    lever(LEVER_SOUND, POS_MID); run(1700);

    printf("13. Secret birthday code: four moves of switch 1\n");
    clearHistory();
    padDown(ms); run(300);
    lever(LEVER_ANIMATIONS, POS_UP); run(300);
    lever(LEVER_ANIMATIONS, POS_MID); run(300);
    lever(LEVER_ANIMATIONS, POS_UP); run(300);
    lever(LEVER_ANIMATIONS, POS_MID); run(300);
    CHECK(logged("secret code on switch 1 entered"), "code armed");
    padUp(ms); run(50);
    CHECK(S().birthday && S().birthdayStep == anim::BOOT_BIRTHDAY && played(art::SND_BIRTHDAY_SONG), "happy birthday");
    run(3000); tap();
    CHECK(S().birthdayStep == anim::BOOT_CAKE, "cake (%d)", S().birthdayStep);
    tap();
    CHECK(S().birthdayStep == anim::BOOT_BLOWOUT, "blowout");
    tap();
    CHECK(S().birthdayStep == anim::BOOT_BLOWOUT, "blowout ignores touches");
    run(1900);
    CHECK(S().birthdayStep == anim::BOOT_PRESENT, "present (%d)", S().birthdayStep);
    tap();
    CHECK(S().birthdayStep == anim::BOOT_OPENING, "opening");
    tap();
    CHECK(S().birthdayStep == anim::BOOT_OPENING, "locked while opening");
    run(1500); tap();
    CHECK(S().birthdayStep == anim::BOOT_WAVE, "wave (%d)", S().birthdayStep);
    run(3400);
    CHECK(!S().birthday && S().expression == face::EXPR_SMILEY, "finished on Smiley");
    CHECK(S().levers[LEVER_ANIMATIONS] == POS_MID, "switch 1 ends where it started");

    printf("14. A jump counts as two moves; released early cancels\n");
    clearHistory();
    padDown(ms); run(300);
    lever(LEVER_ANIMATIONS, POS_DOWN); run(300);          // 1
    lever(LEVER_ANIMATIONS, POS_UP); run(300);            // 2, 3 (through the middle)
    CHECK(!logged("secret code on switch 1 entered"), "not yet");
    lever(LEVER_ANIMATIONS, POS_MID); run(300);           // 4
    CHECK(logged("secret code on switch 1 entered"), "jump counted twice");
    padUp(ms); run(50);
    CHECK(S().birthday, "birthday started");
    for (int i = 0; i < 10 && S().birthday; i++) { tap(); run(2000); }
    CHECK(!S().birthday, "birthday finished");
    clearHistory();
    padDown(ms); run(300);
    lever(LEVER_ANIMATIONS, POS_UP); run(300);
    lever(LEVER_ANIMATIONS, POS_MID); run(300);
    padUp(ms); run(50);
    CHECK(!S().birthday && logged("released after 2 switch moves, no code"), "cancelled");
    int before = S().expression;
    run(2000);
    CHECK(S().expression == before, "no tap counted");

    printf("15. Switch 1: all off is a still pose; up adds a random face about once a minute\n");
    lever(LEVER_ANIMATIONS, POS_DOWN);
    CHECK(S().transition == anim::TR_ANIMATIONS && !S().reversed && strstr(S().eventLabel, "ALL OFF"), "%s", S().eventLabel);
    run(1700);
    int e0 = S().expression;
    run(20000);
    CHECK(S().expression == e0, "all off: no random faces");
    uint32_t onAt = ms;
    lever(LEVER_ANIMATIONS, POS_UP);                      // a jump: animations on quietly, then random on
    CHECK(S().transition == anim::TR_RANDOM && S().reversed && S().features[F_ANIMATIONS] && S().features[F_RANDOM],
          "jump up: dice backwards (%d)", S().transition);
    std::vector<uint32_t> changedAt;
    int last = S().expression;
    bool slept = false;
    for (int i = 0; i < 2000; i++) {                       // 200 s
        run(100);
        if (S().expression != last) { changedAt.push_back(ms - onAt); last = S().expression; }
        if (S().expression == face::EXPR_SLEEPY) slept = true;
    }
    CHECK(changedAt.size() >= 3 && changedAt.size() <= 5, "about once a minute: %d changes in 200 s", (int)changedAt.size());
    CHECK(!changedAt.empty() && changedAt[0] >= 4000 && changedAt[0] <= 4300,
          "the first change comes just after the switch animation (%u ms)", changedAt.empty() ? 0 : changedAt[0]);
    bool gapsOk = true;
    for (size_t i = 1; i < changedAt.size(); i++) {
        uint32_t gap = changedAt[i] - changedAt[i - 1];
        if (gap < RANDOM_EXPR_MIN_MS - 100 || gap > RANDOM_EXPR_MAX_MS + 100) { gapsOk = false; printf("      gap %u ms\n", gap); }
    }
    CHECK(gapsOk, "45 to 90 s between random changes");
    CHECK(!slept, "never picks the sleeping face");
    tap();                                                 // a tap restarts the wait
    int tapped = S().expression;
    run(44000);
    CHECK(S().expression == tapped, "no random change within 45 s of a tap");
    run(47000);
    CHECK(S().expression != tapped, "but one within 90 s");
    lever(LEVER_ANIMATIONS, POS_MID); run(1700);

    printf("16. Setting the time and date on the clock screen\n");
    at(14, 20, 33);                                        // Monday 16 Nov 2026
    lever(LEVER_MODE, POS_MID); run(1700);
    for (int i = 0; i < 3 && S().screen != 0; i++) tap();
    CHECK(S().screen == 0, "on the clock screen (%d)", S().screen);
    holdPad();
    Snapshot e = S();
    CHECK(e.clockField == anim::CF_HOUR && e.setHour == 14 && e.setMinute == 20 && e.setDay == 16 &&
          e.setMonth == 11 && e.setYear == 2026, "starts from the current time, on the hour (%d)", e.clockField);
    CHECK(litPixels > 50, "clock-setting screen drawn (%d px)", litPixels);
    tap(); tap();
    CHECK(S().setHour == 16, "tap adds an hour: %d", S().setHour);
    holdPad();
    CHECK(S().clockField == anim::CF_MINUTE, "hold -> minutes");
    tap();
    CHECK(S().setMinute == 21, "tap adds a minute: %d", S().setMinute);
    holdPad();
    CHECK(S().clockField == anim::CF_DAY, "hold -> day");
    for (int i = 0; i < 14; i++) tap();
    CHECK(S().setDay == 30, "day 30: %d", S().setDay);
    tap();
    CHECK(S().setDay == 1, "November wraps after 30: %d", S().setDay);
    for (int i = 0; i < 29; i++) tap();
    holdPad();
    CHECK(S().clockField == anim::CF_MONTH, "hold -> month");
    tap(); tap(); tap();                                   // 11 -> 12 -> 1 -> 2
    CHECK(S().setMonth == 2 && S().setDay == 28, "the 30th is clamped to 28 Feb: %02d/%02d", S().setDay, S().setMonth);
    holdPad();
    CHECK(S().clockField == anim::CF_YEAR, "hold -> year");
    tap();
    CHECK(S().setYear == 2027, "tap adds a year: %d", S().setYear);
    clearHistory();
    holdPad();
    clk::DateTime want = { 2027, 2, 28, 16, 21, 0 };
    CHECK(S().clockField == -1 && savedClock == clk::toSeconds(want) && logged("set to 16:21 28/02/2027 (saved)"),
          "hold on the year saves, seconds 00, RTC written");
    run(3000);
    CHECK(clk::fromSeconds(clockS).minute == 21 && !S().nightMode, "clock carries on from the new time");

    holdPad();
    CHECK(S().clockField == anim::CF_HOUR, "editing again");
    run(16000);
    CHECK(S().clockField == -1 && logged("saved after 15 s"), "saves itself after 15 s");

    holdPad();
    for (int i = 0; i < 4; i++) holdPad();                 // hour -> minute -> day -> month -> year
    CHECK(S().clockField == anim::CF_YEAR, "on the year");
    for (int i = 0; i < 13; i++) tap();
    CHECK(S().setYear == 2040, "2040: %d", S().setYear);
    tap();
    CHECK(S().setYear == 2025, "wraps to 2025: %d", S().setYear);
    int yearBefore = clk::fromSeconds(clockS).year;
    lever(LEVER_MODE, POS_UP);
    CHECK(S().clockField == -1 && logged("(mode changed)") && clk::fromSeconds(clockS).year == 2025,
          "Faces mode saves it (year %d, was %d)", clk::fromSeconds(clockS).year, yearBefore);
    run(1700);

    lever(LEVER_MODE, POS_MID); run(1700);
    holdPad();                                             // set 23:xx: night rules settle quietly
    for (int i = 0; i < 7; i++) tap();                     // 16 -> 23
    CHECK(S().setHour == 23, "hour 23: %d", S().setHour);
    clearHistory();
    run(16000);
    CHECK(S().nightMode && S().expression == face::EXPR_SLEEPY && !played(art::SND_GOODNIGHT), "night, asleep, no goodnight jingle");
    lever(LEVER_MODE, POS_UP); run(1700);

    printf("17. Switch 3 down: the games menu\n");
    at(12, 0, 0);
    run(2000);
    clearHistory();
    lever(LEVER_MODE, POS_DOWN);                           // a jump: through TIME quietly
    CHECK(S().features[F_GAMES] && !S().features[F_MODE] && strstr(S().eventLabel, "Switch 3: GAMES"), "%s", S().eventLabel);
    CHECK(S().transition == anim::TR_GAMES && !S().reversed, "games animation forwards (%d)", S().transition);
    CHECK(!played(art::SND_MODE_TIME) && logged("switch 3: TIME"), "the middle step is quiet");
    CHECK(pixel(121, 36) && !pixel(121, 29), "lever marker at the bottom");
    run(1700);
    CHECK(S().gameMode == game::MENU && S().gameIndex == game::G_FLIGHT && !S().gameRunning, "menu on Flight");
    CHECK(litPixels > 500, "menu card drawn (%d px)", litPixels);
    tap();
    CHECK(S().gameIndex == game::G_STACK && played(art::SND_G_MOVE), "tap: next game");
    run(400);
    tap(); run(400);
    CHECK(S().gameIndex == game::G_RUN, "Robo Run");
    tap(); run(400);
    CHECK(S().gameIndex == game::G_FLIGHT, "round to Flight");

    printf("18. Flight: hold to play, the pad acts as it goes down, crash, retry, menu\n");
    clearHistory();
    holdPad();
    CHECK(S().gameMode == game::READY && S().gameRunning && played(art::SND_G_START), "hold: ready");
    run(500);
    clearHistory();
    padDown(ms);
    CHECK(S().gameMode == game::PLAYING && played(art::SND_G_FLAP), "flaps the moment the pad goes down");
    run(100); padUp(ms); run(50);
    CHECK(S().gameMode == game::PLAYING, "release is not a tap");
    run(5000);                                             // no more flaps: falls and crashes
    CHECK(S().gameMode == game::OVER && played(art::SND_G_CRASH) && played(art::SND_G_OVER), "game over (%d)", S().gameMode);
    CHECK(S().best[game::G_FLIGHT] == 0 && bestSaves == 0, "score 0 is no best");
    CHECK(logged("FLIGHT: game over, score 0"), "logged");
    tap();
    CHECK(S().gameMode == game::READY, "tap: retry");
    holdPad();
    CHECK(S().gameMode == game::PAUSED, "hold: the press starts it, the hold pauses (%d)", S().gameMode);
    holdPad();
    CHECK(S().gameMode == game::MENU && !S().gameRunning, "hold when paused: back to the menu");

    printf("19. Robo Run: a new best is kept\n");
    tap(); run(400); tap(); run(400);                      // Robo Run
    holdPad(); run(300);
    clearHistory();
    tap();                                                 // starts, and jumps
    CHECK(S().gameMode == game::PLAYING && played(art::SND_G_JUMP), "jumps");
    run(20000);                                            // never jumps again: hits the first obstacle
    CHECK(S().gameMode == game::OVER && S().gameScore > 0, "crashed with %d points", S().gameScore);
    CHECK(S().best[game::G_RUN] == (uint32_t)S().gameScore && played(art::SND_G_BEST), "new best %u", S().best[game::G_RUN]);
    CHECK(bestSaves == 1 && savedBest[game::G_RUN] == S().best[game::G_RUN], "saved to flash (%d)", bestSaves);
    uint32_t runBest = S().best[game::G_RUN];
    tap();                                                 // play again, crash at once: not a best
    run(300);
    clearHistory();
    tap();
    run(20000);
    CHECK(S().gameMode == game::OVER && S().best[game::G_RUN] >= runBest, "over again");
    CHECK(bestSaves == 1 || S().best[game::G_RUN] > runBest, "only a new best is saved");
    holdPad();

    printf("20. Stack: pause, resume, leaving switch 3 pauses, mute\n");
    tap(); run(400);                                       // Robo Run -> Flight
    tap(); run(400);                                       // Stack
    CHECK(S().gameIndex == game::G_STACK, "on Stack (%d)", S().gameIndex);
    holdPad(); run(300);
    clearHistory();
    tap();
    CHECK(S().gameMode == game::PLAYING && !played(art::SND_G_DROP), "the first tap only starts the block");
    run(1000);
    clearHistory();
    holdPad();
    CHECK(S().gameMode == game::PAUSED && played(art::SND_G_PAUSE), "hold pauses");
    tap();
    CHECK(S().gameMode == game::PLAYING, "tap resumes");
    lever(LEVER_MODE, POS_MID);
    CHECK(S().gameMode == game::PAUSED && !S().features[F_GAMES], "leaving GAMES pauses it");
    run(1700);
    CHECK(S().screen >= 0 && S().gameRunning, "Time mode, the game kept");
    lever(LEVER_MODE, POS_DOWN);
    CHECK(S().transition == anim::TR_GAMES && S().gameMode == game::PAUSED, "back to the paused game");
    run(1700);
    tap();
    CHECK(S().gameMode == game::PLAYING, "carries on");
    lever(LEVER_SOUND, POS_DOWN);                          // the mute animation pauses the game
    run(1700);
    CHECK(S().gameMode == game::PAUSED, "a switch animation pauses the game");
    tap();
    clearHistory();
    for (int i = 0; i < 5; i++) { tap(); run(300); }
    CHECK(!playedAnyGameSound(), "muted: no game sounds");
    lever(LEVER_SOUND, POS_MID); run(1700);
    CHECK(S().gameRunning, "a game in progress (%d)", S().gameMode);

    // Stack never ends by itself, and a switch animation pauses it without a
    // press (every press in play drops a block), so the timings below are safe
    printf("21. Events and games: 18:00 and 23:00 wait, the alarm interrupts\n");
    for (int i = 0; i < 3 && S().gameMode != game::MENU; i++) holdPad();
    CHECK(S().gameMode == game::MENU && S().gameIndex == game::G_STACK, "Stack's card (%d)", S().gameMode);
    holdPad(); run(300); tap();                            // a fresh Stack game, playing
    CHECK(S().gameMode == game::PLAYING, "playing Stack");
    clearHistory();
    at(17, 59, 58);
    run(4000);
    CHECK(!S().eventActive && logged("skipped, a game is being played"), "18:00 waits for no one: skipped");
    CHECK(S().gameMode == game::PLAYING, "still playing");
    clearHistory();
    at(22, 59, 58);
    run(4000);
    CHECK(!S().eventActive && logged("Goodnight: skipped, a game is being played") && S().nightMode,
          "goodnight skipped, but night rules start");
    at(12, 0, 0);
    run(1000);
    lever(LEVER_ANIMATIONS, POS_UP);
    CHECK(S().gameMode == game::PAUSED, "a switch animation pauses it");
    run(1700);
    clearHistory();
    at(17, 59, 58);
    run(4000);
    CHECK(S().eventActive && strstr(S().eventLabel, "18:00"), "paused: the 18:00 event shows (%s)", S().eventLabel);
    run(6000);
    tap();
    CHECK(S().gameMode == game::PLAYING, "resumed");
    setAlarm(12, 30);
    lever(LEVER_SOUND, POS_UP);                            // arming: the switch animation pauses the game
    run(1700);
    tap();                                                 // resume
    CHECK(S().gameMode == game::PLAYING, "playing again");
    at(12, 29, 58);
    run(4000);
    CHECK(S().ringing && S().gameMode == game::PAUSED, "the alarm interrupts and pauses the game");
    clearHistory();
    holdPad();
    CHECK(!S().ringing && S().gameMode == game::PAUSED, "hold stops the alarm, not the game");
    run(2000);
    tap();
    CHECK(S().gameMode == game::PLAYING, "and the game carries on");
    lever(LEVER_SOUND, POS_MID); run(1700);
    lever(LEVER_ANIMATIONS, POS_MID); run(1700);

    printf("22. Best scores come back at power-on and can be reset\n");
    const uint32_t stored[game::GAME_COUNT] = { 12, 34, 560 };
    const uint8_t inGames[LEVER_COUNT] = { POS_MID, POS_MID, POS_DOWN };
    powerOn(inGames, 12, 0, stored);
    run(500);
    CHECK(S().best[0] == 12 && S().best[1] == 34 && S().best[2] == 560, "loaded");
    CHECK(S().features[F_GAMES] && S().gameMode == game::MENU && litPixels > 500, "starts in the games menu");
    resetBestScores();
    CHECK(S().best[2] == 0 && savedBest[2] == 0, "reset and saved");

    printf("23. Birthday code with a real hand on switch 1 (bounce, quick flicks)\n");
    powerOn(defaults, 12, 0);
    run(500);
    // Middle, up, middle, up: quick flicks that rest in the middle for 80 ms
    const Step quick[] = { { POS_UP, 150 }, { POS_MID, 80 }, { POS_UP, 150 }, { POS_MID, 80 } };
    clearHistory();
    bool oldWorks = handOnSwitch1(quick, 4, true);
    printf("      20 Nov reader: %s, %d move(s) counted\n", oldWorks ? "started" : "did NOT start",
           countLogged("Switch 1:"));
    CHECK(!oldWorks, "the bug: the 20 Nov reader misses quick flicks into the middle");
    clearHistory();
    CHECK(handOnSwitch1(quick, 4, false) && logged("secret code on switch 1 entered"), "quick flicks start the birthday");
    // The same, slower and faster
    const Step slow[] = { { POS_UP, 400 }, { POS_MID, 400 }, { POS_UP, 400 }, { POS_MID, 400 } };
    CHECK(handOnSwitch1(slow, 4, false), "slow flicks");
    const Step fast[] = { { POS_UP, 60 }, { POS_MID, 45 }, { POS_UP, 60 }, { POS_MID, 45 } };
    CHECK(handOnSwitch1(fast, 4, false), "very fast flicks (45 ms in the middle)");
    // Using the bottom half instead: middle, down, middle, down
    const Step low[] = { { POS_DOWN, 120 }, { POS_MID, 70 }, { POS_DOWN, 120 }, { POS_MID, 70 } };
    CHECK(handOnSwitch1(low, 4, false), "middle, down, middle, down");
    // End to end: the lever crosses the middle in 8 ms, each flick counts twice
    const Step ends[] = { { POS_UP, 200 }, { POS_MID, 8 }, { POS_DOWN, 200 }, { POS_MID, 8 }, { POS_UP, 200 } };
    CHECK(handOnSwitch1(ends, 5, false), "flicks from end to end");
    // Three moves are not enough, however quick (switch 1 starts up after the last one)
    const Step three[] = { { POS_MID, 80 }, { POS_UP, 150 }, { POS_MID, 80 } };
    clearHistory();
    CHECK(!handOnSwitch1(three, 3, false) && logged("released after 3 switch moves, no code"), "three moves: cancelled");
    // Without the pad, switch 1 still ignores a quick pass through the middle
    LeverReader r;
    r.begin(true, false, 0);
    int moves = 0;
    for (uint32_t t = 1; t <= 300; t++) {
        uint8_t p = t < 100 ? POS_UP : t < 108 ? POS_MID : POS_DOWN;
        if (r.update(p == POS_UP, p == POS_DOWN, t, middleSettleMs(LEVER_ANIMATIONS, false))) moves++;
    }
    CHECK(moves == 1 && r.stable == POS_DOWN, "pad not held: a flick end to end is one move (%d)", moves);

    printf("24. The other codes: switch 2 a secret message, switch 3 a secret animation\n");
    powerOn(defaults, 12, 0);
    run(500);
    // Switch 3, Faces up, Time middle: time, faces, time, faces
    const Step mode[] = { { POS_MID, 90 }, { POS_UP, 150 }, { POS_MID, 90 }, { POS_UP, 150 } };
    int animations = 0;
    for (int i = 0; i < 6; i++) {
        clearHistory();
        handOnSwitch(LEVER_MODE, mode, 4, false);
        if (codeResult == "animation" && logged("secret code on switch 3 entered")) animations++;
        else printf("      switch 3 code gave '%s'\n", codeResult.c_str());
    }
    CHECK(animations == 6, "Faces/Time flicks play a secret animation (%d of 6)", animations);
    CHECK(!logged("Secret animation: Random") && !logged("message"), "never one of the messages");
    CHECK(S().features[F_MODE], "back in Faces mode");
    // Starting in Time mode on the clock, holding the pad a second first:
    // the hold opens the clock setting, which must close without saving
    lever(LEVER_MODE, POS_MID); run(1700);
    for (int i = 0; i < 3 && S().screen != 0; i++) tap();
    CHECK(S().screen == 0 && !S().features[F_MODE], "Time mode, clock screen");
    savedClock = -1;
    clearHistory();
    const Step fromTime[] = { { POS_UP, 150 }, { POS_MID, 90 }, { POS_UP, 150 }, { POS_MID, 90 } };
    handOnSwitch(LEVER_MODE, fromTime, 4, false, 1200);
    CHECK(codeResult == "animation" && logged("clock setting closed, nothing saved"), "held first: the code still works");
    CHECK(savedClock == -1 && S().clockField == -1 && !logged("(mode changed)"), "the clock was not rewritten");
    CHECK(!S().features[F_MODE], "ends in Time mode, where it started");
    lever(LEVER_MODE, POS_UP); run(1700);
    // Switch 2: sound only <-> sound + alarm
    const Step sound[] = { { POS_UP, 120 }, { POS_MID, 70 }, { POS_UP, 120 }, { POS_MID, 70 } };
    int messages = 0;
    for (int i = 0; i < 6; i++) {
        clearHistory();
        handOnSwitch(LEVER_SOUND, sound, 4, false);
        if (codeResult == "message" && played(art::SND_MESSAGE)) messages++;
    }
    CHECK(messages == 6, "switch 2 flicks show a secret message (%d of 6)", messages);
    CHECK(S().features[F_SOUND] && !S().features[F_ALARM], "switch 2 back where it started");
    // Moves on different switches don't add up
    const Step two1[] = { { POS_UP, 150 }, { POS_MID, 90 } };
    const Step two3[] = { { POS_MID, 90 }, { POS_UP, 150 } };
    clearHistory();
    padDown(ms); run(300);
    lever(LEVER_ANIMATIONS, two1[0].pos); run(150); lever(LEVER_ANIMATIONS, two1[1].pos); run(150);
    lever(LEVER_MODE, two3[0].pos); run(150); lever(LEVER_MODE, two3[1].pos); run(150);
    padUp(ms); run(50);
    CHECK(!S().birthday && !(S().eventActive && strstr(S().eventLabel, "Secret")) && logged("released after 4 switch moves, no code"),
          "two moves each on two switches: nothing");
    run(2000);

    printf("\n%d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
