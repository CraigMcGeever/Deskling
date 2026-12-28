// anims.cpp - every picture that is not the live face
// ---------------------------------------------------------------------
// Ported line for line from the OLED Face Simulator. The comments name
// the simulator function each part comes from.
// ---------------------------------------------------------------------
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "anims.h"
#include "bitmaps.h"
#include "games.h"
#include "expressions.h"
#include "sprites.h"
#include "text.h"

namespace anim {

using namespace face;

// =====================================================================
// Helpers
// =====================================================================
static inline int imin(int a, int b) { return a < b ? a : b; }

static float easeOutBack(float v) {
    v = clampf(v);
    const float c = 1.7f;
    float d = v - 1;
    return 1 + (c + 1) * d * d * d + c * d * d;
}

// Degrees: 0 points right, positive turns clockwise on screen. n+1 points.
static int arcPts(Pt *out, float cx, float cy, float r, float a0, float a1, int n = 16) {
    for (int i = 0; i <= n; i++) {
        float a = (a0 + (a1 - a0) * i / n) * PI_F / 180;
        out[i] = { cx + r * cosf(a), cy + r * sinf(a) };
    }
    return n + 1;
}

static void scalePts(Pt *pts, int n, float cx, float cy, float sx, float sy) {
    for (int i = 0; i < n; i++) pts[i] = { cx + (pts[i].x - cx) * sx, cy + (pts[i].y - cy) * sy };
}

static void line2(Canvas &c, float x0, float y0, float x1, float y1, float width, bool on = true) {
    Pt p[2] = { { x0, y0 }, { x1, y1 } };
    strokePts(c, p, 2, width, on);
}

// "Off" line drawn across an icon: a dark gap either side so it cuts through
static void strike(Canvas &c, float k, float x0, float y0, float x1, float y1) {
    if (k <= 0.01f) return;
    float ex = lerpf(x0, x1, k), ey = lerpf(y0, y1, k);
    line2(c, x0, y0, ex, ey, 8, false);
    line2(c, x0, y0, ex, ey, 3, true);
}

static void drawFrame(Canvas &c, const uint8_t *frame) {
    memcpy(c.data(), frame, art::FRAME_BYTES);
}

// Four-point star
static void starPts(Pt *out, float cx, float cy, float r) {
    for (int i = 0; i < 8; i++) {
        float a = i * PI_F / 4 - PI_F / 2;
        float rr = i % 2 == 0 ? r : r * 0.36f;
        out[i] = { cx + rr * cosf(a), cy + rr * sinf(a) };
    }
}

static void fillStar(Canvas &c, float cx, float cy, float r) {
    Pt pts[8];
    starPts(pts, cx, cy, r);
    fillPoly(c, pts, 8);
}

static void fillHeart(Canvas &c, float cx, float cy, float w, float h, float tilt = 0) {
    Pt pts[HEART_N];
    int n = heartPts(pts, cx, cy, w, h, 1, 1);
    rotatePts(pts, n, cx, cy, tilt);
    fillPoly(c, pts, n);
}

static void pad2(char *out, int v) {
    out[0] = '0' + (v / 10) % 10;
    out[1] = '0' + v % 10;
    out[2] = '\0';
}

// =====================================================================
// Switch transitions
// =====================================================================

// --- 1. Animations: play symbol turns into pause (animPausePlay) -------
static void animPausePlay(Canvas &c, float u) {
    const float cx = 64, cy = 32;
    float s = easeOutBack(u / 0.18f) * smooth((1 - u) / 0.12f);
    if (s < 0.03f) return;
    Pt ring[49];
    int n = arcPts(ring, cx, cy, 25, 0, 360, 48);
    scalePts(ring, n, cx, cy, s, s);
    strokePts(c, ring, n, 3);

    float k = smooth((u - 0.3f) / 0.35f);    // 0 = play, 1 = pause
    // [shape][play, pause][corner][x, y]
    static const float SHAPES[2][2][4][2] = {
        { { { -9, -13 }, { 2, -6.5f }, { 2, 6.5f }, { -9, 13 } },
          { { -11, -13 }, { -3, -13 }, { -3, 13 }, { -11, 13 } } },
        { { { 2, -6.5f }, { 13, 0 }, { 13, 0 }, { 2, 6.5f } },
          { { 3, -13 }, { 11, -13 }, { 11, 13 }, { 3, 13 } } },
    };
    for (int sh = 0; sh < 2; sh++) {
        Pt q[4];
        for (int i = 0; i < 4; i++) {
            q[i] = { cx + s * lerpf(SHAPES[sh][0][i][0], SHAPES[sh][1][i][0], k),
                     cy + s * lerpf(SHAPES[sh][0][i][1], SHAPES[sh][1][i][1], k) };
        }
        fillPoly(c, q, 4);
    }
}

// --- 2. Random expressions: a die tumbles, lands, gets struck out (animDice)
static void animDice(Canvas &c, float u) {
    static const int8_t PIPS[7][6][2] = {
        {},
        { { 0, 0 } },
        { { -1, -1 }, { 1, 1 } },
        { { -1, -1 }, { 0, 0 }, { 1, 1 } },
        { { -1, -1 }, { 1, -1 }, { -1, 1 }, { 1, 1 } },
        { { -1, -1 }, { 1, -1 }, { 0, 0 }, { -1, 1 }, { 1, 1 } },
        { { -1, -1 }, { -1, 0 }, { -1, 1 }, { 1, -1 }, { 1, 0 }, { 1, 1 } },
    };
    static const uint8_t ORDER[6] = { 5, 2, 6, 3, 1, 4 };

    const float cx = 64;
    float cy = lerpf(-24, 32, easeOutBack(u / 0.28f));
    float rest = 1 - clampf(u / 0.6f);
    float spin = 1 - rest * rest * rest;          // spins fast, then settles
    float angle = 540 * spin;
    int face = ORDER[(int)floorf(angle / 90) % 6];
    float tilt = fmodf(angle, 90);

    Pt body[ROUNDED_N];
    int n = roundedRectPts(body, cx, cy, 30, 30, 0.35f);
    rotatePts(body, n, cx, cy, tilt);
    fillPoly(c, body, n);

    Pt pips[6];
    for (int i = 0; i < face; i++) pips[i] = { cx + PIPS[face][i][0] * 8.0f, cy + PIPS[face][i][1] * 8.0f };
    rotatePts(pips, face, cx, cy, tilt);
    for (int i = 0; i < face; i++) fillDisc(c, pips[i].x, pips[i].y, 2.6f, false);

    strike(c, smooth((u - 0.7f) / 0.22f), 30, 6, 98, 58);
}

// --- 3. Sound: speaker waves pulse, fade, then a line crosses it (animSound)
static void animSound(Canvas &c, float u) {
    const float ox = 6;
    Pt speaker[6] = { { 38 + ox, 25 }, { 46 + ox, 25 }, { 58 + ox, 14 }, { 58 + ox, 50 }, { 46 + ox, 39 }, { 38 + ox, 39 } };
    fillPoly(c, speaker, 6);
    float amp = 1 - smooth((u - 0.35f) / 0.2f);
    if (amp > 0) {
        int pulse = 1 + ((int)floorf(u * 10) % 3);
        int count = imin(pulse, (int)ceilf(3 * amp));
        for (int i = 0; i < count; i++) {
            Pt arc[11];
            int n = arcPts(arc, 58 + ox + 2, 32, 8 + 6 * i, -48, 48, 10);
            strokePts(c, arc, n, 2.4f);
        }
    }
    strike(c, smooth((u - 0.6f) / 0.25f), 32, 8, 96, 56);
}

// --- 4. Alarm: the bell rings, stops, then gets struck out ---------------
static void alarmClock(Canvas &c, float cx, float cy, float r, float angle, bool ringing);

static void animAlarmSwitch(Canvas &c, float u, const char *alarmTime) {
    float ring = 1 - smooth((u - 0.35f) / 0.2f);
    float angle = 14 * ring * sinf(2 * PI_F * 9 * u);
    alarmClock(c, 64, 26, 13, angle, ring > 0.3f && (int)floorf(u * 18) % 2 == 0);
    if (alarmTime && alarmTime[0]) drawText(c, alarmTime, 64, 54, 1);
    strike(c, smooth((u - 0.6f) / 0.25f), 36, 4, 92, 50);
}

// --- 5. Mode: a card flips from a face to a clock (animMode) -----------------
static void animMode(Canvas &c, float u) {
    const float cx = 64, cy = 27;
    float s = easeOutBack(u / 0.15f) * smooth((1 - u) / 0.1f);
    if (s < 0.03f) return;
    float flip = smooth((u - 0.25f) / 0.4f);      // 0 = face side, 1 = clock side
    float sx = fmaxf(0.06f, fabsf(cosf(PI_F * flip))) * s;
    float sy = s;
    bool clockSide = flip > 0.5f;

    Pt pts[49];
    int n = arcPts(pts, cx, cy, 20, 0, 360, 48);
    scalePts(pts, n, cx, cy, sx, sy);
    strokePts(c, pts, n, 3);

    if (!clockSide) {
        for (int e = 0; e < 2; e++) {
            float ex = e == 0 ? cx - 7 : cx + 7;
            n = roundedRectPts(pts, ex, cy - 4, 6, 10, 1);
            scalePts(pts, n, cx, cy, sx, sy);
            fillPoly(c, pts, n);
        }
        n = arcPts(pts, cx, cy + 1, 9, 35, 145, 12);
        scalePts(pts, n, cx, cy, sx, sy);
        strokePts(c, pts, n, 2.4f);
    } else {
        for (int a = 0; a < 360; a += 90) {
            float r = a * PI_F / 180;
            Pt tick[2] = { { cx + 14 * cosf(r), cy + 14 * sinf(r) }, { cx + 16 * cosf(r), cy + 16 * sinf(r) } };
            scalePts(tick, 2, cx, cy, sx, sy);
            strokePts(c, tick, 2, 1.6f);
        }
        float sweep = smooth((u - 0.6f) / 0.3f);
        float minute = (-90 + 360 * sweep) * PI_F / 180;
        float hour = (-90 + 60 * sweep) * PI_F / 180;
        Pt hand[2] = { { cx, cy }, { cx + 13 * cosf(minute), cy + 13 * sinf(minute) } };
        scalePts(hand, 2, cx, cy, sx, sy);
        strokePts(c, hand, 2, 2.2f);
        hand[0] = { cx, cy };
        hand[1] = { cx + 8 * cosf(hour), cy + 8 * sinf(hour) };
        scalePts(hand, 2, cx, cy, sx, sy);
        strokePts(c, hand, 2, 3);
    }
    if (s > 0.6f) drawText(c, clockSide ? "TIME" : "FACES", 64, 52, 1);
}

// --- 6. Games: the same coin flips from the clock to a controller (animGames)
static void animGames(Canvas &c, float u) {
    const float cx = 64, cy = 27;
    float s = easeOutBack(u / 0.15f) * smooth((1 - u) / 0.1f);
    if (s < 0.03f) return;
    float flip = smooth((u - 0.25f) / 0.4f);      // 0 = clock side, 1 = controller side
    float sx = fmaxf(0.06f, fabsf(cosf(PI_F * flip))) * s;
    float sy = s;
    bool gameSide = flip > 0.5f;

    Pt pts[49];
    int n = arcPts(pts, cx, cy, 20, 0, 360, 48);
    scalePts(pts, n, cx, cy, sx, sy);
    strokePts(c, pts, n, 3);

    if (!gameSide) {
        // the clock face as the Faces-to-Time animation leaves it
        for (int a = 0; a < 360; a += 90) {
            float r = a * PI_F / 180;
            Pt tick[2] = { { cx + 14 * cosf(r), cy + 14 * sinf(r) }, { cx + 16 * cosf(r), cy + 16 * sinf(r) } };
            scalePts(tick, 2, cx, cy, sx, sy);
            strokePts(c, tick, 2, 1.6f);
        }
        float minute = -90 * PI_F / 180, hour = -30 * PI_F / 180;
        Pt hand[2] = { { cx, cy }, { cx + 13 * cosf(minute), cy + 13 * sinf(minute) } };
        scalePts(hand, 2, cx, cy, sx, sy);
        strokePts(c, hand, 2, 2.2f);
        hand[0] = { cx, cy };
        hand[1] = { cx + 8 * cosf(hour), cy + 8 * sinf(hour) };
        scalePts(hand, 2, cx, cy, sx, sy);
        strokePts(c, hand, 2, 3);
    } else {
        // a little controller on the back of the coin
        n = roundedRectPts(pts, cx, cy - 1, 26, 11, 0.9f);
        scalePts(pts, n, cx, cy, sx, sy);
        fillPoly(c, pts, n);
        for (int side = -1; side <= 1; side += 2) {
            n = arcPts(pts, cx + 9 * side, cy + 4, 5, 0, 360, 20);
            scalePts(pts, n, cx, cy, sx, sy);
            fillPoly(c, pts, n);
        }
        // d-pad
        Pt bar[4] = { { cx - 13, cy - 1.5f }, { cx - 6, cy - 1.5f }, { cx - 6, cy + 0.5f }, { cx - 13, cy + 0.5f } };
        scalePts(bar, 4, cx, cy, sx, sy);
        fillPoly(c, bar, 4, false);
        Pt col[4] = { { cx - 10.5f, cy - 4.5f }, { cx - 8.5f, cy - 4.5f }, { cx - 8.5f, cy + 3.5f }, { cx - 10.5f, cy + 3.5f } };
        scalePts(col, 4, cx, cy, sx, sy);
        fillPoly(c, col, 4, false);
        // two buttons, blinking in turn once the coin has landed
        int lit = u > 0.7f && u < 0.92f ? (int)floorf(u * 14) % 2 : -1;
        const float buttons[2][2] = { { cx + 7, cy + 1 }, { cx + 11, cy - 3 } };
        for (int k = 0; k < 2; k++) {
            n = arcPts(pts, buttons[k][0], buttons[k][1], 2, 0, 360, 12);
            scalePts(pts, n, cx, cy, sx, sy);
            fillPoly(c, pts, n, false);
            if (lit == k) {
                n = arcPts(pts, buttons[k][0], buttons[k][1], 0.9f, 0, 360, 8);
                scalePts(pts, n, cx, cy, sx, sy);
                fillPoly(c, pts, n, true);
            }
        }
    }
    if (s > 0.6f) drawText(c, gameSide ? "GAMES" : "TIME", 64, 52, 1);
}

void transition(Canvas &c, int which, float u, const char *alarmTime) {
    c.clear();
    switch (which) {
        case TR_ANIMATIONS: animPausePlay(c, u); break;
        case TR_RANDOM:     animDice(c, u); break;
        case TR_SOUND:      animSound(c, u); break;
        case TR_ALARM:      animAlarmSwitch(c, u, alarmTime); break;
        case TR_MODE:       animMode(c, u); break;
        case TR_GAMES:      animGames(c, u); break;
    }
}

// drawLeverIndicator: a 7x25 slot with the lever block at the top, middle or bottom
void leverIndicator(Canvas &c, int pos) {
    const int x0 = 119, y0 = 20, w = 7, h = 25;
    for (int x = x0; x < x0 + w; x++) { c.setPx(x, y0); c.setPx(x, y0 + h - 1); }
    for (int y = y0; y < y0 + h; y++) { c.setPx(x0, y); c.setPx(x0 + w - 1, y); }
    int top = y0 + (pos == 0 ? 2 : pos == 1 ? 9 : 16);
    for (int y = top; y < top + 7; y++) for (int x = x0 + 2; x < x0 + w - 2; x++) c.setPx(x, y);
}

// =====================================================================
// Good morning / goodnight
// =====================================================================

// Sunrise, then the words type in (animMorning)
void morning(Canvas &c, float u) {
    c.clear();
    float rise = smooth(u / 0.38f);
    float move = smooth((u - 0.42f) / 0.16f);
    float sx = lerpf(64, 18, move);
    float sy = lerpf(lerpf(70, 36, rise), 30, move);
    float r = lerpf(13, 8, move);
    fillDisc(c, sx, sy, r);
    float rays = smooth((u - 0.18f) / 0.2f);
    if (rays > 0) {
        for (int i = 0; i < 8; i++) {
            float a = (i * 45 + 60 * u) * PI_F / 180;
            float r0 = r + 3;
            float r1 = r + 3 + lerpf(5, 4, move) * rays;
            line2(c, sx + r0 * cosf(a), sy + r0 * sinf(a), sx + r1 * cosf(a), sy + r1 * sinf(a), 2);
        }
    }
    // Horizon hides the sun until it rises, then shrinks away
    float horizon = 1 - smooth((u - 0.4f) / 0.06f);
    if (horizon > 0.02f) {
        for (int y = 51; y < H; y++) c.span(y, 0, W - 1, false);
        float half = 60 * horizon;
        line2(c, 64 - half, 50, 64 + half, 50, 2);
    }
    float typed = (u - 0.52f) / 0.3f * 11;
    typeText(c, "GOOD", 84, 12, 2, typed);
    typeText(c, "MORNING", 84, 32, 2, typed - 4);
}

// The moon drops in, stars twinkle, words type in (animNight)
void night(Canvas &c, float u) {
    static const int8_t STARS[8][2] = { { 12, 10 }, { 108, 8 }, { 30, 54 }, { 100, 52 }, { 120, 30 }, { 6, 38 }, { 50, 6 }, { 82, 58 } };
    c.clear();
    float move = smooth((u - 0.42f) / 0.16f);
    float drop = easeOutBack(u / 0.3f);
    float mx = lerpf(64, 20, move);
    float my = lerpf(lerpf(-16, 30, drop), 30, move);
    float r = lerpf(14, 10, move);
    fillDisc(c, mx, my, r, true);
    fillDisc(c, mx + r * 0.45f, my - r * 0.25f, r * 0.85f, false);   // bite out a crescent

    for (int i = 0; i < 8; i++) {
        int x = STARS[i][0], y = STARS[i][1];
        if (u < 0.05f + i * 0.04f) continue;
        if (move > 0.5f && x > 38 && y > 6 && y < 50) continue;    // keep clear of the words
        float tw = wave(u, 3, i / 7.0f);
        uint8_t id = tw > 0.4f ? SPR_SPARKLE_BIG : tw > -0.4f ? SPR_SPARKLE_SMALL : SPR_DOT_2;
        blitSprite(c, id, x, y);
    }
    if (move > 0.5f) {
        float k = cycle(u, 2);
        blitSprite(c, k < 0.5f ? SPR_Z_4 : SPR_Z_5, mx + 13 + 5 * k, my - 9 - 7 * k);
    }
    float typed = (u - 0.52f) / 0.3f * 9;
    typeText(c, "GOOD", 84, 12, 2, typed);
    typeText(c, "NIGHT", 84, 32, 2, typed - 4);
}

// =====================================================================
// Alarm
// =====================================================================

// A classic twin-bell alarm clock; angle shakes it about its centre (drawAlarmClock)
static void alarmClock(Canvas &c, float cx, float cy, float r, float angle, bool ringing) {
    Pt pts[41];
    int n = arcPts(pts, cx, cy, r, 0, 360, 40);
    rotatePts(pts, n, cx, cy, angle);
    strokePts(c, pts, n, 3);
    static const float BELLS[2] = { -125, -55 };
    for (float deg : BELLS) {
        float a = deg * PI_F / 180;
        Pt b = { cx + r * 1.15f * cosf(a), cy + r * 1.15f * sinf(a) };
        rotatePts(&b, 1, cx, cy, angle);
        fillDisc(c, b.x, b.y, r * 0.32f);
    }
    static const float LEGS[2] = { 125, 55 };
    for (float deg : LEGS) {
        float a = deg * PI_F / 180;
        Pt leg[2] = { { cx + r * cosf(a), cy + r * sinf(a) }, { cx + r * 1.35f * cosf(a), cy + r * 1.35f * sinf(a) } };
        rotatePts(leg, 2, cx, cy, angle);
        strokePts(c, leg, 2, 2.4f);
    }
    Pt hand[2] = { { cx, cy }, { cx, cy - r * 0.68f } };              // minute hand at 12
    rotatePts(hand, 2, cx, cy, angle);
    strokePts(c, hand, 2, 2.2f);
    hand[0] = { cx, cy };
    hand[1] = { cx + r * 0.42f, cy - r * 0.22f };                     // hour hand
    rotatePts(hand, 2, cx, cy, angle);
    strokePts(c, hand, 2, 2.6f);
    if (ringing) {
        // Vibration marks either side
        static const float SIDES[2][2] = { { -25, 25 }, { 155, 205 } };
        for (const auto &s : SIDES) {
            n = arcPts(pts, cx, cy, r * 1.65f, s[0], s[1], 8);
            strokePts(c, pts, n, 1.6f);
            n = arcPts(pts, cx, cy, r * 2.0f, s[0] + 6, s[1] - 6, 8);
            strokePts(c, pts, n, 1.6f);
        }
    }
}

// Shakes in bursts until someone touches the pad (animAlarmRinging)
void alarmRinging(Canvas &c, float secs, const char *alarmTime) {
    c.clear();
    bool burst = cycle(secs, 1) < 0.7f;
    float angle = burst ? 14 * sinf(2 * PI_F * 10 * secs) : 0;
    alarmClock(c, 64, 24, 13, angle, burst);
    drawText(c, (int)floorf(secs) % 2 == 0 ? "WAKE UP" : alarmTime, 64, 54, 1);
}

// The clock settles and Zs drift off; the second half says how to cancel (animAlarmSnooze)
void alarmSnooze(Canvas &c, float u, int minutes) {
    c.clear();
    alarmClock(c, 64, 24, 13, 0, false);
    for (int i = 0; i < 2; i++) {
        float k = cycle(u, 1.5f, i / 2.0f);
        blitSprite(c, k < 0.5f ? SPR_Z_4 : SPR_Z_5, 86 + 8 * k, 20 - 12 * k);
    }
    char text[20];
    if (u < 0.5f) snprintf(text, sizeof(text), "SNOOZE %d MIN", minutes);
    else snprintf(text, sizeof(text), "HOLD TO STOP");
    drawText(c, text, 64, 54, 1);
}

// Stopped in the daytime; at night stopping plays good morning instead (animAlarmStopped)
void alarmStopped(Canvas &c, float u) {
    c.clear();
    float settle = 1 - smooth(u / 0.4f);
    alarmClock(c, 64, 24, 13, 8 * settle * sinf(2 * PI_F * 4 * u), false);
    drawText(c, "STOPPED", 64, 54, 1);
}

// =====================================================================
// Timekeeping screens
// =====================================================================

// Checking and setting the alarm (renderAlarmScreen)
void alarmScreen(Canvas &c, int hour, int minute, bool on, int edit, bool flashOff) {
    c.clear();
    alarmClock(c, 20, 30, 10, 0, false);
    drawText(c, "ALARM", 82, 3, 1);

    const int scale = 3;
    char hh[3], mm[3], full[6];
    pad2(hh, hour);
    pad2(mm, minute);
    snprintf(full, sizeof(full), "%s:%s", hh, mm);
    float left = 82 - textWidth(full, scale) / 2.0f;
    if (!(edit == EDIT_HOUR && flashOff)) drawTextAt(c, hh, left, 14, scale);
    drawTextAt(c, ":", left + 12 * scale, 14, scale);
    if (!(edit == EDIT_MINUTE && flashOff)) drawTextAt(c, mm, left + 14 * scale, 14, scale);

    if (edit != EDIT_NONE) {
        drawText(c, edit == EDIT_HOUR ? "SET HOUR" : "SET MINUTES", 82, 44, 1);
        drawText(c, edit == EDIT_HOUR ? "HOLD TO NEXT" : "HOLD TO SAVE", 82, 55, 1);
    } else {
        drawText(c, on ? "ON" : "OFF", 82, 44, 1);
        drawText(c, "HOLD TO SET", 82, 55, 1);
    }
}

// Big time, day and date, and a bell when the alarm is armed (renderClock)
void clockScreen(Canvas &c, int hour, int minute, int weekday, int day, int month, int year, bool alarmOn) {
    static const char *const DAYS[7] = { "SUNDAY", "MONDAY", "TUESDAY", "WEDNESDAY", "THURSDAY", "FRIDAY", "SATURDAY" };
    c.clear();
    char text[16];
    snprintf(text, sizeof(text), "%02d:%02d", hour, minute);
    drawText(c, text, 64, 3, 4);
    drawText(c, DAYS[((weekday % 7) + 7) % 7], 64, 38, 1);
    snprintf(text, sizeof(text), "%02d/%02d/%04d", day, month, year);
    drawText(c, text, 64, 50, 1);
    if (alarmOn) blitSprite(c, SPR_BELL, 6, 5);
}

// Setting the time and date (renderClockEdit)
void clockEditScreen(Canvas &c, int hour, int minute, int day, int month, int year, int field, uint32_t ms) {
    static const char *const NAMES[CLOCK_FIELD_COUNT] = { "HOUR", "MINUTES", "DAY", "MONTH", "YEAR" };
    bool flashOff = (ms / 350) % 2 == 1;
    auto off = [&](int f) { return field == f && flashOff; };
    c.clear();

    char hh[3], mm[3], text[24];
    pad2(hh, hour);
    pad2(mm, minute);
    snprintf(text, sizeof(text), "%s:%s", hh, mm);
    const int scale = 4;
    float left = 64 - textWidth(text, scale) / 2.0f;
    if (!off(CF_HOUR)) drawTextAt(c, hh, left, 3, scale);
    drawTextAt(c, ":", left + textWidth("00", scale) + scale, 3, scale);
    if (!off(CF_MINUTE)) drawTextAt(c, mm, left + textWidth("00:", scale) + scale, 3, scale);

    bool last = field == CF_YEAR;
    if ((ms / 1500) % 2 == 0) snprintf(text, sizeof(text), "SET %s", NAMES[field % CLOCK_FIELD_COUNT]);
    else snprintf(text, sizeof(text), "%s", last ? "HOLD TO SAVE" : "HOLD FOR NEXT");
    drawText(c, text, 64, 38, 1);

    char dd[3], mo[3], yyyy[8];
    pad2(dd, day);
    pad2(mo, month);
    snprintf(yyyy, sizeof(yyyy), "%d", year % 10000);
    snprintf(text, sizeof(text), "%s/%s/%s", dd, mo, yyyy);
    float dl = 64 - textWidth(text, 1) / 2.0f;
    float cw = textWidth("00/", 1) + 1;
    if (!off(CF_DAY)) drawTextAt(c, dd, dl, 50, 1);
    drawTextAt(c, "/", dl + textWidth("00", 1) + 1, 50, 1);
    if (!off(CF_MONTH)) drawTextAt(c, mo, dl + cw, 50, 1);
    drawTextAt(c, "/", dl + cw + textWidth("00", 1) + 1, 50, 1);
    if (!off(CF_YEAR)) drawTextAt(c, yyyy, dl + 2 * cw, 50, 1);
}

int photoCount() { return art::PHOTOS.count; }

// The folder: animated stack on the left, label on the right (renderPhotoFolder)
void photoFolder(Canvas &c, uint32_t ms, int count) {
    drawFrame(c, art::GALLERY.frame((ms / 83) % art::GALLERY.count));
    char text[8];
    snprintf(text, sizeof(text), "%d", count);
    drawText(c, "PHOTOS", 97, 3, 1);
    drawText(c, text, 97, 17, 3);
    drawText(c, "HOLD TO", 97, 46, 1);
    drawText(c, "OPEN", 97, 55, 1);
}

// Inside the folder: the photo, plus a small "3/7" tag for a moment (renderPhotoViewer)
void photoViewer(Canvas &c, int index, uint32_t msSinceChange) {
    drawFrame(c, art::PHOTOS.frame(index % art::PHOTOS.count));
    if (msSinceChange < 1200) {
        char tag[24];
        snprintf(tag, sizeof(tag), "%d/%d", index + 1, (int)art::PHOTOS.count);
        int w = textWidth(tag, 1) + 4;
        int x0 = W - w - 1, y0 = H - 10;
        for (int y = y0; y < H; y++) c.span(y, x0, W - 1, false);
        drawTextAt(c, tag, x0 + 2, y0 + 2, 1);
    }
}

// =====================================================================
// Birthday sequence
// =====================================================================

// --- Happy birthday: bouncing words, rising balloons, fireworks ----------
static void drawBalloon(Canvas &c, float x, float y, bool filled, float phase) {
    fillEllipse(c, x, y, 12, 14, true);
    if (filled) fillEllipse(c, x - 2.5f, y - 3, 2.5f, 4, false);   // shine
    else fillEllipse(c, x, y, 7, 9, false);                        // outline balloon
    int kx = jsRound(x), ky = jsRound(y + 7.5f);                   // knot
    c.setPx(kx - 1, ky);
    c.setPx(kx, ky);
    c.setPx(kx + 1, ky);
    for (int i = 0; i < 12; i++) {                                  // wavy string
        c.setPx(jsRound(x + sinf(i * 0.7f + phase * 6)), jsRound(y + 9 + i));
    }
}

static void drawFirework(Canvas &c, float secs, int k) {
    static const int8_t SPOTS[7][2] = { { 18, 14 }, { 110, 12 }, { 40, 52 }, { 88, 54 }, { 64, 9 }, { 116, 46 }, { 10, 44 } };
    const float period = 1.8f;
    float local = fmodf(secs + k * 0.6f, period);
    int n = (int)floorf((secs + k * 0.6f) / period);
    float fx = SPOTS[(n * 3 + k) % 7][0];
    float fy = SPOTS[(n * 3 + k) % 7][1];
    if (local < 0.35f) {
        float ry = lerpf(66, fy, local / 0.35f);                    // rocket climbing
        line2(c, fx, ry, fx, ry + 3, 1.2f);
        return;
    }
    float b = (local - 0.35f) / 1.1f;
    if (b > 1) return;
    float r = 3 + 11 * (1 - (1 - b) * (1 - b));
    for (int i = 0; i < 12; i++) {
        if (b > 0.75f && (i + n) % 2) continue;                     // sparkle out
        float a = (i * 30 + k * 15) * PI_F / 180;
        float x = fx + r * cosf(a);
        float y = fy + r * sinf(a) + 4 * b * b;                     // a little gravity
        if (b < 0.55f) fillDisc(c, x, y, 1.1f);
        else c.setPx(jsRound(x), jsRound(y));
    }
}

// Each letter has its own black backing so balloons pass behind the words
static void drawBouncyText(Canvas &c, const char *text, float cx, int top, int scale, float secs, float shown, int startIndex) {
    int x = jsRound(cx - textWidth(text, scale) / 2.0f);
    for (int i = 0; text[i]; i++) {
        const art::Glyph *g = glyphFor(text[i]);
        int w = g ? g->w : 3;
        if (g && startIndex + i < shown) {
            int dy = jsRound(1.5f * sinf(2 * PI_F * 1.2f * secs - (startIndex + i) * 0.6f));
            for (int yy = top + dy - 1; yy < top + dy + 7 * scale + 1; yy++) {
                for (int xx = x - 1; xx < x + w * scale + 1; xx++) c.setPx(xx, yy, false);
            }
            char one[2] = { text[i], '\0' };
            drawTextAt(c, one, x, top + dy, scale);
        }
        x += (w + 1) * scale;
    }
}

static void animBirthday(Canvas &c, float secs) {
    // x, phase, rise speed (screens per second), filled
    static const struct { float x, phase, speed; bool filled; } BALLOONS[5] = {
        { 8, 0.0f, 0.16f, true },
        { 38, 0.45f, 0.13f, false },
        { 64, 0.75f, 0.11f, true },
        { 90, 0.2f, 0.14f, false },
        { 120, 0.6f, 0.12f, true },
    };
    for (int k = 0; k < 3; k++) drawFirework(c, secs, k);
    for (const auto &b : BALLOONS) {
        float k = cycle(secs * b.speed, 1, b.phase);
        drawBalloon(c, b.x + 2 * sinf(2 * PI_F * (secs * 0.5f + b.phase)), lerpf(78, -18, k), b.filled, b.phase);
    }
    float shown = secs / 0.07f;                                     // letters pop in one by one
    drawBouncyText(c, "HAPPY", 64, 5, 2, secs, shown, 0);
    drawBouncyText(c, "BIRTHDAY", 64, 25, 2, secs, shown, 5);
}

// --- Candle blown out: the flame bends away, shrinks, smoke curls up (animBlowout)
static void animBlowout(Canvas &c, float u) {
    const int TOP = 2, BOTTOM = 18, LEFT = 56, RIGHT = 72;
    const float WICK_X = 63.5f, WICK_Y = 19;
    float secs = u * 1.8f;
    drawFrame(c, art::BOOT_CAKE.frame(0));

    // Lift the flame off the cake so it can be redrawn bent and shrunk
    static uint8_t flameX[(BOTTOM - TOP + 1) * (RIGHT - LEFT + 1)];
    static uint8_t flameY[(BOTTOM - TOP + 1) * (RIGHT - LEFT + 1)];
    int count = 0;
    for (int y = TOP; y <= BOTTOM; y++) {
        for (int x = LEFT; x <= RIGHT; x++) {
            if (c.getPx(x, y)) {
                flameX[count] = x;
                flameY[count] = y;
                count++;
                c.setPx(x, y, false);
            }
        }
    }
    float out = smooth(secs / 0.5f);                                // 0 = burning, 1 = out
    if (out < 1) {
        float flick = 0.5f + 0.5f * sinf(secs * 60);
        for (int i = 0; i < count; i++) {
            float x = flameX[i], y = flameY[i];
            float h = (WICK_Y - y) / (WICK_Y - TOP);                // 0 at the wick, 1 at the tip
            float ny = WICK_Y - (WICK_Y - y) * (1 - 0.85f * out);
            float nx = x + h * (2 + 7 * out + flick) * fminf(1, secs / 0.15f);
            if (out < 0.85f || h < 0.3f) c.setPx(jsRound(nx), jsRound(ny));
        }
    }
    // Gust from the left
    if (secs < 0.45f) {
        static const int8_t GUST[3][2] = { { 7, 0 }, { 11, 4 }, { 15, 2 } };
        for (const auto &g : GUST) {
            float x = 28 + g[1] + 40 * secs;
            line2(c, x, g[0], x + 6, g[0], 1.2f);
        }
    }
    // Smoke: two wisps curling up from the wick
    if (secs > 0.4f) {
        for (int w = 0; w < 2; w++) {
            float age = secs - 0.4f - w * 0.35f;
            if (age <= 0) continue;
            float rise = 16 * age;
            Pt pts[12];
            int n = 0;
            for (int i = 0; i < 12; i++) {
                float y = WICK_Y - 2 - rise + i * 1.2f;
                if (y > WICK_Y - 1 || y < -3) continue;
                pts[n++] = { WICK_X + 3 * sinf((WICK_Y - y) * 0.32f + w * 2), y };
            }
            if (n > 1) strokePts(c, pts, n, 1.6f);
        }
    }
}

// --- Present opened: a double beat each second (heartbeatFrame) ------------
// Frame 9 is a smaller heart, 10 the fullest, 11 relaxed.
static int heartbeatFrame(uint32_t ms) {
    float k = cycle(ms / 1000.0f, 1);
    if (k < 0.08f || (k >= 0.24f && k < 0.32f)) return 9;          // squeeze
    if (k < 0.16f || (k >= 0.32f && k < 0.40f)) return 10;         // burst
    return 11;                                                      // rest
}

// --- Wave: the face pops up waving (drawWaveHand, renderWaveScene) ---------
static void drawWaveHand(Canvas &c, float secs, float enter) {
    const float wx = 112;
    float wy = 46 + (1 - enter) * 36;
    float angle = 24 * sinf(2 * PI_F * 2.2f * secs);
    line2(c, wx, wy, wx + 4, wy + 22, 4);                           // arm
    Pt palm[ROUNDED_N];
    int n = roundedRectPts(palm, wx, wy - 7, 13, 12, 0.6f);
    rotatePts(palm, n, wx, wy, angle);
    fillPoly(c, palm, n);
    static const float FINGERS[3] = { -4.2f, 0, 4.2f };
    for (float dx : FINGERS) {                                      // three cartoon fingers
        Pt f[2] = { { wx + dx, wy - 12 }, { wx + dx, wy - 19 } };
        rotatePts(f, 2, wx, wy, angle);
        strokePts(c, f, 2, 2.8f);
    }
    Pt thumb[2] = { { wx - 6, wy - 7 }, { wx - 11, wy - 11 } };
    rotatePts(thumb, 2, wx, wy, angle);
    strokePts(c, thumb, 2, 2.8f);
}

void waveScene(Canvas &c, float secs, float total) {
    renderPreviewAt(c, EXPRESSIONS[EXPR_HAPPY], fmodf(secs / (LOOP_MS / 1000.0f), 1.0f));
    float enter = smooth(secs / 0.3f) * smooth((total - secs) / 0.4f);
    drawWaveHand(c, secs, enter);
}

// One frame of a birthday step, ms after the step began (renderBootStep)
void bootStep(Canvas &c, int step, uint32_t ms) {
    float secs = ms / 1000.0f;
    c.clear();
    switch (step) {
        case BOOT_BIRTHDAY:
            animBirthday(c, secs);
            break;
        case BOOT_CAKE:
            drawFrame(c, art::BOOT_CAKE.frame((ms / FRAME_MS_BOOT) % art::BOOT_CAKE.count));
            break;
        case BOOT_BLOWOUT:
            animBlowout(c, clampf(ms / (float)BLOWOUT_MS));
            break;
        case BOOT_PRESENT:
            drawFrame(c, art::BOOT_PRESENT.frame((ms / FRAME_MS_BOOT) % art::BOOT_PRESENT.count));
            break;
        case BOOT_OPENING:
            drawFrame(c, art::BOOT_OPENING.frame(ms < OPEN_MS ? ms / FRAME_MS_BOOT : heartbeatFrame(ms - OPEN_MS)));
            break;
        case BOOT_WAVE:
            // The heart shrinks away (frames 18-20), then the face waves
            if (ms < 360) {
                uint32_t i = ms / 110;
                if (i < 3) drawFrame(c, art::BOOT_OPENING.frame(18 + i));
                break;
            }
            waveScene(c, secs - 0.36f, WAVE_MS / 1000.0f - 0.36f);
            break;
    }
}

// =====================================================================
// 18:00 random pool
// =====================================================================

// A big beating heart with two little ones bobbing (animPoolHearts)
void poolHearts(Canvas &c, float secs, float total) {
    c.clear();
    float out = smooth((total - secs) / 0.3f);
    float k = cycle(secs, 1);
    float beat = 1 + 0.13f * bump(k, 0, 0.16f, 0.5f) + 0.08f * bump(k, 0.2f, 0.34f, 0.5f);
    float s = easeOutBack(secs / 0.4f) * out * beat;
    if (s > 0.05f) fillHeart(c, 64, 31, 34 * s, 31 * s);
    static const float SMALL[2][4] = { { 30, 36, 0.3f, -12 }, { 98, 36, 0.45f, 12 } };
    for (int i = 0; i < 2; i++) {
        float x = SMALL[i][0], y = SMALL[i][1], delay = SMALL[i][2], tilt = SMALL[i][3];
        float g = easeOutBack((secs - delay) / 0.35f) * out;
        if (g < 0.05f) continue;
        float bob = 3 * sinf(2 * PI_F * (0.7f * secs + i * 0.5f));
        float sway = tilt + 8 * sinf(2 * PI_F * (0.5f * secs + i * 0.3f));
        fillHeart(c, x, y + bob, 18 * g, 16 * g, sway);
    }
    static const float TINY_X[3] = { 16, 112, 64 };
    for (int i = 0; i < 3; i++) {                                   // tiny hearts drifting up
        float u = cycle(secs, 0.6f, i / 3.0f);
        if (secs < 0.6f || u > 0.85f) continue;
        blitSprite(c, SPR_HEART_5, TINY_X[i] + 3 * sinf(6 * u + i), lerpf(66, 2, u));
    }
}

// Middle finger: rises (frames 0-13), wiggles (14-21), drops (22-27) (animPoolFinger)
void poolFinger(Canvas &c, uint32_t ms, uint32_t totalMs) {
    uint32_t downStart = totalMs > 600 ? totalMs - 600 : 0;
    int i;
    if (ms < 1400) i = ms / 100;
    else if (ms < downStart) i = 14 + ((ms - 1400) / 100) % 8;
    else i = imin(27, 22 + (int)((ms - downStart) / 100));
    if (i >= art::POOL_FINGER.count) i = art::POOL_FINGER.count - 1;
    drawFrame(c, art::POOL_FINGER.frame(i));
}

// Roses: one slow zoom spread over the whole event (animPoolFlowers)
void poolFlowers(Canvas &c, uint32_t ms, uint32_t totalMs) {
    int n = art::POOL_FLOWERS.count;
    int i = totalMs ? (int)((uint64_t)ms * n / totalMs) : 0;
    drawFrame(c, art::POOL_FLOWERS.frame(imin(n - 1, i)));
}

// Workouts: the event picks one each time it plays (animPoolWorkout)
void poolWorkout(Canvas &c, uint32_t ms, int which) {
    const art::Seq &s = which % WORKOUT_COUNT == 0 ? art::POOL_DEADLIFT
                      : which % WORKOUT_COUNT == 1 ? art::POOL_BENCH
                                                   : art::POOL_PULLUP;
    drawFrame(c, s.frame((ms / 83) % s.count));
}

// An open book, two pages turn, then a light bulb switches on (animPoolStudy)
static void studyPage(Pt *out, int side) {
    int n = 0;
    for (int i = 0; i <= 8; i++) {                                  // top edge curls up towards the outside
        float k = i / 8.0f;
        out[n++] = { 64 + side * 30 * k, 32 - 6 * sinf(PI_F * k * 0.6f) };
    }
    out[n++] = { 64 + side * 30.0f, 52 };
    for (int i = 8; i >= 0; i--) {
        float k = i / 8.0f;
        out[n++] = { 64 + side * 30 * k, 55 - 3 * sinf(PI_F * k * 0.5f) };
    }
}

void poolStudy(Canvas &c, float secs, float total) {
    c.clear();
    float s = easeOutBack(secs / 0.35f) * smooth((total - secs) / 0.3f);
    if (s < 0.05f) return;

    Pt pts[25];
    for (int side = -1; side <= 1; side += 2) {
        studyPage(pts, side);                                       // 19 points
        scalePts(pts, 19, 64, 40, s, s);
        fillPoly(c, pts, 19, false);
        pts[19] = pts[0];
        strokePts(c, pts, 20, 2);
        for (int row = 0; row < 4; row++) {                         // lines of writing
            float y = 36 + row * 4.5f;
            Pt a[2] = { { 64 + side * 5.0f, y }, { 64 + side * (row == 3 ? 16.0f : 24.0f), y - 1.5f } };
            scalePts(a, 2, 64, 40, s, s);
            drawLine(c, a[0].x, a[0].y, a[1].x, a[1].y);
        }
    }
    Pt cover[3] = { { 33, 54 }, { 64, 58 }, { 95, 54 } };          // cover under the pages
    scalePts(cover, 3, 64, 40, s, s);
    strokePts(c, cover, 3, 2);

    // Two pages turning, right to left
    static const float STARTS[2] = { 0.8f, 1.7f };
    for (float start : STARTS) {
        float k = smooth((secs - start) / 0.7f);
        if (k <= 0 || k >= 1) continue;
        float ex = 64 + 30 * cosf(PI_F * k);
        float lift = sinf(PI_F * k);
        Pt page[5] = { { 64, 32 }, { ex, 26 - 8 * lift }, { ex, 52 - 4 * lift }, { 64, 55 } };
        scalePts(page, 4, 64, 40, s, s);
        fillPoly(c, page, 4, false);
        page[4] = page[0];
        strokePts(c, page, 5, 2);
    }

    // Idea! A light bulb switches on above the book
    float bulb = easeOutBack((secs - 2.6f) / 0.35f);
    if (bulb > 0.05f) {
        float b = bulb * s;
        int n = arcPts(pts, 64, 10, 6.5f, 0, 360, 24);
        scalePts(pts, n, 64, 12, b, b);
        strokePts(c, pts, n, 2);
        Pt base[2] = { { 61, 17 }, { 67, 17 } };
        scalePts(base, 2, 64, 12, b, b);
        strokePts(c, base, 2, 1.6f);
        base[0] = { 62, 20 };
        base[1] = { 66, 20 };
        scalePts(base, 2, 64, 12, b, b);
        strokePts(c, base, 2, 1.6f);
        Pt filament[4] = { { 61.5f, 11 }, { 63, 8 }, { 64.5f, 11 }, { 66, 8 } };
        scalePts(filament, 4, 64, 12, b, b);
        strokePts(c, filament, 4, 1.2f);
        float rays = smooth((secs - 2.9f) / 0.3f);
        if (rays > 0) {
            static const float RAYS[5] = { -160, -125, -90, -55, -20 };
            for (float deg : RAYS) {
                float a = deg * PI_F / 180;
                float r0 = 9.5f;
                float r1 = 9.5f + 4 * rays;
                Pt ray[2] = { { 64 + r0 * cosf(a), 10 + r0 * sinf(a) }, { 64 + r1 * cosf(a), 10 + r1 * sinf(a) } };
                scalePts(ray, 2, 64, 12, b, b);
                strokePts(c, ray, 2, 1.6f);
            }
        }
    }
}

// Four-point stars twinkle all over, a shooting star streaks past (animPoolSparkles)
void poolSparkles(Canvas &c, float secs, float total) {
    static const int8_t SPOTS[14][2] = {
        { 14, 12 }, { 38, 30 }, { 62, 10 }, { 88, 26 }, { 112, 12 }, { 24, 50 }, { 52, 46 },
        { 76, 54 }, { 104, 44 }, { 120, 58 }, { 8, 34 }, { 96, 6 }, { 44, 6 }, { 68, 32 },
    };
    c.clear();
    float out = smooth((total - secs) / 0.4f);
    for (int i = 0; i < 14; i++) {
        int x = SPOTS[i][0], y = SPOTS[i][1];
        float period = 1.1f + (i % 4) * 0.15f;
        float local = cycle(secs, 1 / period, i * 0.37f);
        float start = 0.05f * i;                                    // they fill the screen one by one
        if (secs < start || local > 0.7f) continue;
        float r = (4 + (i % 3) * 2.5f) * sinf(PI_F * local / 0.7f) * out;
        if (r < 1) {
            c.setPx(x, y);
        } else {
            fillStar(c, x, y, r);
            if (r > 5.5f) {                                         // diagonal glints on the big ones
                float g = r * 0.5f;
                static const int8_t DIAG[4][2] = { { 1, 1 }, { 1, -1 }, { -1, 1 }, { -1, -1 } };
                for (const auto &d : DIAG) c.setPx(jsRound(x + d[0] * g), jsRound(y + d[1] * g));
            }
        }
    }
    // Shooting star with a dotted tail
    float u = (secs - 1.3f) / 1.0f;
    if (u > 0 && u < 1) {
        float hx = lerpf(-10, 140, u);
        float hy = lerpf(4, 44, u);
        fillStar(c, hx, hy, 7);
        for (int k = 1; k <= 6; k++) c.setPx(jsRound(hx - k * 5), jsRound(hy - k * 1.35f));
    }
}

// =====================================================================
// Messages (wrapText, layoutMessage, animMessage)
// =====================================================================
static constexpr int MAX_LINES = 8;
static constexpr int LINE_CHARS = 40;

struct Layout {
    char lines[MAX_LINES][LINE_CHARS];
    int count;
    int scale;
};

static void copyLine(char *dst, const char *src) {
    size_t n = strlen(src);
    if (n > LINE_CHARS - 1) n = LINE_CHARS - 1;
    memcpy(dst, src, n);
    dst[n] = '\0';
}

static int wrapText(const char *text, int scale, int maxW, char lines[][LINE_CHARS]) {
    int count = 0;
    char line[LINE_CHARS * 2] = "";
    char test[LINE_CHARS * 4];
    const char *p = text;
    while (true) {
        const char *end = strchr(p, ' ');
        int len = end ? (int)(end - p) : (int)strlen(p);
        if (line[0]) snprintf(test, sizeof(test), "%s %.*s", line, len, p);
        else snprintf(test, sizeof(test), "%.*s", len, p);
        if (textWidth(test, scale) <= maxW || !line[0]) {
            copyLine(line, test);
        } else {
            if (count < MAX_LINES) copyLine(lines[count++], line);
            snprintf(line, sizeof(line), "%.*s", len, p);
        }
        if (!end) break;
        p = end + 1;
    }
    if (line[0] && count < MAX_LINES) copyLine(lines[count++], line);
    return count;
}

// Big letters if they fit in two or three lines, otherwise small ones
static void layoutMessage(const art::Message &msg, Layout &out) {
    out.count = wrapText(msg.text, 2, 124, out.lines);
    bool fits = out.count <= (msg.heart ? 2 : 3);
    for (int i = 0; i < out.count && fits; i++) fits = textWidth(out.lines[i], 2) <= 124;
    if (fits) {
        out.scale = 2;
        return;
    }
    out.count = wrapText(msg.text, 1, 124, out.lines);
    out.scale = 1;
}

void message(Canvas &c, float secs, float total, const art::Message &msg, int kind) {
    c.clear();
    static Layout L;
    layoutMessage(msg, L);
    const int gap = 3;
    int lineH = 7 * L.scale + gap;
    int heartH = msg.heart ? 16 : 0;
    int blockH = L.count * lineH - gap + heartH;
    int top = jsRound((64 - blockH) / 2.0f);

    // Type the letters in, then hold
    int chars = 0;
    for (int i = 0; i < L.count; i++) chars += (int)strlen(L.lines[i]);
    float typeTime = fminf(1.6f, chars * 0.05f);
    float shown = (secs / typeTime) * chars;
    float out = smooth((total - secs) / 0.3f);
    bool typed = secs >= typeTime;

    // Text boxes, so decorations only go where they won't touch the words
    float boxes[MAX_LINES + 1][4];
    int nb = 0;
    for (int i = 0; i < L.count; i++) {
        float w = textWidth(L.lines[i], L.scale);
        boxes[nb][0] = 64 - w / 2 - 3;
        boxes[nb][1] = top + i * lineH - 2;
        boxes[nb][2] = 64 + w / 2 + 3;
        boxes[nb][3] = top + i * lineH + 7 * L.scale + 1;
        nb++;
    }
    if (msg.heart) {
        boxes[nb][0] = 52;
        boxes[nb][1] = top + L.count * lineH - gap;
        boxes[nb][2] = 76;
        boxes[nb][3] = top + blockH + 2;
        nb++;
    }
    auto clear = [&](float x, float y, float r) {
        for (int i = 0; i < nb; i++) {
            if (!(x + r < boxes[i][0] || x - r > boxes[i][2] || y + r < boxes[i][1] || y - r > boxes[i][3])) return false;
        }
        return true;
    };

    // Decorations, in the space around the words
    if (typed && out > 0.5f) {
        if (kind == art::MSG_CUTE) {
            static const float XS[3] = { 8, 120, 18 };
            for (int i = 0; i < 3; i++) {
                float u = cycle(secs, 0.5f, i / 3.0f);
                float x = XS[i] + 2 * sinf(6 * u + i);
                float y = lerpf(66, 2, u);
                if (u < 0.85f && clear(x, y, 3)) blitSprite(c, SPR_HEART_5, x, y);
            }
        } else if (kind == art::MSG_COMPLIMENT) {
            static const float SPOTS[4][2] = { { 8, 8 }, { 120, 10 }, { 10, 56 }, { 118, 54 } };
            for (int i = 0; i < 4; i++) {
                float r = 5 * fmaxf(0, sinf(2 * PI_F * (secs * 0.9f + i * 0.25f)));
                if (r >= 1 && clear(SPOTS[i][0], SPOTS[i][1], 5)) fillStar(c, SPOTS[i][0], SPOTS[i][1], r);
            }
        } else {
            static const float SPOTS[4][2] = { { 8, 34 }, { 120, 34 }, { 8, 12 }, { 120, 12 } };
            for (int i = 0; i < 4; i++) {
                float hop = fabsf(sinf(2 * PI_F * (secs * 1.2f + i * 0.5f)));
                if (clear(SPOTS[i][0], SPOTS[i][1] - 3, 8)) fillStar(c, SPOTS[i][0], SPOTS[i][1] - 6 * hop, 5);
            }
        }
    }

    for (int i = 0; i < L.count; i++) {
        // Black backing so decorations pass behind the words
        int w = textWidth(L.lines[i], L.scale);
        int left = jsRound(64 - w / 2.0f);
        for (int y = top - 1; y <= top + 7 * L.scale; y++) {
            for (int x = left - 2; x <= left + w + 1; x++) c.setPx(x, y, false);
        }
        typeText(c, L.lines[i], 64, top, L.scale, shown);
        shown -= strlen(L.lines[i]);
        top += lineH;
    }

    if (msg.heart) {
        float k = cycle(secs, 1);
        float beat = 1 + 0.15f * bump(k, 0, 0.16f, 0.5f) + 0.08f * bump(k, 0.2f, 0.34f, 0.5f);
        float s = easeOutBack((secs - typeTime) / 0.3f) * out * beat;
        if (s > 0.05f) fillHeart(c, 64, top - gap + 9, 16 * s, 14 * s);
    }
}

// =====================================================================
// BANNER FLYBY (18:00 pool): a duck or a little plane tows a fluttering
// message banner across a city skyline (animBannerFlyby). The motion is
// worked out in double, like the browser, so it lands on the same pixels.
// =====================================================================
static constexpr double FLYBY_SPEED = 42;      // px per second
static constexpr int FLYBY_ROPE = 9;
static int flyerWidth(bool duck) { return duck ? 16 : 19; }
static inline int roundD(double v) { return (int)floor(v + 0.5); }

bool bannerFits(const art::Message &msg) { return strlen(msg.text) <= (size_t)BANNER_MAX_CHARS; }

static int bannerWidth(const art::Message &msg) { return textWidth(msg.text, 1) + (msg.heart ? 8 : 0) + 12; }

uint32_t flybyMs(const art::Message &msg, bool duck) {
    int len = bannerWidth(msg) + FLYBY_ROPE + flyerWidth(duck);
    return (uint32_t)roundD(((W + len + 4) / FLYBY_SPEED + 0.4) * 1000);
}

// Fixed skyline along the bottom, built once from the simulator's seeded generator
struct Building {
    int x, w, h;
    bool mast;
    uint8_t litCount;
    uint8_t lit[48][2];
};
static Building skyline[24];
static int skylineCount = -1;

static void buildSkyline() {
    game::Rng rng = game::makeRng(42);
    skylineCount = 0;
    int x = -2;
    while (x < W && skylineCount < 24) {
        Building &b = skyline[skylineCount++];
        b.w = 7 + (int)floor(rng.next() * 9);
        b.h = 9 + (int)floor(rng.next() * 14);
        b.litCount = 0;
        for (int wy = 3; wy < b.h - 2; wy += 3)
            for (int wx = 2; wx < b.w - 2; wx += 2)
                if (rng.next() < 0.35 && b.litCount < 48) { b.lit[b.litCount][0] = wx; b.lit[b.litCount][1] = wy; b.litCount++; }
        b.mast = rng.next() < 0.2;
        b.x = x;
        x += b.w - 1;
    }
}

static void rectD(Canvas &c, double fx, double fy, int w, int h, bool on) {
    int x = roundD(fx), y = roundD(fy);
    for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) c.setPx(x + i, y + j, on);
}

