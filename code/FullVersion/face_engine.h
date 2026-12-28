// face_engine.h - drawing and easing for the 128x64 robot face
// ---------------------------------------------------------------------
// A C++ port of the OLED Face Simulator's engine. Same shapes, same
// numbers, same easing, so the board shows what the browser shows.
//
// Everything is drawn into a 1-bit buffer laid out exactly like u8g2's
// full frame buffer for the SSD1306 (8 rows per byte, LSB at the top).
// Point a Canvas at u8g2.getBufferPtr() and the face lands straight in
// the buffer that sendBuffer() transmits, with no copy.
//
// This file has no Arduino dependencies, so the same code runs in the
// test sketch, the final firmware and a desktop test harness (which
// checks every frame against the simulator, pixel for pixel).
// ---------------------------------------------------------------------
#pragma once
#include <stdint.h>
#include <string.h>
#include <math.h>

namespace face {

// ---- Geometry, all in pixels ------------------------------------------
constexpr int   W         = 128;
constexpr int   H         = 64;
constexpr int   BUF_BYTES = W * H / 8;    // 1024

constexpr float LEFT_X    = 40;
constexpr float RIGHT_X   = 88;
constexpr float EYE_Y     = 23;
constexpr float MOUTH_X   = 64;
constexpr float MOUTH_Y   = 51;
constexpr float STROKE    = 4;            // closed eyes and other line work
constexpr float CLOSED_AT = 0.1f;         // below this openness, draw a closed stroke

constexpr uint32_t LOOP_MS = 3200;        // one idle-motion loop (Otto: 40 x 80 ms)
constexpr uint32_t FADE_MS = 500;         // idle motion fades in over this long

constexpr float PI_F = 3.14159265358979f;

// ---- Timing helpers (the simulator's maths) ---------------------------
inline float clampf(float v, float lo = 0, float hi = 1) { return v < lo ? lo : (v > hi ? hi : v); }
inline float lerpf(float a, float b, float k) { return a + (b - a) * k; }
inline float smooth(float v) { v = clampf(v); return v * v * (3 - 2 * v); }
inline float wave(float t, float cycles, float phase = 0) { return sinf(2 * PI_F * (cycles * t + phase)); }

inline float cycle(float t, float cycles, float offset = 0) {
    float v = fmodf(cycles * t + offset, 1.0f);
    return v < 0 ? v + 1 : v;
}

// 1 in the middle of [start, end], easing to 0 at both ends
inline float bump(float t, float start, float end, float ramp = 0.3f) {
    if (t <= start || t >= end) return 0;
    float span = (end - start) * ramp;
    return smooth(fminf((t - start) / span, (end - t) / span));
}

inline float blinkAt(float t, float at, float length = 0.08f) {
    float d = fabsf(t - at) / (length / 2);
    return d < 1 ? smooth(1 - d) : 0;
}

// Triangle wave, period 1, range -1..1
inline float tri(float p) { return 1 - 4 * fabsf(p - floorf(p + 0.5f)); }

// JavaScript's Math.round (halves round up, also for negatives)
inline int jsRound(float v) { return (int)floorf(v + 0.5f); }

// ---- Shapes -----------------------------------------------------------
struct Pt { float x, y; };

struct Eye {
    float x, y;       // centre
    float w, h;       // size when fully open
    float round;      // corner radius as a share of the shorter side, 1 = capsule
    float tilt;       // degrees, positive turns towards the nose
    float open;       // 1 open, 0 closed
    float lid;        // share of the eye hidden by the upper lid
    float slant;      // lid angle, degrees
    float cheek;      // share pushed up from below (happy crescent)
    float heart;      // 0 eye, 1 heart
    float shine;      // sunglasses glint position 0..1, outside that = none
    float bend;       // closed eye: + U shape, - n shape
    float kink;       // closed eye: chevron depth, > <
};

struct Mouth {
    float x, y;
    float w;          // corner to corner
    float th;         // lip thickness
    float curve;      // + smile, - frown
    float open;       // opening at the centre
    float lift;       // share of the opening above the lip line
    float smirk;      // + raises the right corner
    float wave;       // wobble amplitude
    float zig;        // zigzag amplitude (gritted)
    float cat;        // 1 = cat-style w mouth
    float solid;      // 1 = open mouth filled in white
    float tongueOut;  // 0..1
    float tongueX;    // tongue position from the centre
    float wavePhase;  // set by motion each frame, never eased
};

// The face the easing works on: two eyes and a mouth
struct Face {
    Eye L, R;
    Mouth M;
};

// One frame: the eased face plus idle motion and a whole-face offset
struct Frame {
    Eye L, R;
    Mouth M;
    float dx, dy;
};

extern const Eye   EYE_BASE;
extern const Mouth MOUTH_BASE;

// ---- 1-bit canvas in u8g2 / SSD1306 page layout -----------------------
class Canvas {
public:
    explicit Canvas(uint8_t *buffer) : buf(buffer) {}

