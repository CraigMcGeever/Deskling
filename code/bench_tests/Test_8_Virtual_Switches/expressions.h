// expressions.h - the 19 expressions, in the simulator's order
// ---------------------------------------------------------------------
// EXPRESSIONS[0] is the simulator's button 1, so the number you type in
// the Serial Monitor is always (index + 1). Keep this order in step with
// the simulator.
// ---------------------------------------------------------------------
#pragma once
#include "face_engine.h"

namespace face {

struct Expression {
    const char *name;

    // Eyes and mouth follow the random glance (only calm expressions)
    bool glance;

    // Point in the motion loop (0..1) used for the still preview
    float thumbT;

    // Sets the targets: starts from the default face, changes what differs
    void (*shape)(Face &f);

    // Idle movement, added on top of the eased shape every frame.
    // t is the loop position 0..1, p fades from 0 to 1 over FADE_MS.
    void (*motion)(Frame &f, float t, float p);

    // Decorations such as hearts, tears and Zs, drawn last
    void (*extras)(Drawer &d, float t, float p, const Frame &f);
};

extern const Expression EXPRESSIONS[];
extern const int EXPRESSION_COUNT;

// The faces the firmware asks for by name (positions in the table)
constexpr int EXPR_SMILEY = 0;    // power-up and good morning
constexpr int EXPR_HAPPY  = 1;    // the waving face
constexpr int EXPR_SLEEPY = 15;   // night-time

}  // namespace face
