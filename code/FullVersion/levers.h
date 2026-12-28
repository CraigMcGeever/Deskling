// levers.h - reading the three-position switches
// ---------------------------------------------------------------------
// Turns the two pins of an ON-OFF-ON switch into a settled position
// (up, middle, down). No Arduino dependencies: FullVersion.ino feeds it
// digitalRead() results, and the desktop harness feeds it simulated
// flicks with contact bounce.
//
// A position counts once the reading has held still:
//   - either end: SWITCH_DEBOUNCE_MS (contact bounce)
//   - the middle: SWITCH_MIDDLE_MS, so a flick from one end to the other,
//     which passes through the middle for a few milliseconds, stays one
//     move (and plays one animation, as in the simulator)
//   - except while the pad is held: that is the birthday code (four moves
//     of any switch), where every quick flick into the middle and out
//     again must count, so the middle only needs SWITCH_DEBOUNCE_MS too
// ---------------------------------------------------------------------
#pragma once
#include <stdint.h>
#include "config.h"
#include "device.h"

// How long the middle position must hold before it counts
inline uint32_t middleSettleMs(int lever, bool padHeld) {
    (void)lever;                                     // the same for all three switches
    return padHeld ? SWITCH_DEBOUNCE_MS : SWITCH_MIDDLE_MS;
}

struct LeverReader {
    uint8_t stable;          // dev::Pos the device has been told
    uint8_t raw;             // the latest reading
    uint32_t changedAt;      // when the reading last changed

    // One pin LOW at either end, both HIGH in the middle. Both LOW can't
    // happen with an ON-OFF-ON switch (a wiring fault): keep the last reading.
    static uint8_t decode(bool upLow, bool downLow, uint8_t last) {
        if (upLow && downLow) return last;
        return upLow ? dev::POS_UP : downLow ? dev::POS_DOWN : dev::POS_MID;
    }

    void begin(bool upLow, bool downLow, uint32_t now) {
        stable = raw = decode(upLow, downLow, dev::POS_MID);
        changedAt = now;
    }

    // Returns true when the settled position changes (then read `stable`)
    bool update(bool upLow, bool downLow, uint32_t now, uint32_t middleMs) {
        uint8_t reading = decode(upLow, downLow, raw);
        if (reading != raw) {
            raw = reading;
            changedAt = now;
        }
        uint32_t settle = raw == dev::POS_MID ? middleMs : SWITCH_DEBOUNCE_MS;
        if (raw != stable && now - changedAt >= settle) {
            stable = raw;
            return true;
        }
        return false;
    }
};