    uint8_t *data() { return buf; }
    void clear() { memset(buf, 0, BUF_BYTES); }

    void setPx(int x, int y, bool on = true) {
        if (x < 0 || x >= W || y < 0 || y >= H) return;
        uint8_t mask = 1 << (y & 7);
        uint8_t &b = buf[(y >> 3) * W + x];
        b = on ? (b | mask) : (b & ~mask);
    }

    bool getPx(int x, int y) const {
        if (x < 0 || x >= W || y < 0 || y >= H) return false;
        return buf[(y >> 3) * W + x] & (1 << (y & 7));
    }

    // Horizontal run from xa to xb inclusive. Callers clip first.
    void span(int y, int xa, int xb, bool on) {
        uint8_t mask = 1 << (y & 7);
        uint8_t *row = buf + (y >> 3) * W;
        if (on) for (int x = xa; x <= xb; x++) row[x] |= mask;
        else    for (int x = xa; x <= xb; x++) row[x] &= ~mask;
    }

    void orFrom(const Canvas &other) {
        for (int i = 0; i < BUF_BYTES; i++) buf[i] |= other.buf[i];
    }

private:
    uint8_t *buf;
};

// ---- Drawing helpers for an expression's decorations ------------------
// Adds the whole-face offset, so extras work in unshifted coordinates.
struct Drawer {
    Canvas *c;
    float ox, oy;

    void sprite(uint8_t id, float x, float y);
    void line(float x0, float y0, float x1, float y1);
    void stroke(const Pt *pts, int n, float width);
    void px(float x, float y);
};

// ---- Raster primitives (a pixel is lit when its centre is inside) -----
// fillPoly takes at most MAX_POLY points.
constexpr int MAX_POLY = 64;
void fillPoly(Canvas &c, const Pt *pts, int n, bool on = true);
void fillDisc(Canvas &c, float cx, float cy, float r, bool on = true);
void fillEllipse(Canvas &c, float cx, float cy, float w, float h, bool on = true);
void strokePts(Canvas &c, const Pt *pts, int n, float width, bool on = true);
void drawLine(Canvas &c, float x0, float y0, float x1, float y1, bool on = true);
void blitSprite(Canvas &c, uint8_t id, float cx, float cy);
uint8_t heartSprite(float size);          // SPRITE_COUNT when too small to draw

// ---- Outline builders (write into out[], return the point count) ------
constexpr int HEART_N = 48;               // heartPts always makes this many
constexpr int ROUNDED_N = 28;             // roundedRectPts with the default 6 steps
int  ellipsePts(Pt *out, float cx, float cy, float w, float h, int n = 24);
int  roundedRectPts(Pt *out, float cx, float cy, float w, float h, float round, int steps = 6);
int  heartPts(Pt *out, float cx, float cy, float w, float h, float amount, float round);
void rotatePts(Pt *pts, int n, float cx, float cy, float degrees);   // + turns clockwise

void drawEye(Canvas &c, const Eye &e, int side);   // side +1 left, -1 right
void drawMouth(Canvas &c, const Mouth &m);

// ---- The face pipeline ------------------------------------------------
struct Expression;

Face  targetsFor(const Expression &ex);
void  easeState(Face &state, const Face &targets, float easing, bool blinking);
Frame composeFrame(const Face &state, const Expression &ex, float t, float p);
void  renderFace(Canvas &out, const Frame &f, const Expression &ex, float t, float p, bool showMouth = true);

// The expression's resting still: settled shape at its preview moment,
// motion at full strength. The same picture as its simulator button.
void  renderPreview(Canvas &out, const Expression &ex, bool showMouth = true);

// The same settled shape at any point t (0..1) in the motion loop
void  renderPreviewAt(Canvas &out, const Expression &ex, float t, bool showMouth = true);

}  // namespace face
