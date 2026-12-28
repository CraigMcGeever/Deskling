// face_engine.cpp - drawing and easing for the 128x64 robot face
// ---------------------------------------------------------------------
// Line-for-line port of the OLED Face Simulator's engine.
//
// Eyes:  Otto's eye model (Copyright (c) 2025 txp666, MIT; the licence is in
//        licenses/otto-emoji-LICENSE.txt), drawn live at 128x64.
// Life:  TechTalkies' easing, blinks and glances.
// Mouth: parametric, filled one pixel column at a time.
//
// Everything is float, never double: the ESP32-C3 has no FPU, and
// single-precision soft-float is roughly twice as fast as double.
// ---------------------------------------------------------------------
#include <stdlib.h>
#include "face_engine.h"
#include "expressions.h"
#include "sprites.h"

namespace face {

const Eye EYE_BASE = {
    /* x */ 0, /* y */ EYE_Y, /* w */ 26, /* h */ 26, /* round */ 1, /* tilt */ 0,
    /* open */ 1, /* lid */ 0, /* slant */ 0, /* cheek */ 0, /* heart */ 0,
    /* shine */ -1, /* bend */ 0, /* kink */ 0,
};

const Mouth MOUTH_BASE = {
    /* x */ MOUTH_X, /* y */ MOUTH_Y,
    /* w */ 14, /* th */ 3, /* curve */ 2.5f, /* open */ 0, /* lift */ 0.2f,
    /* smirk */ 0, /* wave */ 0, /* zig */ 0, /* cat */ 0, /* solid */ 0,
    /* tongueOut */ 0, /* tongueX */ 0, /* wavePhase */ 0,
};

static constexpr int MAX_PTS = MAX_POLY;   // largest outline is the 48-point heart

static inline int imax(int a, int b) { return a > b ? a : b; }
static inline int imin(int a, int b) { return a < b ? a : b; }

// ---------------------------------------------------------------------
// Raster primitives
// ---------------------------------------------------------------------
void fillPoly(Canvas &c, const Pt *pts, int n, bool on) {
    if (n < 3) return;
    float minY = pts[0].y, maxY = pts[0].y;
    for (int i = 1; i < n; i++) {
        if (pts[i].y < minY) minY = pts[i].y;
        if (pts[i].y > maxY) maxY = pts[i].y;
    }
    int y0 = imax(0, (int)ceilf(minY - 0.5f));
    int y1 = imin(H - 1, (int)floorf(maxY - 0.5f));

    float xs[MAX_PTS];
    for (int py = y0; py <= y1; py++) {
        float yc = py + 0.5f;
        int count = 0;
        for (int i = 0, j = n - 1; i < n; j = i++) {
            float xa = pts[j].x, ya = pts[j].y;
            float xb = pts[i].x, yb = pts[i].y;
            if (((ya <= yc && yb > yc) || (yb <= yc && ya > yc)) && count < MAX_PTS) {
                xs[count++] = xa + (yc - ya) * (xb - xa) / (yb - ya);
            }
        }
        // Insertion sort: a handful of crossings per row
        for (int i = 1; i < count; i++) {
            float v = xs[i];
            int k = i - 1;
            while (k >= 0 && xs[k] > v) { xs[k + 1] = xs[k]; k--; }
            xs[k + 1] = v;
        }
        for (int k = 0; k + 1 < count; k += 2) {
            int xa = imax(0, (int)ceilf(xs[k] - 0.5f));
            int xb = imin(W - 1, (int)floorf(xs[k + 1] - 0.5f));
            if (xa <= xb) c.span(py, xa, xb, on);
        }
    }
}

void fillDisc(Canvas &c, float cx, float cy, float r, bool on) {
    if (r <= 0) return;
    int y0 = imax(0, (int)ceilf(cy - r - 0.5f));
    int y1 = imin(H - 1, (int)floorf(cy + r - 0.5f));
    for (int py = y0; py <= y1; py++) {
        float dy = py + 0.5f - cy;
        float half = sqrtf(fmaxf(0, r * r - dy * dy));
        int xa = imax(0, (int)ceilf(cx - half - 0.5f));
        int xb = imin(W - 1, (int)floorf(cx + half - 0.5f));
        if (xa <= xb) c.span(py, xa, xb, on);
    }
}

void fillEllipse(Canvas &c, float cx, float cy, float w, float h, bool on) {
    if (w <= 0 || h <= 0) return;
    float rx = w / 2, ry = h / 2;
    int y0 = imax(0, (int)ceilf(cy - ry - 0.5f));
    int y1 = imin(H - 1, (int)floorf(cy + ry - 0.5f));
    for (int py = y0; py <= y1; py++) {
        float k = (py + 0.5f - cy) / ry;
        float half = rx * sqrtf(fmaxf(0, 1 - k * k));
        int xa = imax(0, (int)ceilf(cx - half - 0.5f));
        int xb = imin(W - 1, (int)floorf(cx + half - 0.5f));
        if (xa <= xb) c.span(py, xa, xb, on);
    }
}

int ellipsePts(Pt *out, float cx, float cy, float w, float h, int n) {
    for (int i = 0; i < n; i++) {
        float a = 2 * PI_F * i / n;
        out[i] = { cx + (w / 2) * cosf(a), cy + (h / 2) * sinf(a) };
    }
    return n;
}

// Positive angle turns clockwise on screen (y points down)
void rotatePts(Pt *pts, int n, float cx, float cy, float degrees) {
    if (degrees == 0) return;
    float a = degrees * PI_F / 180;
    float co = cosf(a), si = sinf(a);
    for (int i = 0; i < n; i++) {
        float x = pts[i].x - cx, y = pts[i].y - cy;
        pts[i] = { cx + x * co - y * si, cy + x * si + y * co };
    }
}

// Thick polyline with round joints and ends
void strokePts(Canvas &c, const Pt *pts, int n, float width, bool on) {
    if (width <= 0.4f) return;
    float r = width / 2;
    for (int i = 0; i + 1 < n; i++) {
        float xa = pts[i].x, ya = pts[i].y;
        float xb = pts[i + 1].x, yb = pts[i + 1].y;
        float len = hypotf(xb - xa, yb - ya);
        if (len < 1e-6f) continue;
        float nx = -(yb - ya) / len * r;
        float ny = (xb - xa) / len * r;
        Pt quad[4] = { { xa + nx, ya + ny }, { xb + nx, yb + ny }, { xb - nx, yb - ny }, { xa - nx, ya - ny } };
        fillPoly(c, quad, 4, on);
    }
    for (int i = 0; i < n; i++) fillDisc(c, pts[i].x, pts[i].y, r, on);
}

// Bresenham, 1 px wide, like u8g2.drawLine()
void drawLine(Canvas &c, float fx0, float fy0, float fx1, float fy1, bool on) {
    int x0 = jsRound(fx0), y0 = jsRound(fy0);
    int x1 = jsRound(fx1), y1 = jsRound(fy1);
    int dx = abs(x1 - x0);
    int dy = -abs(y1 - y0);
    int sx = x0 < x1 ? 1 : -1;
    int sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    for (;;) {
        c.setPx(x0, y0, on);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

// ---------------------------------------------------------------------
// Sprites
// ---------------------------------------------------------------------

// Draws the sprite centred on (cx, cy), snapped to whole pixels
void blitSprite(Canvas &c, uint8_t id, float cx, float cy) {
    if (id >= SPRITE_COUNT) return;
    const Sprite &s = SPRITES[id];
    int left = jsRound(cx - s.w / 2.0f);
    int top = jsRound(cy - s.h / 2.0f);
    int bytesPerRow = (s.w + 7) / 8;
    for (int j = 0; j < s.h; j++) {
        const uint8_t *row = s.bits + j * bytesPerRow;
        for (int i = 0; i < s.w; i++) {
            if (row[i >> 3] & (1 << (i & 7))) c.setPx(left + i, top + j, true);
        }
    }
}

uint8_t heartSprite(float size) {
    if (size >= 5.5f) return SPR_HEART_7;
    if (size >= 3.5f) return SPR_HEART_5;
    return SPRITE_COUNT;
}

void Drawer::sprite(uint8_t id, float x, float y) { blitSprite(*c, id, x + ox, y + oy); }
void Drawer::line(float x0, float y0, float x1, float y1) { drawLine(*c, x0 + ox, y0 + oy, x1 + ox, y1 + oy); }
void Drawer::px(float x, float y) { c->setPx(jsRound(x + ox), jsRound(y + oy), true); }

void Drawer::stroke(const Pt *pts, int n, float width) {
    Pt moved[16];
    if (n > 16) n = 16;
    for (int i = 0; i < n; i++) moved[i] = { pts[i].x + ox, pts[i].y + oy };
    strokePts(*c, moved, n, width, true);
}

// ---------------------------------------------------------------------
// Eyes (port of Otto's draw_eye / draw_closed_eye)
// ---------------------------------------------------------------------

// Unit heart outline, -0.5..0.5 on both axes, built once on first use
static const Pt *heartUnit() {
    static Pt unit[HEART_N];
    static bool ready = false;
    if (ready) return unit;

    float minX = 1e9f, maxX = -1e9f, minY = 1e9f, maxY = -1e9f;
    for (int i = 0; i < HEART_N; i++) {
        float t = 2 * PI_F * i / HEART_N;
        float s = sinf(t);
        float x = 16 * s * s * s;
        float y = 13 * cosf(t) - 5 * cosf(2 * t) - 2 * cosf(3 * t) - cosf(4 * t);
        unit[i] = { x, -y };
        minX = fminf(minX, x);  maxX = fmaxf(maxX, x);
        minY = fminf(minY, -y); maxY = fmaxf(maxY, -y);
    }
    for (int i = 0; i < HEART_N; i++) {
        unit[i].x = (unit[i].x - minX) / (maxX - minX) - 0.5f;
        unit[i].y = (unit[i].y - minY) / (maxY - minY) - 0.5f;
    }
    ready = true;
    return unit;
}

// Corner radius is a share of the shorter side: 1 = circle or capsule
int roundedRectPts(Pt *out, float cx, float cy, float w, float h, float round, int steps) {
    float r = clampf(round) * fminf(w, h) / 2;
    float hx = w / 2 - r;
    float hy = h / 2 - r;
    static const int16_t QUAD[4][3] = { { 1, 1, 0 }, { -1, 1, 90 }, { -1, -1, 180 }, { 1, -1, 270 } };
    int n = 0;
    for (int q = 0; q < 4; q++) {
        for (int i = 0; i <= steps; i++) {
            float a = (QUAD[q][2] + 90.0f * i / steps) * PI_F / 180;
            out[n++] = { cx + QUAD[q][0] * hx + r * cosf(a), cy + QUAD[q][1] * hy + r * sinf(a) };
        }
    }
    return n;
}

static bool insideRoundedRect(float x, float y, float w, float h, float r) {
    float ax = fabsf(x), ay = fabsf(y);
    if (ax > w / 2 || ay > h / 2) return false;
    float ex = ax - (w / 2 - r);
    float ey = ay - (h / 2 - r);
    if (ex > 0 && ey > 0) return ex * ex + ey * ey <= r * r;
    return true;
}

// Morph from the rounded eye to a heart, point by point (as Otto does)
int heartPts(Pt *out, float cx, float cy, float w, float h, float amount, float round) {
    const Pt *unit = heartUnit();
    float r = clampf(round) * fminf(w, h) / 2;
    for (int i = 0; i < HEART_N; i++) {
        float t = 2 * PI_F * i / HEART_N;
        float dx = sinf(t) * w;
        float dy = -cosf(t) * h;
        float len = hypotf(dx, dy);
        float ux = dx / len, uy = dy / len;
        float lo = 0, hi = fmaxf(w, h);
        for (int k = 0; k < 14; k++) {
            float mid = (lo + hi) / 2;
            if (insideRoundedRect(ux * mid, uy * mid, w, h, r)) lo = mid; else hi = mid;
        }
        out[i] = { cx + lerpf(ux * lo, unit[i].x * w, amount), cy + lerpf(uy * lo, unit[i].y * h, amount) };
    }
    return HEART_N;
}

static void drawClosedEye(Canvas &c, const Eye &e, int side, float angle) {
    float half = e.w / 2 - STROKE / 2;
    Pt line[13];
    int n;
    if (fabsf(e.kink) > 0.05f) {
        // Chevron with its point towards the nose: > <
        float outer = e.x - side * half;
        line[0] = { outer, e.y - e.kink };
        line[1] = { e.x + side * half, e.y };
        line[2] = { outer, e.y + e.kink };
        n = 3;
    } else {
        // Curve: positive bend is a U, negative an n
        for (int i = 0; i <= 12; i++) {
            float u = i / 6.0f - 1;
            line[i] = { e.x + half * u, e.y + e.bend * (1 - u * u) };
        }
        n = 13;
    }
    rotatePts(line, n, e.x, e.y, angle);
    strokePts(c, line, n, STROKE, true);
}

void drawEye(Canvas &c, const Eye &e, int side) {
    float angle = e.tilt * side;
    if (e.open <= CLOSED_AT) {
        drawClosedEye(c, e, side, angle);
        return;
    }

    float height = lerpf(STROKE, e.h, e.open);
    Pt pts[MAX_PTS];
    int n;

    // 1. The eye itself
    if (e.heart > 0.01f) n = heartPts(pts, e.x, e.y, e.w, height, clampf(e.heart), e.round);
    else n = roundedRectPts(pts, e.x, e.y, e.w, height, e.round);
    rotatePts(pts, n, e.x, e.y, angle);
    fillPoly(c, pts, n, true);

    // 2. Upper lid, cut away
    float lid = e.lid * e.open;
    float slant = e.slant * e.open;
    if (lid > 0.005f || fabsf(slant) > 0.1f) {
        float slope = tanf(slant * PI_F / 180) * side;
        float top = e.y - height / 2;
        float lidY = top + lid * height;
        float reach = e.w * 2;
        Pt cut[4] = {
            { e.x - reach, lidY - slope * reach },
            { e.x + reach, lidY + slope * reach },
            { e.x + reach, top - 2 * reach },
            { e.x - reach, top - 2 * reach },
        };
        rotatePts(cut, 4, e.x, e.y, angle);
        fillPoly(c, cut, 4, false);
    }

    // 3. Cheek pushing up from below, cut away
    float cheek = e.cheek * e.open;
    if (cheek > 0.005f) {
        float cutW = e.w * 1.25f;
        float cutH = height * 1.1f;
        float cutTop = e.y + height / 2 - cheek * height;
        n = ellipsePts(pts, e.x, cutTop + cutH / 2, cutW, cutH);
        rotatePts(pts, n, e.x, e.y, angle);
        fillPoly(c, pts, n, false);
    }

    // 4. Diagonal glint sweeping across sunglasses
    if (e.shine >= 0 && e.shine <= 1) {
        float centre = lerpf(e.x - e.w / 2 - 8, e.x + e.w / 2 + 8, e.shine);
        static const float GLINT[2][2] = { { 0, 2.6f }, { 4, 1.2f } };
        for (int g = 0; g < 2; g++) {
            float x = centre + GLINT[g][0];
            float width = GLINT[g][1];
            float ax = x - 5, ay = e.y + 12, bx = x + 5, by = e.y - 12;
            float len = hypotf(bx - ax, by - ay);
            float nx = -(by - ay) / len * width / 2;
            float ny = (bx - ax) / len * width / 2;
            Pt cut[4] = { { ax + nx, ay + ny }, { bx + nx, by + ny }, { bx - nx, by - ny }, { ax - nx, ay - ny } };
            rotatePts(cut, 4, e.x, e.y, angle);
            fillPoly(c, cut, 4, false);
        }
    }
}

// ---------------------------------------------------------------------
// Mouth: one vertical span per pixel column
// ---------------------------------------------------------------------
static float mouthCentreY(const Mouth &m, float t, float u) {
    float smile = m.curve * (0.5f - t * t);
    float k = 2 * fabsf(t) - 1;
    float catShape = m.curve * (0.5f - k * k);
    float c = m.y + lerpf(smile, catShape, clampf(m.cat));
    c -= m.smirk * 0.5f * t;
    if (m.wave != 0) c += m.wave * sinf(2 * PI_F * 1.25f * t + m.wavePhase);
    if (m.zig != 0) c += m.zig * tri(u / 8);
    return c;
}

void drawMouth(Canvas &c, const Mouth &m) {
    float a = m.w / 2;
    if (a < 1) return;
    float h2 = m.th / 2;
    float inner = fmaxf(0.5f, a - h2);

    float lipBottom[W];      // lowest edge of the mouth in each column, for the tongue
    bool hasLip[W] = {};

    int x0 = imax(0, (int)floorf(m.x - a));
    int x1 = imin(W - 1, (int)ceilf(m.x + a));
    for (int px = x0; px <= x1; px++) {
        float u = px + 0.5f - m.x;
        if (fabsf(u) > a) continue;
        float t = clampf(u / a, -1, 1);
        float cy = mouthCentreY(m, t, u);

        // Round the ends of the lip line
        float e = fabsf(u) - inner;
        float half = e > 0 ? sqrtf(fmaxf(0, h2 * h2 - e * e)) : h2;
        if (half <= 0.05f) continue;

        float open = fmaxf(0, m.open) * sqrtf(fmaxf(0, 1 - t * t));
        float top = cy - half - open * m.lift;
        float bot = cy + half + open * (1 - m.lift);
        float inTop = top + m.th;
        float inBot = bot - m.th;
        // Keep the side walls as thick as the lips, so round mouths never break open
        bool hollow = m.solid < 0.5f && inBot - inTop > 0.6f && fabsf(u) < a - m.th * 0.9f;

        int pyEnd = imin(H - 1, (int)ceilf(bot));
        for (int py = imax(0, (int)floorf(top)); py <= pyEnd; py++) {
            float yc = py + 0.5f;
            if (yc < top || yc > bot) continue;
            if (hollow && yc > inTop && yc < inBot) continue;
            c.setPx(px, py, true);
        }
        lipBottom[px] = bot;
        hasLip[px] = true;
    }

    // Tongue poking out below the lower lip
    if (m.tongueOut > 0.05f) {
        float tx = m.x + m.tongueX;
        int col = (int)floorf(tx);
        if (col >= 0 && col < W && hasLip[col]) {
            float r = 2 + 1.2f * m.tongueOut;       // half width
            float len = 2 + 5.5f * m.tongueOut;     // how far it pokes out
            float top = lipBottom[col] - 1;
            float tipY = top + len;
            Pt body[4] = { { tx - r, top }, { tx + r, top }, { tx + r, tipY - r }, { tx - r, tipY - r } };
            fillPoly(c, body, 4, true);
            fillDisc(c, tx, tipY - r, r, true);
        }
    }
}

// ---------------------------------------------------------------------
// Targets, easing, motion and rendering
// ---------------------------------------------------------------------
Face targetsFor(const Expression &ex) {
    Face f;
    f.L = EYE_BASE;
    f.L.x = LEFT_X;
    f.R = EYE_BASE;
    f.R.x = RIGHT_X;
    f.M = MOUTH_BASE;
    if (ex.shape) ex.shape(f);
    return f;
}

// Move the current shape a fraction of the way to its target, like the
// TechTalkies sketch's update(). Closed eyes shut before they bend, and
// straighten before they open, so shapes never flip mid-morph.
void easeState(Face &state, const Face &targets, float easing, bool blinking) {
    Eye *cur[2] = { &state.L, &state.R };
    const Eye *goal[2] = { &targets.L, &targets.R };
    float openRate = fmaxf(easing, 0.5f);

    for (int s = 0; s < 2; s++) {
        Eye &c = *cur[s];
        Eye t = *goal[s];
        if (blinking && t.open > 0) t.open = 0;
        if (t.open > 0 && fabsf(c.bend) + fabsf(c.kink) > 0.4f) t.open = 0;
        if (c.open > 0.15f) { t.bend = 0; t.kink = 0; }

#define EASE(k) c.k += (t.k - c.k) * easing
        EASE(x); EASE(y); EASE(w); EASE(h); EASE(round); EASE(tilt);
        EASE(lid); EASE(slant); EASE(cheek); EASE(heart); EASE(bend); EASE(kink);
#undef EASE
        c.open += (t.open - c.open) * openRate;
        c.shine = t.shine;
    }

    Mouth &m = state.M;
    const Mouth &t = targets.M;
#define EASE(k) m.k += (t.k - m.k) * easing
    EASE(x); EASE(y); EASE(w); EASE(th); EASE(curve); EASE(open); EASE(lift);
    EASE(smirk); EASE(wave); EASE(zig); EASE(cat); EASE(solid); EASE(tongueOut); EASE(tongueX);
#undef EASE
}

Frame composeFrame(const Face &state, const Expression &ex, float t, float p) {
    Frame f;
    f.L = state.L;
    f.R = state.R;
    f.M = state.M;
    f.dx = 0;
    f.dy = 0;
    if (ex.motion) ex.motion(f, t, p);
    return f;
}

static uint8_t layerBuf[BUF_BYTES];

void renderFace(Canvas &out, const Frame &f, const Expression &ex, float t, float p, bool showMouth) {
    out.clear();

    // Each eye gets its own layer so its lid cuts never bite the other eye
    Canvas layer(layerBuf);
    const Eye *eyes[2] = { &f.L, &f.R };
    for (int s = 0; s < 2; s++) {
        Eye e = *eyes[s];
        e.x += f.dx;
        e.y += f.dy;
        layer.clear();
        drawEye(layer, e, s == 0 ? 1 : -1);
        out.orFrom(layer);
    }

    if (showMouth) {
        Mouth m = f.M;
        m.x += f.dx;
        m.y += f.dy;
        drawMouth(out, m);
    }

    // The drawer adds the whole-face offset, so extras get unshifted shapes
    if (ex.extras) {
        Drawer d = { &out, f.dx, f.dy };
        ex.extras(d, t, p, f);
    }
}

void renderPreview(Canvas &out, const Expression &ex, bool showMouth) {
    renderPreviewAt(out, ex, ex.thumbT, showMouth);
}

void renderPreviewAt(Canvas &out, const Expression &ex, float t, bool showMouth) {
    Face state = targetsFor(ex);
    Frame f = composeFrame(state, ex, t, 1);
    renderFace(out, f, ex, t, 1, showMouth);
}

}  // namespace face