static void drawSkyline(Canvas &c, double secs) {
    if (skylineCount < 0) buildSkyline();
    // moon and a few twinkling stars
    fillDisc(c, 112, 9, 5, true);
    fillDisc(c, 114.5f, 7.5f, 4.6f, false);
    static const int STARS[7][2] = { { 8, 6 }, { 30, 12 }, { 52, 4 }, { 76, 10 }, { 96, 3 }, { 122, 20 }, { 18, 24 } };
    for (int i = 0; i < 7; i++) {
        if ((int)floor(secs * 2 + i * 1.7) % 4 != 0) c.setPx(STARS[i][0], STARS[i][1]);
    }
    for (int k = 0; k < skylineCount; k++) {
        const Building &b = skyline[k];
        int top = H - b.h;
        rectD(c, b.x, top, b.w, b.h, false);
        for (int i = 0; i < b.w; i++) c.setPx(b.x + i, top);
        for (int j = 0; j < b.h; j++) { c.setPx(b.x, top + j); c.setPx(b.x + b.w - 1, top + j); }
        for (int i = 0; i < b.litCount; i++) c.setPx(b.x + b.lit[i][0], top + b.lit[i][1]);
        if (b.mast) {
            int mx = b.x + b.w / 2;
            for (int j = 1; j <= 5; j++) c.setPx(mx, top - j);
            if ((int)floor(secs * 1.5) % 2 == 0) c.setPx(mx, top - 6);   // blinking aircraft light
        }
    }
}

