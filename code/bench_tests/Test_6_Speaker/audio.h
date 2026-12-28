// audio.h - plays the synthesised sounds through the MAX98357A (I2S)
// ---------------------------------------------------------------------
// One voice, like the simulator: a new sound replaces the one playing.
// A background task synthesises 256 samples at a time and feeds I2S, so
// the face keeps animating while a sound plays. When nothing is playing
// the task sleeps and the I2S hardware sends silence by itself.
// ---------------------------------------------------------------------
#pragma once
#include <stdint.h>
#include "assets.h"

namespace audio {

// volume: 0..1 share of full scale. 0.3 is plenty for a 1 W speaker.
bool begin(int pinBclk, int pinLrc, int pinDin, float volume);

void play(uint8_t id);                       // art::SoundId
void playDef(const art::SoundDef *def);      // any sound, e.g. a test tone
void stop();
uint8_t current();                           // art::SND_NONE when quiet
void setVolume(float volume);

}  // namespace audio
