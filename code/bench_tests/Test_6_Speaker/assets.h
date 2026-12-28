// GENERATED from OLED_Face_Simulator.html by gen_assets.js. Do not edit by hand:
// change the simulator and regenerate instead.
// Small data tables taken straight from the simulator.
#pragma once
#include <stdint.h>

namespace art {

// ---- 5x7 font: letters never merge, zero has no dot -------------------
// rows[y] bit x (LSB = leftmost) is a lit pixel; w is 1 to 5.
struct Glyph {
    char ch;
    uint8_t w;
    uint8_t rows[7];
};
constexpr int GLYPH_COUNT = 43;
extern const Glyph GLYPHS[GLYPH_COUNT];
extern const int8_t GLYPH_INDEX[96];     // by (char - 32), -1 = not in the font

// ---- Messages for the 18:00 pool --------------------------------------
struct Message {
    const char *text;
    bool heart;                          // adds a beating heart under the words
};
enum MessageKind : uint8_t { MSG_CUTE, MSG_COMPLIMENT, MSG_MOTIVATION, MSG_KIND_COUNT };
extern const Message *const MESSAGES[MSG_KIND_COUNT];
extern const uint8_t MESSAGE_COUNTS[MSG_KIND_COUNT];

// ---- Sounds -------------------------------------------------------------
// Each sound is a list of segments. A segment is one tone gliding from f0
// to f1 Hz over ms milliseconds (a multiple of 4). f0 = 0 is a rest.
enum Wave : uint8_t { WAVE_TRIANGLE = 0, WAVE_PULSE = 1, WAVE_SQUARE = 2, WAVE_NOISE = 3 };
struct Seg {
    uint16_t f0, f1;
    uint16_t ms;
    uint8_t wave;                        // Wave
    uint8_t vol;                         // 0..7
    uint8_t wobble;                      // 0 none, 1 gentle, 2 warble, 3 growl
    uint8_t pluck;                       // 1 = dies away like a bell
};
struct SoundDef {
    const char *label;
    const Seg *segs;
    uint8_t count;
    bool loop;                           // repeats until stopped (the alarm)
};
enum SoundId : uint8_t {
    SND_FACE_SMILEY = 0,
    SND_FACE_HAPPY,
    SND_FACE_LAUGHING,
    SND_FACE_FUNNY,
    SND_FACE_SAD,
    SND_FACE_ANGRY,
    SND_FACE_CRYING,
    SND_FACE_LOVING,
    SND_FACE_EMBARRASSED,
    SND_FACE_SURPRISED,
    SND_FACE_SHOCKED,
    SND_FACE_THINKING,
    SND_FACE_WINKING,
    SND_FACE_COOL,
    SND_FACE_RELAXED,
    SND_FACE_SLEEPY,
    SND_FACE_CONFUSED,
    SND_FACE_MISCHIEVOUS,
    SND_FACE_MUSIC,
    SND_SOUND_ON,
    SND_SOUND_OFF,
    SND_ALARM,
    SND_SNOOZE,
    SND_ALARM_STOPPED,
    SND_ALARM_ARMED,
    SND_ALARM_DISARMED,
    SND_MODE_TIME,
    SND_MODE_FACES,
    SND_GOOD_MORNING,
    SND_GOODNIGHT,
    SND_BIRTHDAY_SONG,
    SND_BLOWOUT,
    SND_PRESENT_OPEN,
    SND_HI,
    SND_HEARTS,
    SND_FLOWERS,
    SND_MESSAGE,
    SND_SPARKLES,
    SND_RASPBERRY,
    SND_WORKOUT,
    SND_STUDY,
    SND_QUACK,
    SND_PROPELLER,
    SND_G_MOVE,
    SND_G_START,
    SND_G_PAUSE,
    SND_G_FLAP,
    SND_G_POINT,
    SND_G_JUMP,
    SND_G_DROP,
    SND_G_PERFECT,
    SND_G_CRASH,
    SND_G_OVER,
    SND_G_BEST,
    SOUND_COUNT,
    SND_NONE = 255
};
constexpr uint8_t SND_FACE_FIRST = SND_FACE_SMILEY;   // + expression index
constexpr uint32_t SOUND_RATE = 22050;
extern const SoundDef SOUNDS[SOUND_COUNT];

}  // namespace art
