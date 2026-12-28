// expressions.cpp - the 19 expressions, in the simulator's order
// ---------------------------------------------------------------------
// Each expression has up to three parts:
//   shape   the eye and mouth targets the face eases towards
//   motion  idle movement added on top every frame (optional)
//   extras  decorations drawn last (optional)
//
// Shapes start from the default face (EYE_BASE, MOUTH_BASE at their home
// positions). "y += -3" here is "dy: -3" in the simulator's recipe.
// ---------------------------------------------------------------------
#include <initializer_list>
#include "expressions.h"
#include "sprites.h"

namespace face {

// Apply the same settings to both eyes
static void both(Face &f, void (*set)(Eye &)) {
    set(f.L);
    set(f.R);
}

// ---- 1 Smiley ---------------------------------------------------------
// TechTalkies' tall capsule eyes with a gentle closed smile.
static void smileyShape(Face &f) {
    both(f, [](Eye &e) { e.w = 24; e.h = 32; e.round = 0.9f; });
    f.M.w = 16; f.M.curve = 3;
}

// ---- 2 Happy ----------------------------------------------------------
// Crescent eyes, solid white open grin, little bounce.
static void happyShape(Face &f) {
    both(f, [](Eye &e) { e.y += -3; e.w = 28; e.h = 27; e.cheek = 0.5f; });
    f.M.w = 26; f.M.th = 2; f.M.curve = 4; f.M.open = 8; f.M.lift = 0.15f; f.M.solid = 1;
}
static void happyMotion(Frame &f, float t, float p) {
    f.dy -= 1.6f * fabsf(wave(t, 2)) * p;
}

// ---- 3 Laughing -------------------------------------------------------
// Squeezed > < eyes, wide open laugh that pulses with the bounce.
static void laughingShape(Face &f) {
    both(f, [](Eye &e) { e.y += -2; e.w = 20; e.open = 0; e.kink = 7; });
    f.M.y += 1; f.M.w = 28; f.M.th = 2; f.M.curve = 4; f.M.open = 9; f.M.lift = 0.12f;
}
static void laughingMotion(Frame &f, float t, float p) {
    float k = 1.3f * wave(t, 4) * p;
    f.L.kink += k;
    f.R.kink += k;
    f.dx += 0.8f * wave(t, 8) * p;
    f.dy -= 2.4f * fabsf(wave(t, 4)) * p;
    f.M.open += (2 * fabsf(wave(t, 4)) - 1.2f) * p;
}

// ---- 4 Funny ----------------------------------------------------------
// Tilted n-shaped eyes, lopsided open grin, tears of laughter.
static void funnyShape(Face &f) {
    both(f, [](Eye &e) { e.y += -2; e.w = 22; e.open = 0; e.bend = -5; e.tilt = -14; });
    f.M.w = 26; f.M.th = 2; f.M.curve = 3.5f; f.M.open = 8; f.M.lift = 0.12f; f.M.smirk = 2;
}
static void funnyMotion(Frame &f, float t, float p) {
    f.dx += 1.0f * wave(t, 6) * p;
    f.dy -= 1.0f * fabsf(wave(t, 3)) * p;
}
static void funnyExtras(Drawer &d, float t, float p, const Frame &) {
    float tears = clampf(p * 2 - 1);
    static const float SIDES[2][2] = { { 27, -1 }, { 101, 1 } };
    for (int s = 0; s < 2; s++) {
        float x = SIDES[s][0], side = SIDES[s][1];
        for (float offset : { 0.0f, 0.5f }) {
            float u = cycle(t, 3, offset);
            float v = tears * smooth(u / 0.15f) * (1 - 0.35f * u);
            if (v > 0.4f) d.sprite(SPR_TEAR, x + side * (2 + 8 * u), EYE_Y + 2 - 7 * u + 26 * u * u);
        }
    }
}

// ---- 5 Sad ------------------------------------------------------------
// Drooping lids, trembling frown, a single tear from one eye.
static void sadShape(Face &f) {
    both(f, [](Eye &e) { e.y += 5; e.w = 24; e.h = 24; e.lid = 0.3f; e.slant = -16; });
    f.M.y += 1; f.M.w = 16; f.M.curve = -4.5f;
}
static void sadMotion(Frame &f, float t, float p) {
    f.dy += (1 + 1 * wave(t, 1, 0.75f)) * p;
    f.M.wave = 0.45f * p;
    f.M.wavePhase = 2 * PI_F * 6 * t;
}
static void sadExtras(Drawer &d, float t, float, const Frame &) {
    float u = (t - 0.3f) / 0.5f;
    if (u > 0.05f && u < 0.95f) d.sprite(SPR_TEAR, RIGHT_X + 10, EYE_Y + 15 + 16 * u * u);
}

// ---- 6 Angry ----------------------------------------------------------
// Slanted heavy lids, gritted zigzag mouth, throbbing anger mark.
static void angryShape(Face &f) {
    both(f, [](Eye &e) { e.y += 2; e.w = 28; e.h = 24; e.round = 0.9f; e.tilt = 5; e.lid = 0.42f; e.slant = 26; });
    f.M.y += 1; f.M.w = 24; f.M.th = 2; f.M.curve = -3; f.M.zig = 0.8f;
}
static void angryMotion(Frame &f, float t, float p) {
    f.dx += 0.8f * wave(t, 11) * p;
}
static void angryExtras(Drawer &d, float t, float p, const Frame &) {
    if (p < 0.4f) return;
    d.sprite(fabsf(wave(t, 3)) > 0.55f ? SPR_ANGER : SPR_ANGER_SMALL, 117, 8);
}

// ---- 7 Crying ---------------------------------------------------------
// Scrunched eyes, wobbling wail, streams of tears.
static void cryingShape(Face &f) {
    both(f, [](Eye &e) { e.y += -2; e.w = 24; e.open = 0; e.bend = 1; e.tilt = -14; });
    f.M.y += 1; f.M.w = 20; f.M.th = 2; f.M.curve = -5; f.M.open = 7; f.M.lift = 0.5f;
}
static void cryingMotion(Frame &f, float t, float p) {
    f.dy -= 1 * fabsf(wave(t, 4)) * p;
    f.M.wave = 0.3f * p;
    f.M.wavePhase = 2 * PI_F * 5 * t;
}
static void cryingExtras(Drawer &d, float t, float p, const Frame &) {
    float tears = clampf(p * 2 - 1);
    for (float x : { LEFT_X - 6, RIGHT_X + 6 }) {
        for (int i = 0; i < 4; i++) {
            float u = cycle(t, 3, i / 4.0f);
            if (tears * smooth(u / 0.1f) > 0.4f) d.sprite(SPR_TEAR, x, lerpf(EYE_Y + 4, 68, u));
        }
    }
}

// ---- 8 Loving ---------------------------------------------------------
// Beating heart eyes, warm smile, little hearts drifting up all round.
static void lovingShape(Face &f) {
    both(f, [](Eye &e) { e.y += -1; e.w = 29; e.h = 27; e.heart = 1; });
    f.M.w = 18; f.M.curve = 4;
}
static void lovingMotion(Frame &f, float t, float p) {
    float ph = cycle(t, 3);
    float beat = (0.12f * bump(ph, 0, 0.22f, 0.5f) + 0.07f * bump(ph, 0.24f, 0.44f, 0.5f)) * p;
    f.L.w *= 1 + beat;  f.L.h *= 1 + beat;
    f.R.w *= 1 + beat;  f.R.h *= 1 + beat;
    f.dy -= 0.7f * wave(t, 2) * p;
}
static void lovingExtras(Drawer &d, float t, float p, const Frame &) {
    // x, phase offset, full size, sway for each stream of hearts
    static const float STREAMS[6][4] = {
        { 64, 0.0f, 7, 2 },
        { 64, 0.5f, 5, 2 },
        { 12, 0.2f, 5, 3 },
        { 19, 0.7f, 4, 2 },
        { 116, 0.4f, 5, 3 },
        { 109, 0.9f, 4, 2 },
    };
    for (const auto &s : STREAMS) {
        float u = cycle(t, 2, s[1]);
        float size = s[2] * p * smooth(u / 0.25f) * smooth((1 - u) / 0.3f);
        uint8_t id = heartSprite(size);
        if (id != SPRITE_COUNT) d.sprite(id, s[0] + s[3] * wave(u, 1), lerpf(46, 4, u));
    }
}

// ---- 9 Embarrassed ----------------------------------------------------
// Looks away, double blink, wobbly mouth, blush and a sweat drop.
static void embarrassedShape(Face &f) {
    both(f, [](Eye &e) { e.y += 2; e.x += -4; e.w = 23; e.h = 22; e.lid = 0.24f; e.slant = -10; });
    f.M.x += -2; f.M.w = 14; f.M.th = 2; f.M.curve = 1; f.M.wave = 1;
}
static void embarrassedMotion(Frame &f, float t, float p) {
    float dart = -1.4f * wave(t, 2) * p;
    float shut = fmaxf(blinkAt(t, 0.48f, 0.07f), blinkAt(t, 0.58f, 0.07f));
    f.L.x += dart;  f.L.open *= 1 - shut;
    f.R.x += dart;  f.R.open *= 1 - shut;
    f.dx += 0.4f * wave(t, 9) * p;
    f.M.wavePhase = 2 * PI_F * 2 * t;
}
static void embarrassedExtras(Drawer &d, float t, float p, const Frame &) {
    if (p < 0.4f) return;
    d.sprite(SPR_BLUSH, LEFT_X - 4, 40);
    d.sprite(SPR_BLUSH, RIGHT_X + 4, 40);
    d.sprite(SPR_SWEAT, 118, 6 + 5 * cycle(t, 1));
}

// ---- 10 Surprised -----------------------------------------------------
// Tall stretched eyes, round o mouth, burst lines.
static void surprisedShape(Face &f) {
    both(f, [](Eye &e) { e.y += -3; e.w = 22; e.h = 35; });
    f.M.w = 10; f.M.th = 2; f.M.curve = 0; f.M.open = 8; f.M.lift = 0.5f;
}
static void surprisedMotion(Frame &f, float t, float p) {
    float stretch = 1.6f * wave(t, 3) * p;
    float shut = fmaxf(blinkAt(t, 0.58f, 0.07f), blinkAt(t, 0.68f, 0.07f));
    f.L.h += stretch;  f.L.open *= 1 - shut;
    f.R.h += stretch;  f.R.open *= 1 - shut;
    f.dy -= 0.7f * wave(t, 3) * p;
    f.M.open += 0.8f * wave(t, 3) * p;
}
static void surprisedExtras(Drawer &d, float, float p, const Frame &) {
    float burst = clampf(p);
    if (burst < 0.3f) return;
    static const float SIDES[2][2] = { { LEFT_X - 16, -1 }, { RIGHT_X + 16, 1 } };
    for (int s = 0; s < 2; s++) {
        float cx = SIDES[s][0], side = SIDES[s][1];
        for (float deg : { -40.0f, 0.0f, 40.0f }) {
            float a = (deg + side * 30) * PI_F / 180;
            float r0 = 3;
            float r1 = 3 + 4 * burst;
            d.line(cx + r0 * sinf(a), 9 - r0 * cosf(a), cx + r1 * sinf(a), 9 - r1 * cosf(a));
        }
    }
}

// ---- 11 Shocked -------------------------------------------------------
// Big solid eyes, the whole face shaking, big O mouth, gloom lines, sweat.
static void shockedShape(Face &f) {
    both(f, [](Eye &e) { e.y += -2; e.w = 28; e.h = 36; });
    f.M.y += 1; f.M.w = 14; f.M.th = 2; f.M.curve = 0; f.M.open = 11; f.M.lift = 0.5f;
}
static void shockedMotion(Frame &f, float t, float p) {
    f.dx += 0.75f * wave(t, 13) * p;
}
static void shockedExtras(Drawer &d, float t, float p, const Frame &) {
    if (p < 0.3f) return;
    static const float XS[3] = { 58, 64, 70 };
    for (int i = 0; i < 3; i++) {
        int len = jsRound((4 + 1.5f * wave(t, 4, i / 3.0f)) * p);
        for (int y = 0; y < len; y++) d.px(XS[i], y);
    }
    d.sprite(SPR_SWEAT, 121, 10 + 6 * cycle(t, 2));
}

// ---- 12 Thinking ------------------------------------------------------
// Gazes up and aside, one lidded eye, hmm mouth pulled sideways, dots.
static void thinkingShape(Face &f) {
    f.L.x += 4; f.L.y += -3; f.L.w = 24; f.L.h = 24; f.L.lid = 0.32f; f.L.slant = 16;
    f.R.x += 4; f.R.y += -4; f.R.w = 25; f.R.h = 25;
    f.M.x += 5; f.M.w = 12; f.M.curve = -1.5f; f.M.smirk = 3;
}
static void thinkingMotion(Frame &f, float t, float p) {
    float drift = 1.4f * wave(t, 1) * p;
    f.L.x += drift;
    f.R.x += drift;
    f.M.x += drift * 0.5f;
}
static void thinkingExtras(Drawer &d, float t, float p, const Frame &) {
    static const struct { float x, y; uint8_t id; } DOTS[3] = {
        { 109, 9, SPR_DOT_2 }, { 116, 6, SPR_DOT_3 }, { 123, 3, SPR_DOT_4 },
    };
    float u = cycle(t, 2);
    for (int i = 0; i < 3; i++) {
        float v = smooth((u - 0.12f - i * 0.16f) / 0.08f) * smooth((0.92f - u) / 0.08f) * p;
        if (v > 0.5f) d.sprite(DOTS[i].id, DOTS[i].x, DOTS[i].y);
    }
}

// ---- 13 Winking -------------------------------------------------------
// One big eye, one n-shaped wink, cheeky smile with the tongue out.
static void winkingShape(Face &f) {
    f.L.y += -1; f.L.w = 28; f.L.h = 29;
    f.R.y += -3; f.R.w = 22; f.R.open = 0; f.R.bend = -4; f.R.tilt = -8;
    f.M.w = 20; f.M.curve = 4; f.M.smirk = 2; f.M.tongueOut = 1; f.M.tongueX = 2;
}
static void winkingMotion(Frame &f, float t, float p) {
    f.dy -= 0.7f * fabsf(wave(t, 2)) * p;
}
static void winkingExtras(Drawer &d, float t, float p, const Frame &) {
    if (p < 0.5f) return;
    d.sprite(fabsf(wave(t, 3)) > 0.5f ? SPR_SPARKLE_BIG : SPR_SPARKLE_SMALL, 117, 12);
}

// ---- 14 Cool & confident ----------------------------------------------
// Sunglasses with a sweeping glint, smug smirk, slow glance, chin lift.
static void coolShape(Face &f) {
    // spread -1: the lenses sit a pixel closer together
    f.L.x += 1;
    f.R.x -= 1;
    both(f, [](Eye &e) { e.y += -2; e.w = 30; e.h = 18; e.round = 0.42f; e.tilt = -3; });
    f.M.x += 4; f.M.w = 20; f.M.curve = 2.5f; f.M.smirk = 4;
}
static void coolMotion(Frame &f, float t, float p) {
    f.L.shine = (t - 0.42f) / 0.2f;
    f.R.shine = (t - 0.46f) / 0.2f;
    f.dx += 1.4f * wave(t, 1) * p;                   // slow, unbothered side glance
    f.dy -= 1.6f * bump(t, 0.68f, 0.9f) * p;          // smug lift of the chin
    f.M.smirk += 1.2f * bump(t, 0.68f, 0.9f) * p;     // smirk deepens with it
}
static void coolExtras(Drawer &d, float, float p, const Frame &f) {
    float width = 2.4f * p;
    if (width < 0.8f) return;
    float top = f.L.y - f.L.h / 2 + 2;
    float leftEdge = f.L.x - f.L.w / 2;
    float rightEdge = f.R.x + f.R.w / 2;
    Pt bridge[2] = { { f.L.x + f.L.w / 2 - 1.5f, top }, { f.R.x - f.R.w / 2 + 1.5f, top } };
    Pt armL[2] = { { leftEdge + 0.7f, top - 0.7f }, { leftEdge - 4, top - 4 } };
    Pt armR[2] = { { rightEdge - 0.7f, top - 0.7f }, { rightEdge + 4, top - 4 } };
    d.stroke(bridge, 2, width);
    d.stroke(armL, 2, width * 0.8f);
    d.stroke(armR, 2, width * 0.8f);
}

// ---- 15 Relaxed -------------------------------------------------------
// Content closed U eyes, soft wide smile, slow sway.
static void relaxedShape(Face &f) {
    both(f, [](Eye &e) { e.y += 1; e.w = 23; e.open = 0; e.bend = 4; });
    f.M.w = 22; f.M.curve = 4;
}
static void relaxedMotion(Frame &f, float t, float p) {
    float breathe = 0.05f * wave(t, 2) * p;
    f.L.w *= 1 + breathe;
    f.R.w *= 1 + breathe;
    f.dx += 1 * wave(t, 1) * p;
    f.dy += 1 * wave(t, 2, 0.25f) * p;
}

// ---- 16 Sleepy --------------------------------------------------------
// Eyes closed, gentle breathing, Zs drifting up.
static void sleepyShape(Face &f) {
    both(f, [](Eye &e) { e.y += 4; e.w = 24; e.h = 21; e.lid = 0.5f; e.tilt = -4; e.open = 0; e.bend = 1.7f; });
    f.M.w = 0; f.M.curve = 0;
}
static void sleepyMotion(Frame &f, float t, float p) {
    f.dy += 1 * wave(t, 2) * p;
}
static void sleepyExtras(Drawer &d, float t, float p, const Frame &) {
    for (int i = 0; i < 3; i++) {
        float u = cycle(t, 2, i / 3.0f);
        float v = smooth(u / 0.15f) * smooth((1 - u) / 0.2f) * p;
        if (v < 0.5f) continue;
        uint8_t id = u < 0.33f ? SPR_Z_4 : (u < 0.66f ? SPR_Z_5 : SPR_Z_6);
        d.sprite(id, 106 + 12 * u, 24 - 20 * u);
    }
}

// ---- 17 Confused ------------------------------------------------------
// Mismatched eyes, crooked wavy mouth, bobbing question mark.
static void confusedShape(Face &f) {
    f.L.y += -2; f.L.w = 24; f.L.h = 30;
    f.R.y += 3; f.R.w = 25; f.R.h = 20; f.R.tilt = 8; f.R.lid = 0.34f; f.R.slant = -16;
    f.M.x += -2; f.M.w = 16; f.M.th = 2; f.M.curve = 0; f.M.smirk = -3; f.M.wave = 1.2f;
}
static void confusedMotion(Frame &f, float t, float p) {
    float look = 2 * wave(t, 1) * p;
    f.L.x += look;
    f.R.x += look;
    f.M.wavePhase = 2 * PI_F * t;
}
static void confusedExtras(Drawer &d, float t, float p, const Frame &) {
    if (p < 0.4f) return;
    float sway = wave(t, 2);
    d.sprite(SPR_QUESTION, 117 + 1.4f * sway, 6 - fabsf(sway));
}

// ---- 18 Mischievous ---------------------------------------------------
// Sly scheming lids, eyebrow waggle, lopsided cheeky grin.
static void mischievousShape(Face &f) {
    f.L.x += 2; f.L.w = 26; f.L.h = 26; f.L.lid = 0.38f; f.L.slant = 22;
    f.R.x += 2; f.R.w = 26; f.R.h = 28; f.R.lid = 0.12f; f.R.slant = -8;
    f.M.x += 2; f.M.w = 22; f.M.curve = 4.5f; f.M.smirk = 3; f.M.cat = 0.45f;
}
static void mischievousMotion(Frame &f, float t, float p) {
    float drift = 2 * wave(t, 1) * p;
    f.L.x += drift;
    f.R.x += drift;
    float waggle = fabsf(wave(t, 4)) * bump(t, 0.2f, 0.5f) * p;
    f.R.lid += 0.14f * waggle;
    f.R.y -= 1.5f * waggle;
    f.dy -= 0.5f * fabsf(wave(t, 2)) * p;
}

// ---- 19 Music ---------------------------------------------------------
// Eyes closed in the groove, singing mouth on the beat, notes floating up.
static void musicShape(Face &f) {
    both(f, [](Eye &e) { e.y += 1; e.w = 22; e.open = 0; e.bend = 4; });
    f.M.w = 11; f.M.th = 2; f.M.curve = 1; f.M.open = 6; f.M.lift = 0.4f;
}
static void musicMotion(Frame &f, float t, float p) {
    f.dx += 2 * wave(t, 2) * p;
    f.dy -= 1 * fabsf(wave(t, 4)) * p;
    f.M.open += 2 * wave(t, 4) * p;
}
static void musicExtras(Drawer &d, float t, float p, const Frame &) {
    if (p < 0.4f) return;
    static const float STREAMS[2][3] = { { 14, -4, 0 }, { 114, 4, 0.5f } };
    for (const auto &s : STREAMS) {
        for (float k : { 0.0f, 0.5f }) {
            float u = cycle(t, 1, s[2] / 2 + k);
            float v = smooth(u / 0.15f) * smooth((1 - u) / 0.2f);
            if (v > 0.5f) d.sprite(k == 0 ? SPR_NOTE : SPR_NOTES, s[0] + s[1] * u, lerpf(46, 4, u));
        }
    }
}

// ---------------------------------------------------------------------
// The table. Order = the simulator's button numbers.
//   name                glance  thumbT  shape              motion              extras
// ---------------------------------------------------------------------
const Expression EXPRESSIONS[] = {
    { "Smiley",           true,  0.3f,  smileyShape,       nullptr,            nullptr },            //  1
    { "Happy",            true,  0.3f,  happyShape,        happyMotion,        nullptr },            //  2
    { "Laughing",         false, 0.06f, laughingShape,     laughingMotion,     nullptr },            //  3
    { "Funny",            false, 0.12f, funnyShape,        funnyMotion,        funnyExtras },        //  4
    { "Sad",              true,  0.5f,  sadShape,          sadMotion,          sadExtras },          //  5
    { "Angry",            true,  0.3f,  angryShape,        angryMotion,        angryExtras },        //  6
    { "Crying",           false, 0.3f,  cryingShape,       cryingMotion,       cryingExtras },       //  7
    { "Loving",           false, 0.3f,  lovingShape,       lovingMotion,       lovingExtras },       //  8
    { "Embarrassed",      false, 0.3f,  embarrassedShape,  embarrassedMotion,  embarrassedExtras },  //  9
    { "Surprised",        true,  0.3f,  surprisedShape,    surprisedMotion,    surprisedExtras },    // 10
    { "Shocked",          false, 0.3f,  shockedShape,      shockedMotion,      shockedExtras },      // 11
    { "Thinking",         false, 0.42f, thinkingShape,     thinkingMotion,     thinkingExtras },     // 12
    { "Winking",          false, 0.3f,  winkingShape,      winkingMotion,      winkingExtras },      // 13
    { "Cool & confident", false, 0.5f,  coolShape,         coolMotion,         coolExtras },         // 14
    { "Relaxed",          false, 0.3f,  relaxedShape,      relaxedMotion,      nullptr },            // 15
    { "Sleepy",           false, 0.1f,  sleepyShape,       sleepyMotion,       sleepyExtras },       // 16
    { "Confused",         false, 0.3f,  confusedShape,     confusedMotion,     confusedExtras },     // 17
    { "Mischievous",      false, 0.15f, mischievousShape,  mischievousMotion,  nullptr },            // 18
    { "Music",            false, 0.2f,  musicShape,        musicMotion,        musicExtras },        // 19
};

const int EXPRESSION_COUNT = sizeof(EXPRESSIONS) / sizeof(EXPRESSIONS[0]);

}  // namespace face
