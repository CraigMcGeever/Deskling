// games.cpp - the three minigames (switch 3 down)
// ---------------------------------------------------------------------
// Ported line for line from the OLED Face Simulator's MINIGAMES section.
// The comments name the simulator function each part comes from.
// ---------------------------------------------------------------------
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <initializer_list>
#include "games.h"
#include "assets.h"
#include "text.h"

namespace game {

using namespace face;
using art::SND_NONE;

const char *const TITLES[GAME_COUNT] = { "FLIGHT", "STACK", "ROBO RUN" };
const char *const MODE_NAMES[] = { "menu", "ready", "playing", "paused", "over" };
static const char *const READY_TEXT[GAME_COUNT] = { "TAP TO FLY", "TAP TO START", "TAP TO JUMP" };

// =====================================================================
// The simulator's maths, in double like the browser
// =====================================================================
static inline double clampd(double v, double lo = 0, double hi = 1) { return v < lo ? lo : (v > hi ? hi : v); }
static inline double lerpd(double a, double b, double k) { return a + (b - a) * k; }
static inline double smoothd(double v) { v = clampd(v); return v * v * (3 - 2 * v); }
static inline int jsRoundD(double v) { return (int)floor(v + 0.5); }      // Math.round
static inline int ifloor(double v) { return (int)floor(v); }

static double easeOutBackD(double v) {
    v = clampd(v);
    const double c = 1.7;
    double d = v - 1;
    return 1 + (c + 1) * d * d * d + c * d * d;
}

// makeRng (mulberry32)
double Rng::next() {
    a = a + 0x6D2B79F5u;
    uint32_t t = a;
    t = (t ^ (t >> 15)) * (t | 1u);
    t ^= t + (t ^ (t >> 7)) * (t | 61u);
    return (double)(t ^ (t >> 14)) / 4294967296.0;
}

Rng makeRng(uint32_t seed) { return Rng{ seed }; }

static void push(State &s, uint8_t id) { s.sfx = id; }

// =====================================================================
// Drawing helpers for the games (gRect, gFrame, gArt, gText, gPanel, gCloud)
// =====================================================================
static void gRect(Canvas &c, double fx, double fy, int w, int h, bool on = true) {
    int x = jsRoundD(fx), y = jsRoundD(fy);
    for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) c.setPx(x + i, y + j, on);
}

static void gFrame(Canvas &c, double fx, double fy, int w, int h, bool on = true) {
    int x = jsRoundD(fx), y = jsRoundD(fy);
    for (int i = 0; i < w; i++) { c.setPx(x + i, y, on); c.setPx(x + i, y + h - 1, on); }
    for (int j = 0; j < h; j++) { c.setPx(x, y + j, on); c.setPx(x + w - 1, y + j, on); }
}

static void gArt(Canvas &c, const char *const *rows, int h, double fleft, double ftop, bool flipY = false) {
    int left = jsRoundD(fleft), top = jsRoundD(ftop);
    for (int j = 0; j < h; j++) {
        const char *row = rows[flipY ? h - 1 - j : j];
        for (int i = 0; row[i]; i++) if (row[i] == '#') c.setPx(left + i, top + j, true);
    }
}

// drawText with the left edge worked out in double, as the browser does
static void dText(Canvas &c, const char *text, double cx, int top, int scale) {
    drawTextAt(c, text, (float)jsRoundD(cx - textWidth(text, scale) / 2.0), top, scale);
}

// Text in white with a 1-pixel black halo, so it reads over anything
static uint8_t tmpBuf[BUF_BYTES];

static void gText(Canvas &c, const char *text, double cx, int top, int scale = 1) {
    int left = jsRoundD(cx - textWidth(text, scale) / 2.0);
    Canvas tmp(tmpBuf);
    tmp.clear();
    drawTextAt(tmp, text, (float)left, top, scale);
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
        if (!tmp.getPx(x, y)) continue;
        for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) c.setPx(x + dx, y + dy, false);
    }
    c.orFrom(tmp);
}

static void gPanel(Canvas &c, int x, int y, int w, int h) {
    gRect(c, x, y, w, h, false);
    gFrame(c, x, y, w, h, true);
    gFrame(c, x + 2, y + 2, w - 4, h - 4, true);
}

static const char *const CLOUD_ART[] = { "...###....", ".##...##..", "#.......##", "#.........#", ".#########." };
static void gCloud(Canvas &c, double x, double y) { gArt(c, CLOUD_ART, 5, x, y); }

static void invert(Canvas &c) {
    uint8_t *b = c.data();
    for (int i = 0; i < BUF_BYTES; i++) b[i] ^= 0xFF;
}

