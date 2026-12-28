// device.h - the makeup stand's behaviour
// ---------------------------------------------------------------------
// A port of the OLED Face Simulator's device script (v8): the three
// three-position switches, the touchpad's taps and holds, Faces, Time
// and Games modes, the alarm, the 07:00 / 18:00 / 23:00 events, the
// night rules, the minigames and the secret birthday code, with the
// same priorities and timings.
//
// No Arduino dependencies. The sketch feeds it inputs and the time, and
// it calls back through Hal for sound, randomness and logging. The
// desktop harness drives the same code through scripted scenarios.
// ---------------------------------------------------------------------
#pragma once
#include <stddef.h>
#include <stdint.h>
#include "clock_time.h"
#include "face_engine.h"
#include "games.h"

namespace dev {

using clk::Seconds;

// ---- The three MTS-103 ON-OFF-ON switches ----------------------------------
// Each step between two neighbouring positions changes exactly one feature.
//   1 Animations     up: ANIM + RANDOM    middle: ANIM ONLY    down: ALL OFF
//   2 Sound & alarm  up: SOUND + ALARM    middle: SOUND ONLY   down: MUTE
//   3 Mode           up: FACES            middle: TIME         down: GAMES
enum Lever : uint8_t { LEVER_ANIMATIONS, LEVER_SOUND, LEVER_MODE, LEVER_COUNT };
enum Pos : uint8_t { POS_UP, POS_MID, POS_DOWN };

// The features the levers give (what the rest of the code asks about)
enum Feature : uint8_t {
    F_RANDOM,           // switch 1 up
    F_ANIMATIONS,       // switch 1 up or middle: animations, blinking and glancing
    F_ALARM,            // switch 2 up: alarm armed (only possible with sound on)
    F_SOUND,            // switch 2 up or middle
    F_MODE,             // switch 3 up: Faces mode (false = Time or Games)
    F_GAMES,            // switch 3 down
    FEATURE_COUNT
};

extern const char *const LEVER_NAMES[LEVER_COUNT];                 // "Animations", ...
extern const char *const POS_LABELS[LEVER_COUNT][3];              // "ANIM + RANDOM", ...
extern const char *const POS_NAMES[3];                            // "up", "middle", "down"

// What the device needs from the hardware
struct Hal {
    void (*playSound)(uint8_t id);           // art::SoundId; replaces whatever is playing
    void (*stopSound)();
    uint8_t (*currentSound)();               // art::SND_NONE when quiet
    long (*random)(long lo, long hi);        // like Arduino's random(): lo <= r < hi
    void (*log)(const char *tag, const char *text);
    void (*alarmSaved)(int hour, int minute);   // store it somewhere that survives power-off
    void (*clockSaved)(Seconds localTime);      // the time was set on the clock screen: write the RTC
    void (*bestSaved)(const uint32_t best[game::GAME_COUNT]);   // a new best score: keep it in flash
};

// Timing, all from the simulator
constexpr uint32_t FRAME_MS        = 33;        // about 30 fps
constexpr uint32_t HOLD_MS         = 800;       // touchpad hold
constexpr uint32_t SWITCH_ANIM_MS  = 1600;
constexpr uint32_t EVENT_MS        = 4000;      // greetings and 18:00 animations
constexpr uint32_t MESSAGE_MS      = 5000;      // 18:00 messages
constexpr uint32_t SNOOZE_ANIM_MS  = 1800;
constexpr int      SNOOZE_MIN      = 5;
constexpr uint32_t RING_MAX_MS     = 5UL * 60 * 1000;   // stops by itself after 5 min
constexpr uint32_t EDIT_TIMEOUT_MS = 15000;     // alarm and clock setting save themselves
constexpr int      YEAR_MIN        = 2025;      // the clock setting's year wraps 2040 -> 2025
constexpr int      YEAR_MAX        = 2040;
constexpr Seconds  SLEEP_RETURN_S  = 30 * 60;   // falls back asleep after a change at night
constexpr uint32_t CODE_WINDOW_MS  = 6000;      // secret codes: four moves of one switch within 6 s
constexpr long     RANDOM_EXPR_MIN_MS = 45000;  // switch 1 up: a random expression 45 to 90 s
constexpr long     RANDOM_EXPR_MAX_MS = 90000;  // after the last change of face
constexpr float    EASING          = 0.25f;

// ---- Setup ---------------------------------------------------------------
// levers: where each lever is at power-on (Pos; no animations play for it).
// best: the minigames' best scores from flash, or nullptr.
void begin(const Hal &hal, const uint8_t levers[LEVER_COUNT], uint32_t nowMs, Seconds clock,
           int alarmHour, int alarmMinute, const uint32_t best[game::GAME_COUNT] = nullptr);

// ---- Inputs ----------------------------------------------------------------
void padDown(uint32_t nowMs);
void padUp(uint32_t nowMs);

// A lever has settled in a new position. A jump from one end to the other
// passes through the middle quietly and plays only the last step's
// animation, as the real lever does.
void leverMoved(int which, uint8_t pos, uint32_t nowMs);

// ---- Every loop --------------------------------------------------------------
// clock = local wall-clock time. Runs the schedule, timers, games and idle life.
void update(uint32_t nowMs, Seconds clock);

// Draws the current frame (call every FRAME_MS: the face eases per frame)
void render(face::Canvas &c, uint32_t nowMs);

// ---- Serial console and tests ---------------------------------------------------
void setClock(Seconds clock, uint32_t nowMs);        // a jump: night rules settle quietly
void runRandomEvent(uint32_t nowMs, int which = -1); // 18:00 event now (-1 = random pick)
void runGreeting(bool morning, uint32_t nowMs);
void ringAlarmNow(uint32_t nowMs);
void startBirthday(uint32_t nowMs);
void setAlarm(int hour, int minute);
void resetBestScores();
void statusLine(char *out, size_t size);

// For the tests
struct Snapshot {
    int expression;          // index into EXPRESSIONS
    bool nightMode;
    bool eventActive;
    const char *eventLabel;
    bool ringing;
    bool snoozed;
    bool birthday;
    int birthdayStep;
    int screen;              // 0 clock, 1 alarm, 2 photos
    int photo;               // -1 = folder closed
    int alarmHour, alarmMinute;
    int editing;             // anim::AlarmEdit
    int clockField;          // anim::ClockField while setting the clock, -1 otherwise
    int setHour, setMinute, setDay, setMonth, setYear;   // the values being set
    uint8_t levers[LEVER_COUNT];
    bool features[FEATURE_COUNT];
    int transition;          // anim::Transition of the switch animation showing, -1 otherwise
    bool reversed;           // that animation plays backwards
    int gameMode;            // game::Mode
    int gameIndex;           // game::GameId
    bool gameRunning;        // a game exists (ready, playing, paused or over)
    int gameScore;
    uint32_t best[game::GAME_COUNT];
};
Snapshot snapshot();

extern const char *const POOL_NAMES[];
extern const int POOL_COUNT;

}  // namespace dev