static void drawPlane(Canvas &c, int nx, int cy, double secs) {
    fillEllipse(c, nx - 8, cy, 17, 6, true);                                     // fuselage
    Pt fin[3] = { { (float)(nx - 17), (float)(cy - 1) }, { (float)(nx - 17), (float)(cy - 7) }, { (float)(nx - 12), (float)(cy - 1) } };
    fillPoly(c, fin, 3);                                                         // tail fin
    rectD(c, nx - 19, cy - 1, 5, 2, true);                                       // tailplane
    Pt wing[4] = { { (float)(nx - 12), (float)(cy + 1) }, { (float)(nx - 5), (float)(cy + 1) },
                   { (float)(nx - 7), (float)(cy + 5) }, { (float)(nx - 12), (float)(cy + 5) } };
    fillPoly(c, wing, 4);
    c.setPx(nx - 4, cy - 1, false); c.setPx(nx - 3, cy - 1, false);              // cockpit window
    for (int wx = nx - 13; wx <= nx - 7; wx += 2) c.setPx(wx, cy - 1, false);    // cabin windows
    c.setPx(nx, cy);                                                             // spinner
    bool longBlade = (int)floor(secs * 20) % 2 == 0;                             // spinning propeller
    for (int j = longBlade ? -4 : -1; j <= (longBlade ? 4 : 1); j++) c.setPx(nx + 1, cy + j);
}