// =====================================================================
// 1. FLIGHT: tap to flap through the gaps between brick towers.
// =====================================================================
static const char *const FLY_UP[]   = { "...###...", "#..###..#", ".#.###.#.", "..#####..", "....#....", "....#....", "...#.#...", "..#...#.." };
static const char *const FLY_MID[]  = { "...###...", "...###...", "...###...", "#########", "....#....", "....#....", "...#.#...", "..#...#.." };
static const char *const FLY_DOWN[] = { "...###...", "...###...", "...###...", "..#####..", ".#..#..#.", "#...#...#", "...#.#...", "..#...#.." };

namespace flight {
constexpr double GROUND = 58, X = 30, SPACING = 58, G = 270, FLAP = -80, MAXFALL = 125;
constexpr int TW = 12;

static double speed(const State &s) { return 32 + (s.score < 40 ? s.score : 40) * 0.4; }
static double gap(const State &) { return 27; }     // fixed: a flap rises ~12 px and the flyer is 8 px tall

static void create(State &s) {
    s.y = 26;
    s.vy = 0;
    s.flapT = 1;
    s.scroll = 0;
    s.flash = 0;
    s.towerCount = 0;
    static const double CLOUDS[3][2] = { { 20, 8 }, { 84, 16 }, { 140, 6 } };
    memcpy(s.clouds, CLOUDS, sizeof(CLOUDS));
    s.cloudCount = 3;
}

static void press(State &s) {
    if (s.dead) return;
    s.started = true;
    s.vy = FLAP;
    s.flapT = 0;
    push(s, art::SND_G_FLAP);
}

static void spawn(State &s) {
    double g = gap(s);
    const Tower *last = s.towerCount ? &s.towers[s.towerCount - 1] : nullptr;
    double lo = g / 2 + 5, hi = GROUND - g / 2 - 5;
    double c = lo + s.rng.next() * (hi - lo);
    double swing = fmin(24, 12 + s.score * 0.4);   // towers vary more as you score
    if (last) c = clampd(c, last->c - swing, last->c + swing);
    s.towers[s.towerCount++] = { last ? last->x + SPACING : 132, c, g, false };
}

static bool hit(const State &s) {
    double top = s.y - 3, bot = s.y + 4, l = X - 3, r = X + 3;
    if (bot >= GROUND) return true;
    for (int i = 0; i < s.towerCount; i++) {
        const Tower &t = s.towers[i];
        if (r < t.x || l > t.x + TW - 1) continue;
        if (top < t.c - t.gap / 2 || bot > t.c + t.gap / 2) return true;
    }
    return false;
}

static void step(State &s, double dt) {
    s.t += dt;
    s.flapT += dt;
    s.flash = fmax(0, s.flash - dt);
    double sp = s.dead ? 0 : speed(s);
    s.scroll += sp * dt;
    for (int i = 0; i < s.cloudCount; i++) {
        s.clouds[i][0] -= sp * 0.3 * dt;
        if (s.clouds[i][0] < -12) s.clouds[i][0] += 150;
    }
    if (!s.started) {
        s.y = 26 + sin(s.t * 4) * 2.5;
        return;
    }
    if (s.dead) {
        if (s.y < GROUND - 4) {
            s.vy = fmin(s.vy + G * dt, 160);
            s.y = fmin(GROUND - 4, s.y + s.vy * dt);
        } else {
            s.deadT += dt;
            if (s.deadT > 0.6) s.over = true;
        }
        return;
    }
    s.vy = fmin(s.vy + G * dt, MAXFALL);
    s.y += s.vy * dt;
    if (s.y < 3) { s.y = 3; s.vy = 0; }
    for (int i = 0; i < s.towerCount; i++) s.towers[i].x -= sp * dt;
    int kept = 0;
    for (int i = 0; i < s.towerCount; i++) if (s.towers[i].x > -TW - 4) s.towers[kept++] = s.towers[i];
    s.towerCount = kept;
    // At most four towers fit on screen; the array holds eight
    while ((!s.towerCount || s.towers[s.towerCount - 1].x < 132 - SPACING) && s.towerCount < MAX_TOWERS) spawn(s);
    for (int i = 0; i < s.towerCount; i++) {
        Tower &t = s.towers[i];
        if (!t.passed && t.x + TW < X - 3) {
            t.passed = true;
            s.score++;
            push(s, art::SND_G_POINT);
        }
    }
    if (hit(s)) {
        s.dead = true;
        s.vy = -50;
        s.flash = 0.12;
        push(s, art::SND_G_CRASH);
    }
}

static int floorDiv4(int v) { return v >= 0 ? v / 4 : -((-v + 3) / 4); }

// A brick tower from y0 to y1, with a castle top facing the gap
static void tower(Canvas &c, int x, int y0, int y1, bool capAtTop) {
    if (y1 < y0) return;
    for (int y = y0; y <= y1; y++) { c.setPx(x, y); c.setPx(x + TW - 1, y); }
    int ref = capAtTop ? y0 : y1;
    for (int y = y0; y <= y1; y++) {
        int row = floorDiv4(y - ref);
        if ((y - ref) % 4 == 0) {
            for (int i = 0; i < TW; i++) c.setPx(x + i, y);
        } else {
            int off = (abs(row) % 2) ? 3 : 6;
            c.setPx(x + off, y);
            if (off == 3) c.setPx(x + 9, y);
        }
    }
    // battlements: a solid band with merlons on the gap side
    int capY = capAtTop ? y0 : y1 - 3;
    gRect(c, x - 2, capY, TW + 4, 4, true);
    int mY = capAtTop ? y0 - 2 : y1 + 1;
    for (int m = 0; m < 4; m++) gRect(c, x - 2 + m * 4 + (m == 3 ? -1 : 0), mY, 3, 2, true);
}

static void draw(Canvas &c, State &s) {
    for (int i = 0; i < s.cloudCount; i++) gCloud(c, s.clouds[i][0], s.clouds[i][1]);
    for (int i = 0; i < s.towerCount; i++) {
        const Tower &t = s.towers[i];
        int x = jsRoundD(t.x);
        int gTop = jsRoundD(t.c - t.gap / 2), gBot = jsRoundD(t.c + t.gap / 2);
        tower(c, x, 0, gTop - 3, false);                 // hanging tower, castle at its bottom
        tower(c, x, gBot + 3, (int)GROUND - 1, true);
    }
    // ground with scrolling hatching
    for (int x = 0; x < W; x++) c.setPx(x, (int)GROUND);
    int scroll = ifloor(s.scroll);
    for (int y = (int)GROUND + 2; y < H; y++)
        for (int x = 0; x < W; x++) if ((x + scroll + (y - (int)GROUND)) % 6 == 0) c.setPx(x, y);
    // the flyer
    const char *const *frame = s.dead ? FLY_DOWN : s.flapT < 0.08 ? FLY_UP : s.flapT < 0.16 ? FLY_MID : FLY_DOWN;
    gArt(c, frame, 8, X - 4, jsRoundD(s.y) - 4, s.dead);
    if (s.started) {
        char text[12];
        snprintf(text, sizeof(text), "%d", s.score);
        gText(c, text, 64, 3, 2);
    }
    if (s.flash > 0) invert(c);
}

static bool autopilot(State &s) {
    if (s.dead) return false;
    const Tower *next = nullptr;
    for (int i = 0; i < s.towerCount; i++) {
        if (s.towers[i].x + TW > X - 4) { next = &s.towers[i]; break; }
    }
    double target = next ? next->c + 3 : 30;
    return s.y > target && s.vy > -10;
}
}  // namespace flight

