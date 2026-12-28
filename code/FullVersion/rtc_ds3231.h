// rtc_ds3231.h - just enough of the DS3231 real-time clock
// ---------------------------------------------------------------------
// Reads and sets the time over the shared I2C bus (Wire must already be
// started). No library needed. 24-hour mode, years 2000 to 2099.
// ---------------------------------------------------------------------
#pragma once
#include "clock_time.h"

namespace rtc {

constexpr uint8_t ADDRESS = 0x68;

bool present();                           // answers on the bus
bool read(clk::DateTime &out);            // false if missing or the reading is nonsense
bool write(const clk::DateTime &t);       // also restarts the oscillator and clears "lost power"
bool lostPower();                         // the oscillator stopped (backup battery flat or removed)
bool temperature(float &celsius);         // the chip's own sensor, 0.25 C steps

}  // namespace rtc
