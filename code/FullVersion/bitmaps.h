// GENERATED from OLED_Face_Simulator.html by gen_assets.js. Do not edit by hand:
// change the simulator and regenerate instead.
// Every stored 128x64 frame, already in the SSD1306 page layout that
// u8g2's full buffer uses (8 rows per byte, LSB at the top), so showing
// one is a single 1 KB copy. Identical frames are stored once.
#pragma once
#include <stdint.h>

namespace art {

constexpr int FRAME_BYTES = 1024;
constexpr int FRAME_COUNT = 189;
extern const uint8_t FRAMES[FRAME_COUNT][FRAME_BYTES];

// A sequence is a list of frame numbers
struct Seq {
    const uint16_t *idx;
    uint16_t count;
    const uint8_t *frame(int i) const { return FRAMES[idx[i]]; }
};

extern const Seq PHOTOS;          // 7 frames. Photos folder, 7 photos
extern const Seq GALLERY;         // 28 frames. Photo folder icon, a stack fanning in and out
extern const Seq BOOT_CAKE;       // 28 frames. Birthday: cake with a flickering candle
extern const Seq BOOT_PRESENT;    // 28 frames. Birthday: present waiting to be opened
extern const Seq BOOT_OPENING;    // 21 frames. Birthday: present opening, heart, heart shrinking
extern const Seq POOL_FINGER;     // 28 frames. 18:00 event: middle finger
extern const Seq POOL_FLOWERS;    // 47 frames. 18:00 event: roses
extern const Seq POOL_DEADLIFT;   // 28 frames. 18:00 event: workout, deadlift
extern const Seq POOL_BENCH;      // 28 frames. 18:00 event: workout, bench press
extern const Seq POOL_PULLUP;     // 28 frames. 18:00 event: workout, pull-ups

}  // namespace art