// =====================================================================
// 2. STACK: a block slides across; tap to drop it on the tower.
// =====================================================================
namespace stack {
constexpr int BH = 6, BASE = 63, START_W = 44;

static void newMover(State &s) {
    const Block &top = s.blocks[s.blockCount - 1];
    bool fromLeft = s.blockCount % 2 == 1;
    s.hasMover = true;
    s.moverX = fromLeft ? -top.w + 6 : W - 6;
    s.moverW = top.w;
    s.moverDir = fromLeft ? 1 : -1;
}

static void create(State &s) {
    s.blocks[0] = { (int16_t)(64 - 22), (int16_t)START_W };
    s.blockCount = 1;
    s.cam = 0;
    s.fallingCount = 0;
    s.ringCount = 0;
    s.streak = 0;
    s.perfectT = 0;
    s.zoom = 0;
    s.aim = 0;
    newMover(s);
}

static double speed(const State &s) { return fmin(95, 40 + s.blockCount * 2.2); }
static double topY(const State &s, int i) { return BASE - (i + 1) * BH + s.cam; }   // screen y of block i

static void addPiece(State &s, Piece p) {
    if (s.fallingCount == MAX_PIECES) {               // the oldest is long gone off screen
        memmove(s.falling, s.falling + 1, sizeof(Piece) * (MAX_PIECES - 1));
        s.fallingCount--;
    }
    s.falling[s.fallingCount++] = p;
}

static void press(State &s) {
    if (s.dead) return;
    s.started = true;
    const Block top = s.blocks[s.blockCount - 1];
    int mx = jsRoundD(s.moverX);
    int l = mx > top.x ? mx : top.x;
    int r = mx + s.moverW < top.x + top.w ? mx + s.moverW : top.x + top.w;
    int level = s.blockCount;
    double y = topY(s, level);
    if (r - l <= 0 || s.blockCount == MAX_BLOCKS) {    // missed completely (or the tower is full)
        addPiece(s, { (double)mx, y, s.moverW, 0, s.moverDir * 20.0 });
        s.dead = true;
        s.hasMover = false;
        push(s, art::SND_G_CRASH);
        return;
    }
    if (abs(mx - top.x) <= 1) {                         // perfect
        s.streak++;
        int nx = top.x, nw = top.w;
        if (s.streak >= 3 && nw < START_W) {
            nw = nw + 4 < START_W ? nw + 4 : START_W;
            nx -= 2;
        }
        s.blocks[s.blockCount++] = { (int16_t)nx, (int16_t)nw };
        if (s.ringCount == MAX_RINGS) {
            memmove(s.rings, s.rings + 1, sizeof(Ring) * (MAX_RINGS - 1));
            s.ringCount--;
        }
        s.rings[s.ringCount++] = { nx, y, nw, 0 };
        s.perfectT = 0.7;
        push(s, art::SND_G_PERFECT);
    } else {
        s.streak = 0;
        s.blocks[s.blockCount++] = { (int16_t)l, (int16_t)(r - l) };
        if (mx < l) addPiece(s, { (double)mx, y, l - mx, 0, -15 });
        if (mx + s.moverW > r) addPiece(s, { (double)r, y, mx + s.moverW - r, 0, 15 });
        push(s, art::SND_G_DROP);
    }
    s.score = s.blockCount - 1;
    newMover(s);
}

static void step(State &s, double dt) {
    s.t += dt;
    s.perfectT = fmax(0, s.perfectT - dt);
    double target = fmax(0, (s.blockCount - 6) * BH);
    if (!s.dead) s.cam += (target - s.cam) * fmin(1, dt * 8);
    for (int i = 0; i < s.fallingCount; i++) {
        Piece &p = s.falling[i];
        p.vy += 300 * dt;
        p.y += p.vy * dt;
        p.x += p.vx * dt;
    }
    int kept = 0;
    for (int i = 0; i < s.fallingCount; i++) if (s.falling[i].y < H + 10) s.falling[kept++] = s.falling[i];
    s.fallingCount = kept;
    for (int i = 0; i < s.ringCount; i++) s.rings[i].t += dt;
    kept = 0;
    for (int i = 0; i < s.ringCount; i++) if (s.rings[i].t < 0.35) s.rings[kept++] = s.rings[i];
    s.ringCount = kept;
    if (s.hasMover && s.started) {
        double sp = speed(s);
        s.moverX += s.moverDir * sp * dt;
        double lo = -s.moverW + 6, hi = W - 6;
        if (s.moverX > hi) { s.moverX = hi; s.moverDir = -1; }
        if (s.moverX < lo) { s.moverX = lo; s.moverDir = 1; }
    }
    if (s.dead) {
        s.deadT += dt;
        if (s.deadT > 0.5) s.zoom = fmin(1, s.zoom + dt / 1.2);
        if (s.deadT > 2.4) s.over = true;
    }
}

// Fill pattern per layer so neighbouring blocks read apart on a 1-bit screen
static void block(Canvas &c, double fx, double fy, int w, int h, int i) {
    int x = jsRoundD(fx), y = jsRoundD(fy);
    if (h < 3) { gRect(c, x, y, w, h > 1 ? h : 1, true); return; }
    gFrame(c, x, y, w, h, true);
    int p = i % 4;
    for (int j = 1; j < h - 1; j++) for (int k = 1; k < w - 1; k++) {
        int X = x + k, Y = y + j;
        if (p == 0 || (p == 1 && (X + Y) % 2 == 0) || (p == 2 && j == h / 2) || (p == 3 && X % 3 == 0)) c.setPx(X, Y);
    }
}

static void draw(Canvas &c, State &s) {
    int n = s.blockCount;
    // zoom out after a game ends, so you see the whole tower
    double full = n * BH;
    double k = lerpd(1, fmin(1, 56 / full), smoothd(s.zoom));
    double cam = lerpd(s.cam, 0, smoothd(s.zoom));
    for (int i = 0; i < n; i++) {
        const Block &b = s.blocks[i];
        int h = jsRoundD(BH * k);
        if (h < 1) h = 1;
        int y = jsRoundD(BASE - (i + 1) * BH * k + cam * (k < 1 ? 0 : 1));
        if (y > H || y + h < 0) continue;
        int w = jsRoundD(b.w * k);
        block(c, 64 + (b.x - 64) * k, y, w > 1 ? w : 1, h, i);
    }
    if (cam < 2 && k == 1) for (int x = 0; x < W; x++) c.setPx(x, BASE);
    if (s.hasMover) block(c, s.moverX, topY(s, n), s.moverW, BH, n);
    for (int i = 0; i < s.fallingCount; i++) {
        const Piece &p = s.falling[i];
        block(c, p.x, p.y, p.w, BH, 0);
    }
    for (int i = 0; i < s.ringCount; i++) {
        const Ring &r = s.rings[i];
        int g = jsRoundD(1 + r.t * 14);
        if (ifloor(r.t * 30) % 2 == 0) gFrame(c, r.x - g, r.y - g, r.w + 2 * g, BH + 2 * g, true);
    }
    if (s.zoom == 0) {
        char text[24];
        snprintf(text, sizeof(text), "%d", s.score);
        gText(c, text, 64, 3, 2);
        if (s.perfectT > 0) {
            if (s.streak >= 2) snprintf(text, sizeof(text), "PERFECT X%d", s.streak);
            else snprintf(text, sizeof(text), "PERFECT");
            gText(c, text, 64, 19, 1);
        }
    }
}

static bool autopilot(State &s) {
    if (!s.hasMover) return false;
    const Block &top = s.blocks[s.blockCount - 1];
    if (!s.aim) s.aim = s.rng.next() < 0.75 ? 0 : (s.rng.next() < 0.5 ? -4 : 4);
    bool hitIt = abs(jsRoundD(s.moverX) - (top.x + (int)s.aim)) <= 1;
    if (hitIt) s.aim = 0;
    return hitIt;
}
}  // namespace stack