static void drawDuck(Canvas &c, int nx, int cy, double secs) {
    int flap = (int)floor(secs * 6) % 4;                                         // up, mid, down, mid
    fillEllipse(c, nx - 8, cy + 1, 13, 7, true);                                 // body
    Pt tail[3] = { { (float)(nx - 16), (float)(cy - 1) }, { (float)(nx - 12), (float)cy }, { (float)(nx - 13), (float)(cy + 3) } };
    fillPoly(c, tail, 3);
    fillDisc(c, nx - 2, cy - 3, 2.8f, true);                                     // head
    Pt beak[3] = { { (float)nx, (float)(cy - 4) }, { (float)(nx + 4), cy - 2.5f }, { (float)nx, cy - 1.5f } };
    fillPoly(c, beak, 3);
    c.setPx(nx - 2, cy - 4, false);                                              // eye
    if (flap == 0) {
        Pt w[3] = { { (float)(nx - 11), (float)cy }, { (float)(nx - 5), (float)cy }, { (float)(nx - 10), (float)(cy - 8) } };
        fillPoly(c, w, 3);
    } else if (flap == 2) {
        Pt w[3] = { { (float)(nx - 11), (float)(cy + 2) }, { (float)(nx - 5), (float)(cy + 2) }, { (float)(nx - 10), (float)(cy + 9) } };
        fillPoly(c, w, 3);
        drawLine(c, nx - 11, cy + 1, nx - 5, cy + 1, false);                     // wing edge over the body
    } else {
        Pt w[3] = { { (float)(nx - 12), (float)cy }, { (float)(nx - 5), (float)cy }, { (float)(nx - 9), (float)(cy - 4) } };
        fillPoly(c, w, 3);
    }
}

