// anims.h - every picture that is not the live face
// ---------------------------------------------------------------------
// Line-for-line ports of the OLED Face Simulator's drawings: switch
// transitions, good morning / goodnight, the alarm, the Timekeeping
// screens, the photos folder, the birthday sequence and the 18:00 events.
//
// Each function draws one frame. Most take the progress u (0..1) or the
// time since the animation began. They all clear the canvas first.
// No Arduino dependencies, so the desktop harness can check every frame
// against the simulator.
// ---------------------------------------------------------------------
#pragma once
#include <stdint.h>
#include "face_engine.h"
#include "assets.h"

namespace anim {

using face::Canvas;

// ---- Switch transitions (1.6 s) ----------------------------------------------
// One per step of a three-position lever. Forwards = the feature turns
// off (lever moving down), except Games, which turns on moving down.
enum Transition : uint8_t {
    TR_ANIMATIONS,      // switch 1 middle-down: play symbol turns into pause
    TR_RANDOM,          // switch 1 up-middle: a die tumbles, lands, gets struck out
    TR_SOUND,           // switch 2 middle-down: speaker waves fade, a line crosses it
    TR_ALARM,           // switch 2 up-middle: the bell rings, stops, gets struck out
    TR_MODE,            // switch 3 up-middle: a card flips from a face to a clock
    TR_GAMES,           // switch 3 middle-down: the clock coin flips to a game controller
    TRANSITION_COUNT
};
void transition(Canvas &c, int which, float u, const char *alarmTime);

// The little three-position lever on the right edge, drawn over every
// switch animation to show where the lever landed. pos: 0 up, 1 middle, 2 down
void leverIndicator(Canvas &c, int pos);

// ---- 07:00 and 23:00 (4 s) ---------------------------------------------
void morning(Canvas &c, float u);
void night(Canvas &c, float u);

// ---- Alarm ----------------------------------------------------------------
void alarmRinging(Canvas &c, float secs, const char *alarmTime);
void alarmSnooze(Canvas &c, float u, int minutes);       // 1.8 s
void alarmStopped(Canvas &c, float u);                   // 1.6 s

// ---- Timekeeping screens ------------------------------------------------
enum AlarmEdit : uint8_t { EDIT_NONE, EDIT_HOUR, EDIT_MINUTE };
void alarmScreen(Canvas &c, int hour, int minute, bool on, int edit, bool flashOff);
void clockScreen(Canvas &c, int hour, int minute, int weekday, int day, int month, int year, bool alarmOn);

// Setting the time and date (hold on the clock). Same layout as the clock;
// the field being set flashes and the weekday line becomes the prompt.
// ms drives the flashing and the prompt, which alternates every 1.5 s.
enum ClockField : uint8_t { CF_HOUR, CF_MINUTE, CF_DAY, CF_MONTH, CF_YEAR, CLOCK_FIELD_COUNT };
void clockEditScreen(Canvas &c, int hour, int minute, int day, int month, int year, int field, uint32_t ms);
void photoFolder(Canvas &c, uint32_t ms, int count);     // ms drives the animated stack
void photoViewer(Canvas &c, int index, uint32_t msSinceChange);
int  photoCount();

// ---- Birthday sequence ---------------------------------------------------
enum BootStep : uint8_t {
    BOOT_BIRTHDAY,      // waits for a touch
    BOOT_CAKE,          // waits for a touch
    BOOT_BLOWOUT,       // plays by itself, BLOWOUT_MS
    BOOT_PRESENT,       // waits for a touch
    BOOT_OPENING,       // ignores touches for OPEN_MS, then waits for a touch
    BOOT_WAVE,          // plays by itself, WAVE_MS
    BOOT_STEP_COUNT
};
constexpr uint32_t FRAME_MS_BOOT = 83;                  // the drawn animations' timing (12 fps)
constexpr uint32_t OPEN_MS       = 11 * FRAME_MS_BOOT;  // opening frames 0-10 end on the full heart
constexpr uint32_t BLOWOUT_MS    = 1800;
constexpr uint32_t WAVE_MS       = 3200;
void bootStep(Canvas &c, int step, uint32_t ms);

// Happy face waving a hand; secs since it appeared, total = how long it shows
void waveScene(Canvas &c, float secs, float total);

// ---- 18:00 random pool ---------------------------------------------------
void poolHearts(Canvas &c, float secs, float total);
void poolSparkles(Canvas &c, float secs, float total);
void poolStudy(Canvas &c, float secs, float total);
void poolFinger(Canvas &c, uint32_t ms, uint32_t totalMs);
void poolFlowers(Canvas &c, uint32_t ms, uint32_t totalMs);
void poolWorkout(Canvas &c, uint32_t ms, int which);    // 0 deadlift, 1 bench, 2 pull-ups
constexpr int WORKOUT_COUNT = 3;

// kind: art::MSG_CUTE (hearts), MSG_COMPLIMENT (sparkles), MSG_MOTIVATION (stars)
void message(Canvas &c, float secs, float total, const art::Message &msg, int kind);

// Banner flyby: a duck or a little plane tows a message banner across a
// city skyline. Banner messages are the cute ones of at most 18 letters.
constexpr int BANNER_MAX_CHARS = 18;
bool bannerFits(const art::Message &msg);
uint32_t flybyMs(const art::Message &msg, bool duck);    // how long the whole flyby takes
void bannerFlyby(Canvas &c, double secs, const art::Message &msg, bool duck);

}  // namespace anim