// =====================================================================
// 3. ROBO RUN: tap to jump the crates and cones; stay down under drones.
// =====================================================================
namespace run {
constexpr double GROUND = 54, X = 14, G = 520, JUMP = -170;

static void create(State &s) {
    s.y = 0;
    s.vy = 0;
    s.onGround = true;
    s.dist = 0;
    s.obsCount = 0;
    s.nextGap = 60;
    static const double CLOUDS[2][2] = { { 30, 10 }, { 100, 4 } };
    memcpy(s.clouds, CLOUDS, sizeof(CLOUDS));
    s.cloudCount = 2;
    s.hills = 0;
    s.milestoneT = 0;
    s.blinkT = 2;
    s.shake = 0;
}

static double speed(const State &s) { return fmin(135, 66 + s.score * 0.06); }

static void press(State &s) {
    if (s.dead) return;
    s.started = true;
    if (s.onGround) {
        s.vy = JUMP;
        s.onGround = false;
        push(s, art::SND_G_JUMP);
    }
}

static void spawn(State &s) {
    double r = s.rng.next();
    double x = W + 4;
    Obstacle o;
    if (s.score > 150 && r < 0.22) o = { OB_DRONE, x, GROUND - 21, 11, 5 };
    else if (r < 0.5) o = { OB_CRATE, x, GROUND - 8, 8, 8 };
    else if (r < 0.7 && s.score > 100) o = { OB_CRATE2, x, GROUND - 8, 16, 8 };
    else if (r < 0.85 && s.score > 60) o = { OB_TALL, x, GROUND - 13, 8, 13 };
    else o = { OB_CONE, x, GROUND - 9, 7, 9 };
    if (s.obsCount < MAX_OBS) s.obs[s.obsCount++] = o;
    double sp = speed(s);
    s.nextGap = sp * (0.75 + s.rng.next() * 0.9) + 20;   // always room to land and jump again
}

static void step(State &s, double dt) {
    s.t += dt;
    s.shake = fmax(0, s.shake - dt);
    s.milestoneT = fmax(0, s.milestoneT - dt);
    s.blinkT -= dt;
    if (s.blinkT < -0.12) s.blinkT = 1.5 + s.rng.next() * 3;
    if (s.dead) {
        s.deadT += dt;
        if (s.deadT > 0.8) s.over = true;
        return;
    }
    if (!s.started) return;
    double sp = speed(s);
    s.dist += sp * dt;
    int before = s.score / 100;
    s.score = ifloor(s.dist / 6);
    if (s.score / 100 > before) {
        s.milestoneT = 0.8;
        push(s, art::SND_G_POINT);
    }
    s.hills += sp * 0.25 * dt;
    for (int i = 0; i < s.cloudCount; i++) {
        s.clouds[i][0] -= sp * 0.15 * dt;
        if (s.clouds[i][0] < -12) s.clouds[i][0] += 150;
    }
    if (!s.onGround) {
        s.vy += G * dt;
        s.y += s.vy * dt;
        if (s.y >= 0) { s.y = 0; s.vy = 0; s.onGround = true; }
    }
    for (int i = 0; i < s.obsCount; i++) s.obs[i].x -= sp * dt;
    int kept = 0;
    for (int i = 0; i < s.obsCount; i++) if (s.obs[i].x + s.obs[i].w > -2) s.obs[kept++] = s.obs[i];
    s.obsCount = kept;
    s.nextGap -= sp * dt;
    if (s.nextGap <= 0) spawn(s);
    // heroBox
    double top = GROUND - 10 + s.y;
    double hl = X + 1, hr = X + 9, ht = top + 1, hb = top + 9;
    for (int i = 0; i < s.obsCount; i++) {
        const Obstacle &o = s.obs[i];
        double ol = o.x + 1, orr = o.x + o.w - 2, ot = o.y + (o.type == OB_CONE ? 3 : 1), ob = o.y + o.h - 1;
        if (hr >= ol && hl <= orr && hb >= ot && ht <= ob) {
            s.dead = true;
            s.shake = 0.25;
            push(s, art::SND_G_CRASH);
            return;
        }
    }
}

static void robot(Canvas &c, int x, int y, const State &s) {
    // head: a little screen with two eyes, like the device's own face
    gFrame(c, x, y, 11, 7, true);
    c.setPx(x, y, false); c.setPx(x + 10, y, false); c.setPx(x, y + 6, false); c.setPx(x + 10, y + 6, false);
    if (s.dead) {
        for (int ex : { x + 2, x + 6 }) {
            c.setPx(ex, y + 2); c.setPx(ex + 2, y + 2); c.setPx(ex + 1, y + 3); c.setPx(ex, y + 4); c.setPx(ex + 2, y + 4);
        }
    } else if (s.blinkT < 0) {
        for (int ex : { x + 2, x + 6 }) { c.setPx(ex, y + 3); c.setPx(ex + 1, y + 3); c.setPx(ex + 2, y + 3); }
    } else {
        int look = s.onGround ? 0 : -1;
        for (int ex : { x + 3, x + 6 }) gRect(c, ex, y + 2 + look, 2, 3, true);
    }
    c.setPx(x + 5, y + 7);                                  // neck
    // treads, rolling
    gFrame(c, x, y + 8, 11, 3, true);
    int roll = s.dead ? 0 : ifloor(s.t * 14) % 2;
    for (int i = 1 + roll; i < 10; i += 2) c.setPx(x + i, y + 9);
}

static void obstacle(Canvas &c, const Obstacle &o, double ox) {
    int x = jsRoundD(ox), y = jsRoundD(o.y);
    if (o.type == OB_CRATE || o.type == OB_CRATE2 || o.type == OB_TALL) {
        int n = o.type == OB_CRATE2 ? 2 : 1;
        for (int k = 0; k < n; k++) {
            int cx = x + k * 8;
            gFrame(c, cx, y, 8, o.h, true);
            drawLine(c, cx, y, cx + 7, y + o.h - 1);
            drawLine(c, cx + 7, y, cx, y + o.h - 1);
        }
    } else if (o.type == OB_CONE) {
        Pt tri[3] = { { x + 3.5f, (float)y }, { x + 7.0f, y + 9.0f }, { (float)x, y + 9.0f } };
        fillPoly(c, tri, 3);
        for (int i = x + 1; i < x + 6; i++) c.setPx(i, y + 5, false);
    } else {                                                // drone: body, two propellers
        gRect(c, x + 2, y + 2, 7, 3, true);
        c.setPx(x + 5, y + 3, false);
        int spin = ifloor(ox / 2) % 2;
        for (int px : { x, x + 8 }) {
            gRect(c, px + (spin ? 0 : 1), y, spin ? 3 : 1, 1, true);
            c.setPx(px + 1, y + 1);
        }
    }
}

static void draw(Canvas &c, State &s) {
    int sx = s.shake > 0 ? jsRoundD(sin(s.t * 90) * 2) : 0;
    for (int i = 0; i < s.cloudCount; i++) gCloud(c, s.clouds[i][0] + sx, s.clouds[i][1]);
    // distant hills (slow parallax)
    for (int x = 0; x < W; x++) {
        double hx = x + s.hills;
        int hh = jsRoundD(6 + 4 * sin(hx / 17) + 2 * sin(hx / 7.3));
        if (x % 2 == 0) c.setPx(x + sx, (int)GROUND - 14 - hh);
    }
    // ground with pebbles
    for (int x = 0; x < W; x++) c.setPx(x + sx, (int)GROUND);
    int64_t off = (int64_t)floor(s.dist);
    for (int x = 0; x < W; x++) {
        int64_t gx = x + off;
        if ((gx * 7919) % 23 == 0) c.setPx(x + sx, (int)GROUND + 3);
        if ((gx * 104729) % 31 == 0) { c.setPx(x + sx, (int)GROUND + 6); c.setPx(x + 1 + sx, (int)GROUND + 6); }
    }
    for (int i = 0; i < s.obsCount; i++) obstacle(c, s.obs[i], s.obs[i].x + sx);
    robot(c, (int)X + sx, jsRoundD(GROUND - 11 + s.y), s);
    if (s.started && (s.milestoneT == 0 || ifloor(s.milestoneT * 8) % 2 == 0)) {
        char text[16];
        snprintf(text, sizeof(text), "%05d", s.score);
        gText(c, text, W - 2 - textWidth(text, 1) / 2.0, 2, 1);
    }
    // night: every 700 points the world flips for a while
    if (s.score >= 700 && (s.score / 700) % 2 == 1 && s.score % 700 < 400) invert(c);
}

static bool autopilot(State &s) {
    if (!s.onGround || s.dead) return false;
    double sp = speed(s);
    const Obstacle *ahead = nullptr;
    for (int i = 0; i < s.obsCount; i++) {
        if (s.obs[i].x + s.obs[i].w > X) { ahead = &s.obs[i]; break; }
    }
    if (!ahead || ahead->type == OB_DRONE) return false;
    double d = ahead->x - (X + 10);
    return d < sp * 0.1 + 3 && d > 0;
}
}  // namespace run