static uint8_t bannerBuf[BUF_BYTES];

void bannerFlyby(Canvas &c, double secs, const art::Message &msg, bool duck) {
    c.clear();
    drawSkyline(c, secs);
    int fw = flyerWidth(duck);
    int bw = bannerWidth(msg);
    double nose = -2 + secs * FLYBY_SPEED;
    auto bob = [duck](double t) { return 25 + sin(t * (duck ? 5 : 2.2)) * (duck ? 2 : 1.5); };
    int cy = roundD(bob(secs));
    double tail = nose - fw + 1;                    // where the rope is tied
    double front = tail - FLYBY_ROPE;               // banner's leading edge

    // The banner's words (and heart), drawn once at the left of a spare canvas
    Canvas text(bannerBuf);
    text.clear();
    drawTextAt(text, msg.text, 4, 2, 1);
    int tw = textWidth(msg.text, 1);
    if (msg.heart) {
        static const char *const HEART[5] = { "##.##", "#####", "#####", ".###.", "..#.." };
        int hx = 4 + tw + 3;
        for (int j = 0; j < 5; j++) for (int i = 0; i < 5; i++) if (HEART[j][i] == '#') text.setPx(hx + i, 3 + j);
    }
    auto textPx = [&](int r, int u) { return u < W && text.getPx(u, r); };

    // Each column follows the flyer's path a moment later, plus a flutter
    // that grows towards the loose end
    bool haveFront = false;
    int topAtFront = 0, bottomAtFront = 0;
    for (int col = 0; col < bw; col++) {            // col = 0 at the leading edge
        int x = roundD(front - col);
        if (x < 0 || x >= W) continue;
        double lag = (FLYBY_ROPE + col) / FLYBY_SPEED;
        double amp = 0.4 + 1.2 * ((double)col / bw);
        int top = roundD(bob(secs - lag) - 5 + amp * sin(secs * 9 - col * 0.22));
        int u = bw - 1 - col;                       // text column (text reads left to right)
        int notch = 4 - u > 0 ? 4 - u : 0;          // forked loose end
        for (int r = 0; r < 11; r++) {
            if (notch && abs(r - 5) < notch) continue;
            bool edge = r == 0 || r == 10;
            c.setPx(x, top + r, edge || !textPx(r, u));
        }
        if (col == 0) { haveFront = true; topAtFront = top; bottomAtFront = top + 10; }
    }
    // tow rope
    if (haveFront) {
        drawLine(c, roundD(tail), cy, roundD(front) + 1, topAtFront);
        drawLine(c, roundD(tail), cy, roundD(front) + 1, bottomAtFront);
    }
    if (duck) drawDuck(c, roundD(nose), cy, secs);
    else drawPlane(c, roundD(nose), cy, secs);
}

}  // namespace anim
