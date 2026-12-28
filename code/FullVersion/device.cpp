// device.cpp - the makeup stand's behaviour
// ---------------------------------------------------------------------
// Ported from the OLED Face Simulator's device script. Function names
// match the simulator's, so the two can be read side by side.
// ---------------------------------------------------------------------
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "device.h"
#include "anims.h"
#include "assets.h"
#include "expressions.h"

namespace dev {

using namespace face;
using art::SND_NONE;

// =====================================================================
// Tables
// =====================================================================
const char *const LEVER_NAMES[LEVER_COUNT] = { "Animations", "Sound & alarm", "Mode" };
const char *const POS_LABELS[LEVER_COUNT][3] = {
    { "ANIM + RANDOM", "ANIM ONLY", "ALL OFF" },
    { "SOUND + ALARM", "SOUND ONLY", "MUTE" },
    { "FACES", "TIME", "GAMES" },
};
const char *const POS_NAMES[3] = { "up", "middle", "down" };

// STEP_FEATURE: which feature the up-middle and middle-down steps change
static const uint8_t STEP_UPPER[LEVER_COUNT] = { F_RANDOM, F_ALARM, F_MODE };
static const uint8_t STEP_LOWER[LEVER_COUNT] = { F_ANIMATIONS, F_SOUND, F_GAMES };
static const uint8_t FEATURE_LEVER[FEATURE_COUNT] = {
    LEVER_ANIMATIONS, LEVER_ANIMATIONS, LEVER_SOUND, LEVER_SOUND, LEVER_MODE, LEVER_MODE,
};
static const uint8_t FEATURE_TRANSITION[FEATURE_COUNT] = {
    anim::TR_RANDOM, anim::TR_ANIMATIONS, anim::TR_ALARM, anim::TR_SOUND, anim::TR_MODE, anim::TR_GAMES,
};

// Lower number wins, as in the design's event hierarchy
enum Kind : uint8_t { K_TOUCH = 1, K_ALARM = 2, K_GREETING = 3, K_SWITCH = 4, K_SCHEDULED = 5 };

enum Screen : uint8_t { SCREEN_CLOCK, SCREEN_ALARM, SCREEN_PHOTOS, SCREEN_COUNT };
static const char *const SCREEN_NAMES[SCREEN_COUNT] = { "Clock", "Alarm", "Photos folder" };

// The 18:00 pool
enum Pool : uint8_t {
    P_BANNER, P_HEARTS, P_FLOWERS, P_CUTE, P_SPARKLES, P_WAVE, P_COMPLIMENT, P_FINGER, P_WORKOUT, P_STUDY, P_MOTIVATION,
};
const char *const POOL_NAMES[] = {
    "Banner flyby", "Heart animation", "Flowers", "Random cute message", "Sparkles across the screen", "Waves at you",
    "Random compliment", "Middle finger", "Workout", "Study", "Motivational message",
};
const int POOL_COUNT = sizeof(POOL_NAMES) / sizeof(POOL_NAMES[0]);
static const uint8_t POOL_SOUNDS[] = {
    art::SND_PROPELLER, art::SND_HEARTS, art::SND_FLOWERS, art::SND_MESSAGE, art::SND_SPARKLES, art::SND_HI,
    art::SND_MESSAGE, art::SND_RASPBERRY, art::SND_WORKOUT, art::SND_STUDY, art::SND_MESSAGE,
};
static const char *const WORKOUT_NAMES[anim::WORKOUT_COUNT] = { "deadlift", "bench press", "pull-ups" };

// Birthday steps. autoMs: moves on by itself; lockMs: ignores touches until then
static const struct {
    const char *label;
    uint32_t autoMs;
    uint32_t lockMs;
    uint8_t sound;
} BOOT_STEPS[anim::BOOT_STEP_COUNT] = {
    { "Happy birthday", 0, 0, art::SND_BIRTHDAY_SONG },     // the tune carries on over the cake
    { "Birthday cake", 0, 0, SND_NONE },
    { "Candle blown out", anim::BLOWOUT_MS, 0, art::SND_BLOWOUT },
    { "Present", 0, 0, SND_NONE },
    { "Present opened", 0, anim::OPEN_MS, art::SND_PRESENT_OPEN },
    { "Wave", anim::WAVE_MS, 0, art::SND_HI },
};

static const int RANDOM_EVENT_HOUR = 18;   // once a day, so it stays a surprise
static const int MORNING_HOUR = 7;
static const int NIGHT_HOUR = 23;

// =====================================================================
// State
// =====================================================================
static Hal H;
static uint8_t lever[LEVER_COUNT];      // Pos of each lever
static bool sw[FEATURE_COUNT];          // the features those positions give

static int alarmH = 6, alarmM = 45;
static struct { bool active; int field; uint32_t lastTouch; } edit;   // field: anim::AlarmEdit
static struct {
    bool active;
    int field;                          // anim::ClockField
    uint32_t lastTouch;
    int h, m, day, month, year;
} clockEdit;                            // setting the time and date
static bool snoozed = false;
static Seconds snoozeUntil = 0;

static int current = EXPR_SMILEY;       // face index
static int screenIndex = SCREEN_CLOCK;
static int photoOpen = -1;              // -1 = on the folder screen
static uint32_t photoChangedAt = 0;
static uint32_t exprStart = 0;

enum Draw : uint8_t {
    D_NONE, D_TRANSITION, D_MORNING, D_NIGHT, D_RINGING, D_SNOOZE, D_STOPPED,
    D_HEARTS, D_FLOWERS, D_SPARKLES, D_WAVE, D_FINGER, D_WORKOUT, D_STUDY, D_MESSAGE, D_BANNER,
};
static struct {
    bool active;
    uint8_t priority;
    char label[200];
    uint32_t start, endsAt;
    uint8_t draw;
    uint8_t param;          // transition, workout or message kind
    uint8_t param2;         // message index, or where the lever landed
    bool reverse;           // switch animations play backwards when a feature turns on
    bool ringing;
    bool stopAlarmAtEnd;
} event;

static struct {
    bool active;
    int step;
    uint32_t start;
    bool hasEnd;
    uint32_t endsAt;
} boot;

static Face state;
static uint32_t lastActionTime = 0, actionInterval = 2000;
static uint32_t lastBlinkTime = 0, blinkInterval = 3000;
static bool isBlinking = false;
static int glanceX = 0, glanceY = 0;

static Seconds clockNow = 0, lastClock = 0;
static bool nightMode = false;
static bool sleepReturnSet = false;
static Seconds sleepReturnAt = 0;

// Touchpad
static bool pressed = false;
static uint32_t pressStart = 0;
static bool holdPending = false;        // the 0.8 s hold has not fired yet
static bool holdDone = false;
// Secret codes: move times per switch during the current press
static uint32_t codeFlipTimes[LEVER_COUNT][16];
static int codeFlips[LEVER_COUNT];
static int codeArmed = -1;              // the switch whose code is complete: acts on release
static uint32_t nextRandomExprAt = 0;   // switch 1 up: the next random expression
static bool holdOpenedEdit = false;     // this press's 0.8 s hold opened the clock or alarm setting

// Minigames (switch 3 down): best scores are kept between visits
static game::Arcade arcade;
static bool pressUsedByGame = false;    // the pad press went to a game, so its release is not a tap
static uint32_t lastUpdateMs = 0;

// =====================================================================
// Little helpers
// =====================================================================
static bool facesMode() { return sw[F_MODE]; }
static bool timeMode() { return !sw[F_MODE] && !sw[F_GAMES]; }
static bool animationsOn() { return sw[F_ANIMATIONS]; }
static bool due(uint32_t now, uint32_t at) { return (int32_t)(now - at) >= 0; }

static void logLine(const char *tag, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
static void logLine(const char *tag, const char *fmt, ...) {
    char text[160];
    va_list args;
    va_start(args, fmt);
    vsnprintf(text, sizeof(text), fmt, args);
    va_end(args);
    if (H.log) H.log(tag, text);
}

// "06:45" (out must hold 6 characters)
static void alarmText(char *out) {
    out[0] = '0' + alarmH / 10 % 10;
    out[1] = '0' + alarmH % 10;
    out[2] = ':';
    out[3] = '0' + alarmM / 10 % 10;
    out[4] = '0' + alarmM % 10;
    out[5] = '\0';
}

static bool isNightTime(Seconds s) {
    int h = clk::fromSeconds(s).hour;
    return h >= NIGHT_HOUR || h < MORNING_HOUR;
}

static bool isRinging() { return event.active && event.ringing; }

// One voice, like the board. Switch 2 down mutes everything (the alarm can
// only be armed with switch 2 up), and nothing talks over a ringing alarm.
static bool playSound(uint8_t id, bool force = false) {
    if (id >= art::SOUND_COUNT) return false;
    if (!sw[F_SOUND] && !force) return false;
    if (H.currentSound() == art::SND_ALARM && isRinging() && id != art::SND_ALARM) return false;
    H.playSound(id);
    return true;
}

// =====================================================================
// Faces
// =====================================================================
static void restartIdleTimers(uint32_t now) {
    lastActionTime = now;
    lastBlinkTime = now;
}

static void centreEyes() {
    glanceX = 0;
    glanceY = 0;
}

static void saccade() {
    glanceX = H.random(-10, 11);
    glanceY = H.random(-5, 4);
}

static void setExpression(int i, uint32_t now) {
    current = ((i % EXPRESSION_COUNT) + EXPRESSION_COUNT) % EXPRESSION_COUNT;
    exprStart = now;
    centreEyes();
    lastActionTime = now;
    // The next random expression comes 45 to 90 s after any change, tap or random
    nextRandomExprAt = now + H.random(RANDOM_EXPR_MIN_MS, RANDOM_EXPR_MAX_MS);
    if (!animationsOn()) state = targetsFor(EXPRESSIONS[current]);
}

// A face change made by someone. At night it arms the 30 min fall-back-asleep
// timer, restarting on every change.
static void userSetExpression(int i, uint32_t now) {
    setExpression(i, now);
    if (nightMode && facesMode()) {
        sleepReturnSet = current != EXPR_SLEEPY;
        sleepReturnAt = clockNow + SLEEP_RETURN_S;
    }
}

static void goToSleep(uint32_t now, const char *reason) {
    sleepReturnSet = false;
    isBlinking = false;
    setExpression(EXPR_SLEEPY, now);
    if (reason) logLine("night", "%s", reason);
}

// =====================================================================
// Events, with the design's priority order
// =====================================================================
static bool startEvent(uint8_t priority, const char *label, uint32_t ms, uint8_t draw, uint32_t now,
                       uint8_t param = 0, bool reverse = false) {
    const char *tag = priority == K_SWITCH ? "switch" : priority == K_ALARM ? "alarm" : "event";
    if (boot.active) {
        logLine(tag, "%s: skipped, birthday sequence is playing", label);
        return false;
    }
    if (event.active && event.priority < priority) {
        logLine(tag, "%s: skipped, %s has priority", label, event.label);
        return false;
    }
    // The 18:00 event and the 07:00 / 23:00 messages never interrupt a game in play
    if (sw[F_GAMES] && (priority == K_SCHEDULED || priority == K_GREETING) &&
        (arcade.mode == game::PLAYING || arcade.mode == game::READY)) {
        logLine(tag, "%s: skipped, a game is being played", label);
        return false;
    }
    memset(&event, 0, sizeof(event));
    event.active = true;
    event.priority = priority;
    snprintf(event.label, sizeof(event.label), "%s", label);
    event.start = now;
    event.endsAt = now + ms;
    event.draw = draw;
    event.param = param;
    event.reverse = reverse;
    logLine(tag, "%s: playing%s", label, reverse ? " (reversed)" : "");
    return true;
}

static void stopAlarm(uint32_t now, bool automatic);

static void endEvent(uint32_t now) {
    bool stop = event.active && event.stopAlarmAtEnd;
    event.active = false;
    restartIdleTimers(now);
    if (stop) stopAlarm(now, true);
}

// Good morning happens once, at whichever comes first: 07:00 or stopping
// the alarm during the night. Whichever comes second finds the night over.
static void greeting(bool morning, bool scheduled, uint32_t now) {
    if (morning && scheduled) {
        if (!nightMode) {
            logLine("event", "07:00 good morning: skipped, already awake");
            return;
        }
        if (isRinging()) {
            logLine("event", "07:00 good morning: waiting until the alarm is stopped");
            return;
        }
    }
    // The face changes even if a higher-priority event stops the greeting showing
    if (!morning) {
        if (startEvent(K_GREETING, "Goodnight", EVENT_MS, D_NIGHT, now)) playSound(art::SND_GOODNIGHT);
        nightMode = true;
        goToSleep(now, nullptr);
        logLine("night", "night rules on: sleeping face, random expressions paused");
    } else {
        if (startEvent(K_GREETING, "Good morning", EVENT_MS, D_MORNING, now)) playSound(art::SND_GOOD_MORNING);
        nightMode = false;
        sleepReturnSet = false;
        setExpression(EXPR_SMILEY, now);
        restartIdleTimers(now);
        logLine("night", "night rules off: Smiley, random expressions resume");
    }
}

// priority: K_SCHEDULED at 18:00, K_TOUCH for a secret code
static void playPoolEvent(int which, const char *prefix, uint32_t now, uint8_t priority = K_SCHEDULED) {
    char label[96];
    snprintf(label, sizeof(label), "%s%s", prefix, POOL_NAMES[which]);

    int kind = which == P_CUTE ? art::MSG_CUTE : which == P_COMPLIMENT ? art::MSG_COMPLIMENT
             : which == P_MOTIVATION ? art::MSG_MOTIVATION : -1;
    if (kind >= 0) {
        // Messages pick one line each time and stay up a little longer
        int index = H.random(0, art::MESSAGE_COUNTS[kind]);
        char full[200];
        snprintf(full, sizeof(full), "%s: \"%s\"", label, art::MESSAGES[kind][index].text);
        if (startEvent(priority, full, MESSAGE_MS, D_MESSAGE, now, kind)) {
            event.param2 = index;
            playSound(art::SND_MESSAGE);
        }
        return;
    }

    if (which == P_BANNER) {
        // A duck or a plane, and one of the cute messages short enough for a banner
        bool duck = H.random(0, 2) != 0;
        int fit[32], n = 0;
        for (int i = 0; i < art::MESSAGE_COUNTS[art::MSG_CUTE] && n < 32; i++)
            if (anim::bannerFits(art::MESSAGES[art::MSG_CUTE][i])) fit[n++] = i;
        if (!n) return;
        int index = fit[H.random(0, n)];
        const art::Message &msg = art::MESSAGES[art::MSG_CUTE][index];
        char full[200];
        snprintf(full, sizeof(full), "%s (%s): \"%s\"", label, duck ? "duck" : "plane", msg.text);
        if (startEvent(priority, full, anim::flybyMs(msg, duck), D_BANNER, now, duck)) {
            event.param2 = index;
            playSound(duck ? art::SND_QUACK : art::SND_PROPELLER);
        }
        return;
    }

    uint8_t draw = D_NONE, param = 0;
    switch (which) {
        case P_HEARTS:   draw = D_HEARTS; break;
        case P_FLOWERS:  draw = D_FLOWERS; break;
        case P_SPARKLES: draw = D_SPARKLES; break;
        case P_WAVE:     draw = D_WAVE; break;
        case P_FINGER:   draw = D_FINGER; break;
        case P_STUDY:    draw = D_STUDY; break;
        case P_WORKOUT: {
            param = H.random(0, anim::WORKOUT_COUNT);        // one of the three, picked each time
            draw = D_WORKOUT;
            size_t len = strlen(label);
            snprintf(label + len, sizeof(label) - len, " (%s)", WORKOUT_NAMES[param]);
            break;
        }
    }
    if (startEvent(priority, label, EVENT_MS, draw, now, param)) playSound(POOL_SOUNDS[which]);
}

// Switch 2 code: a message from the same lists as the 18:00 event
static void showSecretMessage(uint32_t now) {
    int kind = H.random(0, art::MSG_KIND_COUNT);
    int index = H.random(0, art::MESSAGE_COUNTS[kind]);
    event.active = false;                               // replaces the switch animation still playing
    char label[200];
    snprintf(label, sizeof(label), "Secret message: \"%s\"", art::MESSAGES[kind][index].text);
    if (startEvent(K_TOUCH, label, MESSAGE_MS, D_MESSAGE, now, kind)) {
        event.param2 = index;
        playSound(art::SND_MESSAGE);
    }
}

// Switch 3 code: one of the 18:00 animations (the messages have their own code on switch 2)
static void showSecretAnimation(uint32_t now) {
    static const uint8_t ANIMS[] = { P_BANNER, P_HEARTS, P_FLOWERS, P_SPARKLES, P_WAVE, P_FINGER, P_WORKOUT, P_STUDY };
    int which = ANIMS[H.random(0, sizeof(ANIMS))];
    event.active = false;                               // replaces the switch animation still playing
    playPoolEvent(which, "Secret animation: ", now, K_TOUCH);
}

// =====================================================================
// Alarm
// =====================================================================
static void saveAlarmEdit(const char *why) {
    edit.active = false;
    logLine("alarm", "set to %02d:%02d (%s)%s", alarmH, alarmM, why,
            sw[F_ALARM] ? "" : ", but switch 2 isn't up so it won't ring");
    if (H.alarmSaved) H.alarmSaved(alarmH, alarmM);
}

static void startAlarmEdit(uint32_t now) {
    edit.active = true;
    edit.field = anim::EDIT_HOUR;
    edit.lastTouch = now;
    logLine("alarm", "setting the alarm: tap adds an hour, hold for minutes");
}

// =====================================================================
// Setting the time and date (hold on the clock screen)
// Fields in order; tap adds 1, hold moves on, hold on the year saves.
// =====================================================================
static const char *const CLOCK_FIELD_LOG[anim::CLOCK_FIELD_COUNT] = { "hour", "minute", "day", "month", "year" };

static void startClockEdit(uint32_t now) {
    clk::DateTime t = clk::fromSeconds(clockNow);
    clockEdit.active = true;
    clockEdit.field = anim::CF_HOUR;
    clockEdit.lastTouch = now;
    clockEdit.h = t.hour;
    clockEdit.m = t.minute;
    clockEdit.day = t.day;
    clockEdit.month = t.month;
    clockEdit.year = t.year;
    logLine("clock", "setting the time and date: tap adds 1, hold moves on");
}

static void bumpClockField(uint32_t now) {
    auto &e = clockEdit;
    e.lastTouch = now;
    switch (e.field) {
        case anim::CF_HOUR:   e.h = (e.h + 1) % 24; break;
        case anim::CF_MINUTE: e.m = (e.m + 1) % 60; break;
        case anim::CF_DAY:    e.day = e.day % clk::daysInMonth(e.year, e.month) + 1; break;
        case anim::CF_MONTH:  e.month = e.month % 12 + 1; break;
        default:              e.year = e.year >= YEAR_MAX ? YEAR_MIN : e.year + 1; break;
    }
    int days = clk::daysInMonth(e.year, e.month);
    if (e.day > days) e.day = days;                     // 31/01 -> February becomes 28 or 29
}

static void saveClockEdit(const char *why, uint32_t now) {
    clockEdit.active = false;
    clk::DateTime t = { clockEdit.year, clockEdit.month, clockEdit.day, clockEdit.h, clockEdit.m, 0 };   // seconds reset to 00
    Seconds s = clk::toSeconds(t);
    clockNow = lastClock = s;                           // a jump: nothing skipped over fires
    bool night = isNightTime(s);
    if (night != nightMode) {
        nightMode = night;
        sleepReturnSet = false;
        if (night) goToSleep(now, nullptr);
        else restartIdleTimers(now);
    }
    logLine("clock", "set to %02d:%02d %02d/%02d/%d (%s)", t.hour, t.minute, t.day, t.month, t.year, why);
    if (H.clockSaved) H.clockSaved(s);                  // on the board: write the DS3231
}

static void nextClockField(uint32_t now) {
    clockEdit.lastTouch = now;
    if (clockEdit.field == anim::CF_YEAR) {
        saveClockEdit("saved", now);
        return;
    }
    clockEdit.field++;
    logLine("clock", "now setting the %s", CLOCK_FIELD_LOG[clockEdit.field]);
}

static void ringAlarm(const char *reason, uint32_t now) {
    if (edit.active) saveAlarmEdit("alarm went off");
    if (clockEdit.active) saveClockEdit("alarm went off", now);
    playSound(art::SND_ALARM, true);                    // can only be armed with sound on, but never muted mid-ring
    char label[64], t[6];
    alarmText(t);
    snprintf(label, sizeof(label), "Alarm %s ringing (%s)", t, reason);
    if (startEvent(K_ALARM, label, RING_MAX_MS, D_RINGING, now)) {
        event.ringing = true;
        event.stopAlarmAtEnd = true;
    }
}

static void snoozeAlarm(uint32_t now) {
    event.active = false;
    H.stopSound();
    playSound(art::SND_SNOOZE);
    snoozed = true;
    snoozeUntil = clockNow + SNOOZE_MIN * 60;
    clk::DateTime t = clk::fromSeconds(snoozeUntil);
    logLine("alarm", "snoozed until %02d:%02d", t.hour, t.minute);
    startEvent(K_ALARM, "Snoozed", SNOOZE_ANIM_MS, D_SNOOZE, now);
}

static void stopAlarm(uint32_t now, bool automatic) {
    event.active = false;
    snoozed = false;
    if (H.currentSound() == art::SND_ALARM) H.stopSound();
    logLine("alarm", "%s", automatic ? "rang for 5 min with no touch, stopped" : "stopped");
    if (nightMode) {
        greeting(true, false, now);                     // stopping it during the night counts as waking up
    } else if (startEvent(K_ALARM, "Alarm stopped", SWITCH_ANIM_MS, D_STOPPED, now)) {
        playSound(art::SND_ALARM_STOPPED);
    }
}

// =====================================================================
// Schedule: fire anything whose time falls between the last update and this one
// =====================================================================
static Seconds lastOccurrence(Seconds now, int hour, int minute = 0) {
    Seconds day = now >= 0 ? now / 86400 : (now - 86399) / 86400;
    Seconds t = day * 86400 + hour * 3600 + minute * 60;
    if (t > now) t -= 86400;
    return t;
}

enum DueKind : uint8_t { DUE_MORNING, DUE_NIGHT, DUE_RANDOM, DUE_ALARM, DUE_SNOOZE };

static void checkSchedule(Seconds prev, Seconds now, uint32_t ms) {
    struct { Seconds t; uint8_t kind; } list[5];
    int n = 0;
    Seconds t;
    if ((t = lastOccurrence(now, MORNING_HOUR)) > prev) list[n++] = { t, DUE_MORNING };
    if ((t = lastOccurrence(now, NIGHT_HOUR)) > prev) list[n++] = { t, DUE_NIGHT };
    if ((t = lastOccurrence(now, RANDOM_EVENT_HOUR)) > prev) list[n++] = { t, DUE_RANDOM };
    if (sw[F_ALARM] && (t = lastOccurrence(now, alarmH, alarmM)) > prev) list[n++] = { t, DUE_ALARM };
    if (snoozed && now >= snoozeUntil) list[n++] = { snoozeUntil, DUE_SNOOZE };

    // Stable sort by time: same-time events fire alarm last, so it wins the screen
    for (int i = 1; i < n; i++) {
        auto v = list[i];
        int k = i - 1;
        while (k >= 0 && list[k].t > v.t) { list[k + 1] = list[k]; k--; }
        list[k + 1] = v;
    }
    for (int i = 0; i < n; i++) {
        switch (list[i].kind) {
            case DUE_MORNING: greeting(true, true, ms); break;
            case DUE_NIGHT:   greeting(false, true, ms); break;
            case DUE_RANDOM:  playPoolEvent(H.random(0, POOL_COUNT), "18:00 ", ms); break;
            case DUE_ALARM:   ringAlarm("alarm time", ms); break;
            case DUE_SNOOZE:
                snoozed = false;
                if (sw[F_ALARM]) ringAlarm("snooze over", ms);
                break;
        }
    }
}

// =====================================================================
// Photos
// =====================================================================
static void openPhotos(int index, uint32_t now) {
    photoOpen = index;
    photoChangedAt = now;
    logLine("touch", "opened the photos folder: photo %d of %d", index + 1, anim::photoCount());
}

static void closePhotos(const char *why) {
    if (photoOpen < 0) return;
    photoOpen = -1;
    logLine("touch", "closed the photos folder (%s)", why);
}

// =====================================================================
// Birthday sequence
// =====================================================================
static void armBootStep(uint32_t now) {
    boot.start = now;
    boot.hasEnd = BOOT_STEPS[boot.step].autoMs > 0;
    boot.endsAt = now + BOOT_STEPS[boot.step].autoMs;
    if (BOOT_STEPS[boot.step].sound != SND_NONE) playSound(BOOT_STEPS[boot.step].sound);
}

static void startBoot(int step, uint32_t now) {
    event.active = false;
    boot.active = true;
    boot.step = step;
    armBootStep(now);
    logLine("boot", "%s", BOOT_STEPS[step].label);
}

static void finishBoot(uint32_t now) {
    // The wave face is Happy: ease from it into Smiley rather than cutting
    boot.active = false;
    state = targetsFor(EXPRESSIONS[EXPR_HAPPY]);
    userSetExpression(EXPR_SMILEY, now);
    restartIdleTimers(now);
    logLine("boot", "sequence finished, the face appears");
}

static void nextBootStep(uint32_t now) {
    if (boot.step == anim::BOOT_STEP_COUNT - 1) {
        finishBoot(now);
        return;
    }
    boot.step++;
    armBootStep(now);
    logLine("boot", "%s", BOOT_STEPS[boot.step].label);
}

// A touch moves on, except during steps that play by themselves
static void advanceBoot(uint32_t now) {
    if (BOOT_STEPS[boot.step].autoMs) return;
    if (BOOT_STEPS[boot.step].lockMs && now - boot.start < BOOT_STEPS[boot.step].lockMs) return;   // still opening
    nextBootStep(now);
}

// =====================================================================
// Switches
// =====================================================================
// Secret codes: hold the pad, move one switch four times within 6 s, release.
//   switch 1 (Animations)    -> the birthday sequence
//   switch 2 (Sound & alarm) -> one of the random messages
//   switch 3 (Mode)          -> one of the random animations from the 18:00 pool
// Moves on different switches are counted separately.
static int codeMoves() { return codeFlips[0] + codeFlips[1] + codeFlips[2]; }

static void noteCodeFlip(int which, uint32_t now) {
    // A switch moved while the pad is held: this press is now a code, not a hold or a tap
    holdPending = false;
    holdDone = true;
    if (holdOpenedEdit) {
        // The pad was held 0.8 s before the first move, which opened the clock
        // or alarm setting. Close it unsaved, so a mode change can't write the
        // clock (seconds reset to 00) as a side effect of the code.
        holdOpenedEdit = false;
        if (clockEdit.active) { clockEdit.active = false; logLine("code", "clock setting closed, nothing saved"); }
        if (edit.active) { edit.active = false; logLine("code", "alarm setting closed, nothing saved"); }
    }
    uint32_t *times = codeFlipTimes[which];
    int &n = codeFlips[which];
    if (n < (int)(sizeof(codeFlipTimes[0]) / sizeof(codeFlipTimes[0][0]))) times[n++] = now;
    int kept = 0;
    for (int i = 0; i < n; i++) {
        if (now - times[i] <= CODE_WINDOW_MS) times[kept++] = times[i];
    }
    n = kept;
    if (n >= 4 && codeArmed < 0) {
        codeArmed = which;
        logLine("code", "secret code on switch %d entered: release the pad", which + 1);
    }
}

static void clearCodes() {
    for (int i = 0; i < LEVER_COUNT; i++) codeFlips[i] = 0;
    codeArmed = -1;
}

// Minigames push sound names; play the last one (one voice, so the last one wins)
static void flushArcadeSounds() {
    uint8_t id = game::takeSound(arcade);
    if (id != SND_NONE) playSound(id);
}

// featureValue: what a lever position gives
static bool featureValue(int key) {
    uint8_t p = lever[FEATURE_LEVER[key]];
    if (key == F_RANDOM || key == F_ALARM || key == F_MODE) return p == POS_UP;   // mode true = Faces
    if (key == F_GAMES) return p == POS_DOWN;
    return p != POS_DOWN;                                                         // animations, sound
}

static void applyFeature(int key, bool silent, uint32_t now) {
    int which = FEATURE_LEVER[key];
    sw[key] = featureValue(key);
    bool up = sw[key];
    const char *position = POS_LABELS[which][lever[which]];

    if (key == F_ANIMATIONS) {
        if (up) {
            // Carry on from the still with no jump
            const Expression &ex = EXPRESSIONS[current];
            state = targetsFor(ex);
            exprStart = now - (uint32_t)((ex.thumbT + 1) * LOOP_MS);
            restartIdleTimers(now);
        } else {
            isBlinking = false;
            centreEyes();
        }
    }
    if (key == F_MODE) {
        if (edit.active) saveAlarmEdit("mode changed");
        if (clockEdit.active) saveClockEdit("mode changed", now);
        if (up) {
            closePhotos("mode changed");
            restartIdleTimers(now);
            if (nightMode) goToSleep(now, nullptr);
        }
    }
    if (key == F_RANDOM && up) {
        nextRandomExprAt = now + SWITCH_ANIM_MS + 2500;   // a first change just after the switch animation
    }
    if (key == F_GAMES) {
        if (up) {
            // Switch 3 down: the games menu (or the game you left, paused)
            if (edit.active) saveAlarmEdit("mode changed");
            if (clockEdit.active) saveClockEdit("mode changed", now);
            closePhotos("mode changed");
        } else {
            game::arcadePause(arcade);
        }
    }
    if (key == F_ALARM && !up) {
        // Turning the alarm off silences it and cancels any snooze
        if (isRinging()) {
            event.active = false;
            H.stopSound();
            logLine("alarm", "silenced by switch 2");
        }
        snoozed = false;
    }
    if (!silent && !isRinging()) {
        if (key == F_SOUND) playSound(up ? art::SND_SOUND_ON : art::SND_SOUND_OFF, true);   // the "off" chime plays, then it's quiet
        else if (key == F_ALARM) playSound(up ? art::SND_ALARM_ARMED : art::SND_ALARM_DISARMED);
        else if (key == F_MODE) playSound(up ? art::SND_MODE_FACES : art::SND_MODE_TIME);
    }

    if (silent) {
        logLine("switch", "switch %d: %s", which + 1, position);
        return;
    }
    char label[64];
    if (key == F_ALARM) {
        char t[6];
        alarmText(t);
        snprintf(label, sizeof(label), "Switch %d: %s (alarm %s)", which + 1, position, t);
    } else {
        snprintf(label, sizeof(label), "Switch %d: %s", which + 1, position);
    }
    // Animations play forwards when a feature turns off and backwards when it turns on
    // (games is the other way round: moving down turns it on, so it plays forwards then)
    bool turningOn = key == F_GAMES ? !sw[F_GAMES] : sw[key];
    if (startEvent(K_SWITCH, label, SWITCH_ANIM_MS, D_TRANSITION, now, FEATURE_TRANSITION[key], turningOn)) {
        event.param2 = lever[which];                    // the lever marker on the right edge
    }
}

// moveSwitch: a real lever passes through the middle, so a jump is two
// steps: the first applies quietly, the last plays its animation.
static void moveLever(int which, int target, bool silent, uint32_t now) {
    int from = lever[which];
    if (target == from) return;
    int dir = target > from ? 1 : -1;
    while (from != target) {
        int next = from + dir;
        int key = (from < next ? from : next) == POS_UP ? STEP_UPPER[which] : STEP_LOWER[which];
        lever[which] = next;
        if (pressed && !silent) noteCodeFlip(which, now);   // each switch has its own secret code
        applyFeature(key, silent || next != target, now);
        from = next;
    }
}

void leverMoved(int which, uint8_t pos, uint32_t now) {
    if (which < 0 || which >= LEVER_COUNT || pos > POS_DOWN) return;
    moveLever(which, pos, false, now);
}

// =====================================================================
// Touchpad
// =====================================================================
static void touch(uint32_t now) {
    if (boot.active) {
        advanceBoot(now);
        return;
    }
    if (isRinging()) {
        snoozeAlarm(now);
        return;
    }
    if (clockEdit.active && !event.active) {
        bumpClockField(now);
        return;
    }
    if (edit.active && !event.active) {
        edit.lastTouch = now;
        if (edit.field == anim::EDIT_HOUR) alarmH = (alarmH + 1) % 24;
        else alarmM = (alarmM + 5) % 60;
        return;
    }
    if (event.active) {
        logLine("touch", "ended %s early", event.label);
        endEvent(now);
        return;
    }
    if (facesMode()) {
        userSetExpression(current + 1, now);
        logLine("touch", "face %d, %s", current + 1, EXPRESSIONS[current].name);
    } else if (sw[F_GAMES]) {
        game::arcadeTap(arcade, (uint32_t)H.random(0, 1000000000L));
        flushArcadeSounds();
    } else if (photoOpen >= 0) {
        photoOpen = (photoOpen + 1) % anim::photoCount();
        photoChangedAt = now;
        logLine("touch", "photo %d of %d", photoOpen + 1, anim::photoCount());
    } else {
        screenIndex = (screenIndex + 1) % SCREEN_COUNT;
        logLine("touch", "screen: %s", SCREEN_NAMES[screenIndex]);
    }
}

// Holding the pad on a face plays that face's chirp once
static void playFaceSound() {
    if (!sw[F_SOUND]) {
        logLine("sound", "%s: muted, switch 2 is down", EXPRESSIONS[current].name);
        return;
    }
    playSound(art::SND_FACE_FIRST + current);
    logLine("sound", "%s chirp", EXPRESSIONS[current].name);
}

// Hold actions; returns false when a hold means nothing here (then it counts as a tap)
static bool hold(uint32_t now) {
    if (boot.active) return false;
    if (isRinging()) {
        stopAlarm(now, false);
        return true;
    }
    if (snoozed) {
        // Snoozed: holding ends the alarm now instead of waiting for it to ring again
        logLine("alarm", "snooze cancelled by holding the pad");
        stopAlarm(now, false);
        return true;
    }
    if (event.active) return false;
    if (clockEdit.active) {
        nextClockField(now);
        return true;
    }
    if (edit.active) {
        edit.lastTouch = now;
        if (edit.field == anim::EDIT_HOUR) {
            edit.field = anim::EDIT_MINUTE;
            logLine("alarm", "now setting minutes: tap adds 5 min, hold saves");
        } else {
            saveAlarmEdit("saved");
        }
        return true;
    }
    if (sw[F_GAMES]) {
        int before = arcade.mode;
        game::arcadeHold(arcade, (uint32_t)H.random(0, 1000000000L));
        logLine("touch", "games: %s -> %s", game::MODE_NAMES[before], game::MODE_NAMES[arcade.mode]);
        flushArcadeSounds();
        return true;
    }
    if (timeMode() && screenIndex == SCREEN_ALARM) {
        startAlarmEdit(now);
        holdOpenedEdit = true;
        return true;
    }
    if (timeMode() && screenIndex == SCREEN_CLOCK) {
        startClockEdit(now);
        holdOpenedEdit = true;
        return true;
    }
    if (timeMode() && screenIndex == SCREEN_PHOTOS) {
        if (photoOpen < 0) openPhotos(0, now);
        else closePhotos("hold");
        return true;
    }
    if (facesMode()) {
        playFaceSound();
        return true;
    }
    return false;
}

void padDown(uint32_t now) {
    if (pressed) return;
    pressed = true;
    pressStart = now;
    holdDone = false;
    holdPending = true;
    clearCodes();
    holdOpenedEdit = false;
    // Games react the moment the pad goes down, not when it's released
    pressUsedByGame = sw[F_GAMES] && !boot.active && !event.active && game::arcadePress(arcade);
    if (pressUsedByGame) flushArcadeSounds();
}

void padUp(uint32_t now) {
    if (!pressed) return;
    pressed = false;
    holdPending = false;
    if (codeArmed >= 0) {
        int which = codeArmed;
        clearCodes();
        if (which == LEVER_ANIMATIONS) {
            logLine("code", "pad released: happy birthday");
            startBoot(0, now);
        } else if (which == LEVER_SOUND) {
            logLine("code", "pad released: a secret message");
            showSecretMessage(now);
        } else {
            logLine("code", "pad released: a secret animation");
            showSecretAnimation(now);
        }
        return;
    }
    if (codeMoves()) {
        // A switch moved during this press but no code was finished: do nothing
        logLine("code", "released after %d switch moves, no code", codeMoves());
        clearCodes();
        return;
    }
    if (pressUsedByGame) {
        pressUsedByGame = false;
        return;
    }
    if (!holdDone) touch(now);
}

// =====================================================================
// Setup and the main update
// =====================================================================
void begin(const Hal &hal, const uint8_t levers[LEVER_COUNT], uint32_t now, Seconds clock, int alarmHour, int alarmMinute,
           const uint32_t best[game::GAME_COUNT]) {
    H = hal;
    for (int i = 0; i < LEVER_COUNT; i++) lever[i] = levers[i] <= POS_DOWN ? levers[i] : (uint8_t)POS_MID;
    for (int k = 0; k < FEATURE_COUNT; k++) sw[k] = featureValue(k);
    game::createArcade(arcade, best);
    pressed = false;
    pressUsedByGame = false;
    lastUpdateMs = now;
    if (alarmHour >= 0 && alarmHour < 24 && alarmMinute >= 0 && alarmMinute < 60) {
        alarmH = alarmHour;
        alarmM = alarmMinute;
    }
    memset(&event, 0, sizeof(event));
    memset(&boot, 0, sizeof(boot));
    memset(&edit, 0, sizeof(edit));
    memset(&clockEdit, 0, sizeof(clockEdit));
    clockNow = lastClock = clock;
    nightMode = isNightTime(clock);
    setExpression(nightMode ? EXPR_SLEEPY : EXPR_SMILEY, now);
    state = targetsFor(EXPRESSIONS[current]);
    restartIdleTimers(now);
    logLine("power", "device on, %s mode%s", facesMode() ? "Faces" : sw[F_GAMES] ? "Games" : "Timekeeping",
            nightMode ? ", night: sleeping" : "");
}

void update(uint32_t now, Seconds clock) {
    // The 0.8 s hold fires while the finger is still down
    if (pressed && holdPending && now - pressStart >= HOLD_MS) {
        holdPending = false;
        holdDone = hold(now);
    }

    // Wall clock and the daily schedule
    Seconds prev = lastClock;
    clockNow = clock;
    lastClock = clock;
    if (clock != prev) checkSchedule(prev, clock, now);

    // Night: fall back asleep 30 min after the last change
    if (sleepReturnSet && clock >= sleepReturnAt) {
        if (nightMode && facesMode() && current != EXPR_SLEEPY) goToSleep(now, "30 min since the last change: back to sleep");
        else sleepReturnSet = false;
    }

    if (edit.active && now - edit.lastTouch > EDIT_TIMEOUT_MS) saveAlarmEdit("saved after 15 s with no touch");
    if (clockEdit.active && now - clockEdit.lastTouch > EDIT_TIMEOUT_MS) saveClockEdit("saved after 15 s with no touch", now);
    if (H.currentSound() == art::SND_ALARM && !isRinging()) H.stopSound();

    // Minigames: anything that takes over the screen pauses a game in play
    double dt = (now - lastUpdateMs) / 1000.0;
    lastUpdateMs = now;
    if (dt > 0.1) dt = 0.1;                             // the simulator caps a frame at 100 ms too
    if (sw[F_GAMES] && !boot.active) {
        if (event.active) game::arcadePause(arcade);
        int wasMode = arcade.mode;
        game::arcadeUpdate(arcade, dt);
        if (arcade.mode == game::OVER && wasMode == game::PLAYING) {
            if (arcade.newBest && H.bestSaved) H.bestSaved(arcade.best);
            logLine("games", "%s: game over, score %d%s", game::TITLES[arcade.index], arcade.game.score,
                    arcade.newBest ? " (new best!)" : "");
        }
        flushArcadeSounds();
    }

    // Timed endings: the self-playing birthday steps, switch animations, events
    if (boot.active && boot.hasEnd && due(now, boot.endsAt)) nextBootStep(now);
    if (event.active && due(now, event.endsAt)) endEvent(now);

    // Idle behaviour (lowest priority) runs only when nothing else is on screen
    bool idle = !boot.active && !event.active && facesMode() && animationsOn();
    if (idle) {
        bool movementOn = current != EXPR_SLEEPY;          // the sleeping face never blinks or glances
        bool randomExprOn = sw[F_RANDOM] && !nightMode;
        if (isBlinking && now - lastBlinkTime > 150) {
            isBlinking = false;
            lastBlinkTime = now;
        } else if (!isBlinking && movementOn && now - lastBlinkTime > blinkInterval) {
            isBlinking = true;
            lastBlinkTime = now;
            blinkInterval = H.random(2000, 6000);
        }

        // Random expressions: about once a minute (setExpression times the next one)
        if (randomExprOn && due(now, nextRandomExprAt)) {
            int choices[EXPRESSION_COUNT], n = 0;               // any face but the sleeping one and this one
            for (int i = 0; i < EXPRESSION_COUNT; i++) if (i != EXPR_SLEEPY && i != current) choices[n++] = i;
            int pick = choices[H.random(0, n)];
            logLine("idle", "random expression: %s", EXPRESSIONS[pick].name);
            setExpression(pick, now);
        } else if (!randomExprOn && due(now, nextRandomExprAt)) {
            nextRandomExprAt = now + RANDOM_EXPR_MIN_MS;        // paused (switch or night): keep the timer from piling up
        }
        // Glances and re-centring stay frequent: they're what make it feel alive
        if (now - lastActionTime > actionInterval) {
            lastActionTime = now;
            actionInterval = H.random(1500, 4000);
            long action = H.random(0, 100);
            if (movementOn) {
                if (action < 40) saccade();
                else if (action < 70) centreEyes();
            }
        }
    } else if (isBlinking) {
        isBlinking = false;
    }
}

// =====================================================================
// Drawing
// =====================================================================
static void renderScreen(Canvas &c, uint32_t now) {
    switch (screenIndex) {
        case SCREEN_CLOCK: {
            if (clockEdit.active) {
                anim::clockEditScreen(c, clockEdit.h, clockEdit.m, clockEdit.day, clockEdit.month, clockEdit.year,
                                      clockEdit.field, now);
                break;
            }
            clk::DateTime t = clk::fromSeconds(clockNow);
            anim::clockScreen(c, t.hour, t.minute, clk::weekday(clockNow), t.day, t.month, t.year, sw[F_ALARM]);
            break;
        }
        case SCREEN_ALARM:
            anim::alarmScreen(c, alarmH, alarmM, sw[F_ALARM], edit.active ? edit.field : anim::EDIT_NONE, (now / 350) % 2 == 1);
            break;
        case SCREEN_PHOTOS:
            if (photoOpen < 0) anim::photoFolder(c, animationsOn() ? now : 0, anim::photoCount());   // switch 1 down: still stack
            else anim::photoViewer(c, photoOpen, now - photoChangedAt);
            break;
    }
}

static void renderEvent(Canvas &c, uint32_t now) {
    uint32_t ms = now - event.start;
    uint32_t length = event.endsAt - event.start;
    float secs = ms / 1000.0f;
    float total = length / 1000.0f;
    float u = clampf(ms / (float)length);
    if (event.reverse) u = 1 - u;
    char t[6];
    alarmText(t);

    switch (event.draw) {
        case D_TRANSITION:
            anim::transition(c, event.param, u, t);
            anim::leverIndicator(c, event.param2);
            break;
        case D_MORNING:    anim::morning(c, u); break;
        case D_NIGHT:      anim::night(c, u); break;
        case D_RINGING:    anim::alarmRinging(c, secs, t); break;
        case D_SNOOZE:     anim::alarmSnooze(c, u, SNOOZE_MIN); break;
        case D_STOPPED:    anim::alarmStopped(c, u); break;
        case D_HEARTS:     anim::poolHearts(c, secs, total); break;
        case D_FLOWERS:    anim::poolFlowers(c, ms, length); break;
        case D_SPARKLES:   anim::poolSparkles(c, secs, total); break;
        case D_WAVE:       anim::waveScene(c, secs, total); break;
        case D_FINGER:     anim::poolFinger(c, ms, length); break;
        case D_WORKOUT:    anim::poolWorkout(c, ms, event.param); break;
        case D_STUDY:      anim::poolStudy(c, secs, total); break;
        case D_MESSAGE:    anim::message(c, secs, total, art::MESSAGES[event.param][event.param2], event.param); break;
        case D_BANNER:     anim::bannerFlyby(c, ms / 1000.0, art::MESSAGES[art::MSG_CUTE][event.param2], event.param); break;
        default:           c.clear(); break;
    }
}

void render(Canvas &c, uint32_t now) {
    if (event.active) {
        renderEvent(c, now);
    } else if (boot.active) {
        anim::bootStep(c, boot.step, now - boot.start);
    } else if (sw[F_GAMES]) {
        game::arcadeDraw(c, arcade);
    } else if (!facesMode()) {
        renderScreen(c, now);
    } else {
        const Expression &ex = EXPRESSIONS[current];
        if (!animationsOn()) {
            renderPreview(c, ex);                      // the still pose
            return;
        }
        Face targets = targetsFor(ex);
        if (ex.glance) {
            targets.L.x += glanceX;
            targets.L.y += glanceY;
            targets.R.x += glanceX;
            targets.R.y += glanceY;
            targets.M.x += glanceX * 0.5f;
        }
        easeState(state, targets, EASING, isBlinking);
        uint32_t elapsed = now - exprStart;
        float t = (elapsed % LOOP_MS) / (float)LOOP_MS;     // position in the idle loop
        float p = smooth(elapsed / (float)FADE_MS);         // idle motion fades in
        Frame f = composeFrame(state, ex, t, p);
        renderFace(c, f, ex, t, p);
    }
}

// =====================================================================
// Serial console and tests
// =====================================================================
void setClock(Seconds clock, uint32_t now) {
    clockNow = lastClock = clock;
    // A jump is like the device having been running: settle the night state quietly
    bool night = isNightTime(clock);
    if (night != nightMode) {
        nightMode = night;
        sleepReturnSet = false;
        if (night) goToSleep(now, nullptr);
        else restartIdleTimers(now);
    }
    clk::DateTime t = clk::fromSeconds(clock);
    logLine("clock", "set to %04d-%02d-%02d %02d:%02d:%02d%s", t.year, t.month, t.day, t.hour, t.minute, t.second,
         nightMode ? " (night)" : "");
}

void runRandomEvent(uint32_t now, int which) {
    if (which < 0 || which >= POOL_COUNT) which = H.random(0, POOL_COUNT);
    playPoolEvent(which, "18:00 ", now);
}

void runGreeting(bool morning, uint32_t now) { greeting(morning, false, now); }
void ringAlarmNow(uint32_t now) { ringAlarm("from the serial console", now); }

void startBirthday(uint32_t now) {
    logLine("code", "birthday started from the serial console");
    startBoot(0, now);
}

void setAlarm(int hour, int minute) {
    if (hour < 0 || hour > 23 || minute < 0 || minute > 59) return;
    alarmH = hour;
    alarmM = minute;
    saveAlarmEdit("set from the serial console");
}

void resetBestScores() {
    for (int i = 0; i < game::GAME_COUNT; i++) arcade.best[i] = 0;
    if (H.bestSaved) H.bestSaved(arcade.best);
    logLine("games", "best scores reset");
}

void statusLine(char *out, size_t size) {
    clk::DateTime t = clk::fromSeconds(clockNow);
    char where[48];
    if (facesMode()) snprintf(where, sizeof(where), "Faces");
    else if (sw[F_GAMES]) snprintf(where, sizeof(where), "Games: %s %s", game::TITLES[arcade.index], game::MODE_NAMES[arcade.mode]);
    else snprintf(where, sizeof(where), "%s", SCREEN_NAMES[screenIndex]);
    snprintf(out, size,
             "%04d-%02d-%02d %02d:%02d:%02d | %s | face %d %s | alarm %02d:%02d %s%s | %s%s%s | switches 1 %s, 2 %s, 3 %s"
             " | best %lu/%lu/%lu",
             t.year, t.month, t.day, t.hour, t.minute, t.second,
             where,
             current + 1, EXPRESSIONS[current].name,
             alarmH, alarmM, sw[F_ALARM] ? "on" : "off", snoozed ? " (snoozed)" : "",
             nightMode ? "night" : "day",
             event.active ? " | showing: " : (boot.active ? " | birthday: " : ""),
             event.active ? event.label : (boot.active ? BOOT_STEPS[boot.step].label : ""),
             POS_LABELS[0][lever[0]], POS_LABELS[1][lever[1]], POS_LABELS[2][lever[2]],
             (unsigned long)arcade.best[0], (unsigned long)arcade.best[1], (unsigned long)arcade.best[2]);
}

Snapshot snapshot() {
    Snapshot s;
    s.expression = current;
    s.nightMode = nightMode;
    s.eventActive = event.active;
    s.eventLabel = event.active ? event.label : "";
    s.ringing = isRinging();
    s.snoozed = snoozed;
    s.birthday = boot.active;
    s.birthdayStep = boot.step;
    s.screen = screenIndex;
    s.photo = photoOpen;
    s.alarmHour = alarmH;
    s.alarmMinute = alarmM;
    s.editing = edit.active ? edit.field : anim::EDIT_NONE;
    s.clockField = clockEdit.active ? clockEdit.field : -1;
    s.setHour = clockEdit.h;
    s.setMinute = clockEdit.m;
    s.setDay = clockEdit.day;
    s.setMonth = clockEdit.month;
    s.setYear = clockEdit.year;
    for (int i = 0; i < LEVER_COUNT; i++) s.levers[i] = lever[i];
    for (int k = 0; k < FEATURE_COUNT; k++) s.features[k] = sw[k];
    s.transition = event.active && event.draw == D_TRANSITION ? event.param : -1;
    s.reversed = event.active && event.reverse;
    s.gameMode = arcade.mode;
    s.gameIndex = arcade.index;
    s.gameRunning = arcade.hasGame;
    s.gameScore = arcade.hasGame ? arcade.game.score : 0;
    for (int i = 0; i < game::GAME_COUNT; i++) s.best[i] = arcade.best[i];
    return s;
}

}  // namespace dev