// =====================================================================
// Per-game dispatch (the simulator's GAMES[i].create / press / ...)
// =====================================================================
void create(State &s, uint8_t id, Rng rng) {
    memset(&s, 0, sizeof(s));
    s.id = id;
    s.rng = rng;
    s.sfx = SND_NONE;
    if (id == G_FLIGHT) flight::create(s);
    else if (id == G_STACK) stack::create(s);
    else run::create(s);
}

void press(State &s) {
    if (s.id == G_FLIGHT) flight::press(s);
    else if (s.id == G_STACK) stack::press(s);
    else run::press(s);
}

void step(State &s, double dt) {
    if (s.id == G_FLIGHT) flight::step(s, dt);
    else if (s.id == G_STACK) stack::step(s, dt);
    else run::step(s, dt);
}

void draw(Canvas &c, State &s) {
    if (s.id == G_FLIGHT) flight::draw(c, s);
    else if (s.id == G_STACK) stack::draw(c, s);
    else run::draw(c, s);
}

bool autopilot(State &s) {
    if (s.id == G_FLIGHT) return flight::autopilot(s);
    if (s.id == G_STACK) return stack::autopilot(s);
    return run::autopilot(s);
}

// =====================================================================
// The arcade: menu, ready, playing, paused and game-over screens.
// Tap = next game in the menu / resume / play again
// Hold (0.8 s) = start the game in the menu / pause while playing / quit
// =====================================================================
static void pushA(Arcade &a, uint8_t id) { a.sfx = id; }

