// synth.cpp - the simulator's chirp synthesiser, one sample at a time
#include <math.h>
#include "synth.h"

namespace snd {

using namespace art;

static const float RATE = (float)SOUND_RATE;
static const double RATE_D = SOUND_RATE;
static const float WOBBLE[4][2] = { { 0, 0 }, { 6, 0.02f }, { 12, 0.04f }, { 28, 0.08f } };   // rate Hz, depth

static inline float fminf2(float a, float b) { return a < b ? a : b; }

// Samples in a segment: Math.round(ms * rate / 1000), in exact integers
static uint32_t segSamples(uint16_t ms) {
    return ((uint32_t)ms * SOUND_RATE + 500) / 1000;
}

static void beginSegment(Voice &v) {
    const Seg &s = v.def->segs[v.seg];
    v.j = 0;
    v.n = segSamples(s.ms);
    v.rest = s.f0 == 0;
    if (v.rest || v.n == 0) return;

    float n = (float)v.n;
    v.wave = s.wave;
    v.pluck = s.pluck != 0;
    v.f = s.f0;
    v.k = pow((double)s.f1 / s.f0, 1.0 / v.n);
    float shape = s.wave == WAVE_SQUARE ? 0.55f : s.wave == WAVE_PULSE ? 0.7f : s.wave == WAVE_NOISE ? 0.6f : 1.0f;
    v.amp = (s.vol + 1) / 8.0f * shape;
    v.att = fminf2(RATE * 0.003f, n / 4);
    v.rel = fminf2(RATE * 0.02f, n / 3);
    v.tail = v.pluck ? fminf2(RATE * 0.005f, n / 4) : v.rel;   // plucks get a tiny tail so they don't click
    v.decay = expf(-3.5f / n);                                 // exp(-j / tau), tau = n / 3.5
    v.pluckEnv = 1;
    v.lfoStep = WOBBLE[s.wobble & 3][0] / RATE;
    v.depth = WOBBLE[s.wobble & 3][1];
}

static void resetOscillators(Voice &v) {
    v.phase = 0;
    v.lfo = 0;
    v.lfsr = 0xACE1;
    v.noiseVal = 1;
}

void startDef(Voice &v, const SoundDef *def, uint8_t id) {
    v.active = false;
    v.id = SND_NONE;
    if (!def || def->count == 0) return;
    v.def = def;
    v.id = id;
    v.seg = 0;
    resetOscillators(v);
    v.active = true;
    beginSegment(v);
}

void start(Voice &v, uint8_t id) {
    if (id >= SOUND_COUNT) {
        v.active = false;
        v.id = SND_NONE;
        return;
    }
    startDef(v, &SOUNDS[id], id);
}

int render(Voice &v, float *out, int count) {
    int produced = 0;
    for (int i = 0; i < count; i++) {
        // Move past finished segments
        while (v.active && v.j >= v.n) {
            v.seg++;
            if (v.seg >= v.def->count) {
                if (v.def->loop) {
                    v.seg = 0;
                    resetOscillators(v);
                } else {
                    v.active = false;
                    break;
                }
            }
            beginSegment(v);
        }
        if (!v.active) {
            out[i] = 0;
            continue;
        }
        produced = i + 1;

        if (v.rest) {
            out[i] = 0;
            v.j++;
            continue;
        }

        float j = (float)v.j;
        float n = (float)v.n;

        v.lfo += v.lfoStep;
        if (v.lfo >= 1) v.lfo -= floorf(v.lfo);
        double fi = v.f * (1 + v.depth * (1 - 4 * fabsf(v.lfo - 0.5f)));
        double prev = v.phase;
        v.phase += fi / RATE_D;
        if (v.phase >= 1) v.phase -= 1;          // the step is always under one cycle

        float s;
        switch (v.wave) {
            case WAVE_TRIANGLE: s = 1 - 4 * fabsf((float)v.phase - 0.5f); break;
            case WAVE_SQUARE:   s = v.phase < 0.5 ? 1 : -1; break;
            case WAVE_PULSE:    s = v.phase < 0.25 ? 1.2f : -0.4f; break;
            default:
                if (v.phase < prev) {    // wrapped: one new random value per cycle
                    uint16_t bit = v.lfsr & 1;
                    v.lfsr >>= 1;
                    if (bit) v.lfsr ^= 0xB400;
                    v.noiseVal = (v.lfsr & 1) ? 1 : -1;
                }
                s = v.noiseVal;
                break;
        }

        float env = v.pluck ? v.pluckEnv : 1;
        if (j < v.att) env *= j / v.att;
        if (j > n - v.tail) env *= (n - j) / v.tail;
        out[i] = s * v.amp * env;

        v.pluckEnv *= v.decay;
        v.f *= v.k;
        v.j++;
    }
    return produced;
}

uint32_t lengthMs(uint8_t id) {
    if (id >= SOUND_COUNT) return 0;
    uint32_t ms = 0;
    for (int i = 0; i < SOUNDS[id].count; i++) ms += SOUNDS[id].segs[i].ms;
    return ms;
}

}  // namespace snd
