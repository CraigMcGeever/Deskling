// games.h - the three minigames (switch 3 down)
// ---------------------------------------------------------------------
// A port of the OLED Face Simulator's MINIGAMES section: Flight, Stack,
// Robo Run and the arcade around them (menu with a demo behind the card,
// ready, playing, paused, game over). Function names match the
// simulator's (FLIGHT.step -> flightStep, arcadeTap -> tap, ...).
//
// The physics runs in double precision at a fixed 120 Hz, like the
// browser, so a game plays out identically on the board, in the
// simulator and in the desktop checks. The ESP32-C3 has no FPU either
// way, and the games only move a handful of objects.
//
// No Arduino dependencies.
// ---------------------------------------------------------------------
#pragma once
#include <stdint.h>
#include "face_engine.h"

namespace game {

using face::Canvas;

constexpr double STEP = 1.0 / 120;      // GAME_STEP

enum GameId : uint8_t { G_FLIGHT, G_STACK, G_RUN, GAME_COUNT };
enum Mode : uint8_t { MENU, READY, PLAYING, PAUSED, OVER };

extern const char *const TITLES[GAME_COUNT];       // "FLIGHT", "STACK", "ROBO RUN"
extern const char *const MODE_NAMES[];             // "menu", "ready", ...

// makeRng(): the simulator's small seeded generator (mulberry32)
struct Rng {
    uint32_t a;
    double next();
};
Rng makeRng(uint32_t seed);

// ---- One game's state. Only the fields of its own game are used. -----------
struct Tower { double x, c, gap; bool passed; };
struct Block { int16_t x, w; };                    // whole pixels in the simulator too
struct Piece { double x, y; int w; double vy, vx; };
struct Ring  { int x; double y; int w; double t; };
enum ObstacleType : uint8_t { OB_CRATE, OB_CRATE2, OB_TALL, OB_CONE, OB_DRONE };
struct Obstacle { uint8_t type; double x, y; int w, h; };

constexpr int MAX_TOWERS = 8;
constexpr int MAX_BLOCKS = 1000;                   // a 1000-block tower ends the game
constexpr int MAX_PIECES = 8;
constexpr int MAX_RINGS  = 8;
constexpr int MAX_OBS    = 12;

struct State {
    uint8_t id;
    Rng rng;
    double t;
    bool started, dead, over;
    double deadT;
    int score;
    uint8_t sfx;                                   // last sound this step pushed (art::SND_NONE: none)

    // Flight (y, vy also used by Robo Run)
    double y, vy, flapT, scroll, flash;
    double clouds[3][2];
    int cloudCount;
    Tower towers[MAX_TOWERS];
    int towerCount;

    // Stack
    Block blocks[MAX_BLOCKS];
    int blockCount;
    double cam, perfectT, zoom;
    Piece falling[MAX_PIECES];
    int fallingCount;
    Ring rings[MAX_RINGS];
    int ringCount;
    int streak;
    bool hasMover;
    double moverX;
    int moverW, moverDir;
    double aim;

    // Robo Run
    bool onGround;
    double dist, nextGap, hills, milestoneT, blinkT, shake;
    Obstacle obs[MAX_OBS];
    int obsCount;
};

// The simulator's per-game functions, picked by s.id
void create(State &s, uint8_t id, Rng rng);
void press(State &s);
void step(State &s, double dt);
void draw(Canvas &c, State &s);                    // draws over what is there
bool autopilot(State &s);                          // demo: true = press now

// ---- The arcade ---------------------------------------------------------------
struct Arcade {
    uint8_t mode;                                  // Mode
    uint8_t index;                                 // GameId shown or played
    bool hasGame;
    State game;
    State demo;
    uint32_t best[GAME_COUNT];
    bool sliding;
    uint8_t slideFrom;
    double slideT;
    double t, modeT, acc;
    bool newBest;
    uint8_t sfx;                                   // sound to play now (art::SND_NONE: none)
};

void createArcade(Arcade &a, const uint32_t best[GAME_COUNT]);   // best may be nullptr
bool arcadePress(Arcade &a);                       // the pad went down; true = a game used it
void arcadeTap(Arcade &a, uint32_t seed);          // seed: a new game's random seed
void arcadeHold(Arcade &a, uint32_t seed);
void arcadePause(Arcade &a);
void arcadeUpdate(Arcade &a, double dt);           // seconds
void arcadeDraw(Canvas &c, Arcade &a);             // clears first

// Takes the sound the arcade wants played (the last one pushed), or
// art::SND_NONE. The simulator's flushArcadeSounds.
uint8_t takeSound(Arcade &a);

}  // namespace game