// a.sfx.push(...a.game.sfx); a.game.sfx.length = 0
static void takeGameSounds(Arcade &a) {
    if (a.game.sfx != SND_NONE) a.sfx = a.game.sfx;
    a.game.sfx = SND_NONE;
}

static void arcadeNewDemo(Arcade &a) {
    create(a.demo, a.index, makeRng(11 + a.index));
    a.demo.started = true;
}

static void arcadeSetMode(Arcade &a, uint8_t mode) {
    a.mode = mode;
    a.modeT = 0;
}

static void arcadeStart(Arcade &a, uint32_t seed) {
    create(a.game, a.index, makeRng(seed));
    a.hasGame = true;
    a.newBest = false;
    arcadeSetMode(a, READY);
    pushA(a, art::SND_G_START);
}

void createArcade(Arcade &a, const uint32_t best[GAME_COUNT]) {
    memset(&a, 0, sizeof(a));
    a.mode = MENU;
    a.index = 0;
    a.hasGame = false;
    for (int i = 0; i < GAME_COUNT; i++) a.best[i] = best ? best[i] : 0;
    a.sfx = SND_NONE;
    a.game.sfx = SND_NONE;
    arcadeNewDemo(a);
}

bool arcadePress(Arcade &a) {
    if (a.mode != READY && a.mode != PLAYING) return false;
    if (a.mode == READY) {
        arcadeSetMode(a, PLAYING);
        a.game.started = true;
        if (a.index == G_STACK) return true;            // Stack: the first tap only sets the block moving
    }
    press(a.game);
    takeGameSounds(a);                                  // sound straight away, not on the next frame
    return true;
}

