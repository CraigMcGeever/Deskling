// synth.h - the simulator's chirp synthesiser, one sample at a time
// ---------------------------------------------------------------------
// Same maths as renderSound() in the OLED Face Simulator: a phase
// accumulator, exponential glide, triangle-wave wobble, 3 ms attack,
// 20 ms release (or a bell-like decay for plucked notes), and a 16-bit
// Galois LFSR for noise. No audio files: every sound in assets.cpp is a
// few segments of a few bytes each.
//
// No Arduino dependencies, so the desktop harness can check it against
// the simulator sample by sample.
// ---------------------------------------------------------------------
#pragma once
#include <stdint.h>
#include "assets.h"

namespace snd {

struct Voice {
    // The sound
    const art::SoundDef *def = nullptr;
    uint8_t id = art::SND_NONE;
    bool active = false;

    // Where we are
    int seg = 0;                 // segment index
    uint32_t j = 0;              // sample within the segment
    uint32_t n = 0;              // samples in the segment

    // Carried across segments (as in the simulator). Phase is double, like
    // the browser's: tones that complete a whole number of cycles land
    // exactly on the wrap, and float would put that sample on the wrong side.
    double phase = 0;
    float lfo = 0, noiseVal = 1;
    uint16_t lfsr = 0xACE1;

    // This segment
    bool rest = false;
    uint8_t wave = 0;
    bool pluck = false;
    // The glide multiplies f by k every sample. In single precision that
    // drifts audibly out of phase over a long glide, so these two are double.
    double f = 0, k = 1;
    float amp = 0, att = 0, rel = 0, tail = 0, decay = 1, pluckEnv = 1;
    float lfoStep = 0, depth = 0;
};

// Starts sound `id` from the beginning
void start(Voice &v, uint8_t id);

// Starts any sound definition (for example a test tone); id is a label
void startDef(Voice &v, const art::SoundDef *def, uint8_t id);

// Writes `count` samples in -1.2 .. 1.2 (silence once the sound has ended).
// Returns how many samples belonged to the sound; v.active goes false at
// the end. Looping sounds start again with fresh oscillators, exactly as
// the browser loops the rendered buffer.
int render(Voice &v, float *out, int count);

// Length of a sound in milliseconds (one pass of a looping sound)
uint32_t lengthMs(uint8_t id);

}  // namespace snd