void arcadeTap(Arcade &a, uint32_t seed) {
    if (a.mode == MENU) {
        if (a.sliding) return;
        a.sliding = true;
        a.slideFrom = a.index;
        a.slideT = 0;
        a.index = (a.index + 1) % GAME_COUNT;
        arcadeNewDemo(a);
        pushA(a, art::SND_G_MOVE);
    } else if (a.mode == PAUSED) {
        arcadeSetMode(a, PLAYING);
    } else if (a.mode == OVER && a.modeT > 0.7) {
        arcadeStart(a, seed);
    }
}

void arcadeHold(Arcade &a, uint32_t seed) {
    if (a.mode == MENU) {
        arcadeStart(a, seed);
    } else if (a.mode == PLAYING) {
        arcadeSetMode(a, PAUSED);
        pushA(a, art::SND_G_PAUSE);
    } else {                                            // paused, over or ready: back to the menu
        arcadeSetMode(a, MENU);
        a.hasGame = false;
        arcadeNewDemo(a);
    }
}

void arcadePause(Arcade &a) {
    if (a.mode == PLAYING) arcadeSetMode(a, PAUSED);
}

void arcadeUpdate(Arcade &a, double dt) {
    a.t += dt;
    a.modeT += dt;
    if (a.sliding) {
        a.slideT += dt;
        if (a.slideT > 0.25) a.sliding = false;
    }
    a.acc = fmin(a.acc + dt, 0.25);
    while (a.acc >= STEP) {
        a.acc -= STEP;
        if (a.mode == MENU) {
            if (autopilot(a.demo)) press(a.demo);
            step(a.demo, STEP);
            a.demo.sfx = SND_NONE;
            if (a.demo.over || a.demo.score >= (a.index == G_STACK ? 14 : 400)) arcadeNewDemo(a);
        } else if (a.mode == READY) {
            step(a.game, STEP);
        } else if (a.mode == PLAYING) {
            step(a.game, STEP);
            if (a.game.over) {
                uint32_t best = a.best[a.index];
                a.newBest = (uint32_t)a.game.score > best;
                if (a.newBest) a.best[a.index] = a.game.score;
                arcadeSetMode(a, OVER);
                pushA(a, a.newBest ? art::SND_G_BEST : art::SND_G_OVER);
                break;
            }
        } else if (a.mode == OVER) {
            step(a.game, STEP);
        }
    }
    if (a.hasGame) takeGameSounds(a);
}

uint8_t takeSound(Arcade &a) {
    uint8_t id = a.sfx;
    a.sfx = SND_NONE;
    return id;
}

static void drawArrow(Canvas &c, int x, int y, int dir) {
    for (int i = 0; i < 4; i++) for (int j = -i; j <= i; j++) c.setPx(x + (dir > 0 ? -i : i), y + j);
}

static uint8_t contentBuf[BUF_BYTES];

void arcadeDraw(Canvas &c, Arcade &a) {
    c.clear();
    bool blink = ifloor(a.t * 2) % 2 == 0;
    char text[32];
    if (a.mode == MENU) {
        draw(c, a.demo);                                // the demo plays behind the card
        const int px = 14, py = 10, pw = 100, ph = 34;
        gPanel(c, px, py, pw, ph);
        // panel contents slide sideways when you tap to the next game
        auto content = [&](int idx, double dx) {
            Canvas tmp(contentBuf);
            tmp.clear();
            dText(tmp, TITLES[idx], 64 + dx, 15, 2);
            uint32_t best = a.best[idx];
            if (best) snprintf(text, sizeof(text), "BEST %lu", (unsigned long)best);
            else snprintf(text, sizeof(text), "NEW!");
            dText(tmp, text, 64 + dx, 33, 1);
            for (int y = py + 3; y < py + ph - 3; y++)
                for (int x = px + 3; x < px + pw - 3; x++) if (tmp.getPx(x, y)) c.setPx(x, y, true);
        };
        if (a.sliding) {
            double k = smoothd(a.slideT / 0.25);
            content(a.slideFrom, -100 * k);
            content(a.index, 100 * (1 - k));
        } else {
            content(a.index, 0);
        }
        gRect(c, px - 8, py + ph / 2 - 5, 7, 11, false);
        gRect(c, px + pw + 1, py + ph / 2 - 5, 7, 11, false);
        drawArrow(c, px - 4, py + ph / 2, 1);
        drawArrow(c, px + pw + 3, py + ph / 2, -1);
        gRect(c, 0, 47, W, 9, false);
        if (blink) dText(c, "HOLD TO PLAY", 64, 48, 1);
        gRect(c, 55, 57, 19, 7, false);
        for (int i = 0; i < GAME_COUNT; i++) {
            int dx = 58 + i * 6;
            if (i == a.index) gRect(c, dx, 59, 3, 3, true);
            else gFrame(c, dx, 59, 3, 3, true);
        }
        return;
    }
    draw(c, a.game);
    if (a.mode == READY) {
        if (blink) gText(c, READY_TEXT[a.index], 64, 44, 1);
    } else if (a.mode == PAUSED) {
        gPanel(c, 22, 11, 84, 42);
        dText(c, "PAUSED", 64, 16, 2);
        dText(c, "TAP: RESUME", 64, 33, 1);
        dText(c, "HOLD: QUIT", 64, 42, 1);
    } else if (a.mode == OVER) {
        int drop = jsRoundD(lerpd(-50, 0, easeOutBackD(a.modeT / 0.35)));
        gPanel(c, 3, 6 + drop, 122, 42);
        dText(c, "GAME OVER", 64, 10 + drop, 2);
        snprintf(text, sizeof(text), "SCORE %d", a.game.score);
        dText(c, text, 64, 28 + drop, 1);
        if (a.newBest) {
            if (blink) dText(c, "NEW BEST!", 64, 37 + drop, 1);
        } else {
            snprintf(text, sizeof(text), "BEST %lu", (unsigned long)a.best[a.index]);
            dText(c, text, 64, 37 + drop, 1);
        }
        if (a.modeT > 0.7) {
            gRect(c, 0, 52, W, 12, false);
            dText(c, "TAP RETRY  HOLD MENU", 64, 55, 1);
        }
    }
}

}  // namespace game
