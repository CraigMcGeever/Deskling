// config.h - pins and settings for the makeup stand
// ---------------------------------------------------------------------
// The pins match docs/wiring_diagram.svg: OLED and clock on 6/7, touch on
// 10, I2S sound on 3/4/5. Each three-position switch needs two pins:
// 0/1, 20/21 and 8/2 (see below).
// Run the sketches in code/bench_tests first; they use these same pins.
// ---------------------------------------------------------------------
#pragma once
#include <stdint.h>

// ---- I2C bus: OLED (0x3C) and DS3231 RTC (0x68) share it ----------------
constexpr uint8_t  PIN_I2C_SDA = 6;
constexpr uint8_t  PIN_I2C_SCL = 7;
constexpr uint32_t I2C_HZ      = 400000;

// ---- TTP223 touchpad (OUT pin) ------------------------------------------------
constexpr uint8_t PIN_TOUCH = 10;

// ---- MAX98357A amplifier (I2S) --------------------------------------------------
constexpr uint8_t PIN_I2S_BCLK = 3;
constexpr uint8_t PIN_I2S_LRC  = 4;
constexpr uint8_t PIN_I2S_DIN  = 5;

// Share of full scale. 0.3 is comfortable on the 28 mm 1 W speaker;
// keep it at 0.5 or below so the speaker is never overdriven.
constexpr float VOLUME = 0.3f;

// ---- Three ON-OFF-ON toggle switches (MTS-103) -------------------------------------
//   1 Animations     up: animations + random faces   middle: animations only   down: all off
//   2 Sound & alarm  up: sound + alarm armed         middle: sound only        down: mute
//   3 Mode           up: Faces                       middle: Time              down: Games
// Wiring: each switch's middle leg to GND, its two outer legs to the two
// GPIOs below. With the lever in the middle both pins float HIGH on the
// internal pull-ups; at either end one of them is pulled LOW. No resistors.
//
// PIN_LEVER_UP reads LOW with the lever up, PIN_LEVER_DOWN with it down.
// A toggle's lever closes the leg on the opposite side, so if Test 4 shows
// a switch upside down, swap its two numbers here (or swap the two wires).
//
// As wired (1 Dec): GPIO 0/20/8 read LOW with the levers down, 1/21/2 with them up.
// GPIO 8 drives the board's blue LED: it lights with switch 3 at GAMES. Harmless.
// GPIO 2 and 8 are boot-strapping pins. 8 being LOW at power-on is fine.
// GPIO 2 is safest HIGH at power-on, and here it goes LOW with switch 3 at
// FACES: if the board ever fails to start, move switch 3 to TIME and press reset.
// GPIO 21 is UART TX at boot: a 1 kOhm resistor in series protects it while
// the bootloader prints, if you want to be careful.
constexpr uint8_t PIN_LEVER_DOWN[3]   = { 0, 20, 8 };
constexpr uint8_t PIN_LEVER_UP[3] = { 1, 21, 2 };

// ---- Clock -----------------------------------------------------------------------
// true: the DS3231 keeps GMT and the stand adds the hour for British
// Summer Time itself. false: the DS3231 keeps local time as it is.
constexpr bool UK_SUMMER_TIME = true;

// ---- Inputs ----------------------------------------------------------------------
constexpr uint32_t TOUCH_DEBOUNCE_MS  = 30;    // TTP223 settle time
constexpr uint32_t SWITCH_DEBOUNCE_MS = 30;    // toggle contact bounce
// The middle position only counts once the lever has rested there this long.
// A quick flick from one end to the other passes through the middle on the
// way; this keeps it a single move, as in the simulator. The exception is
// while the pad is held (the secret codes): then the middle counts after
// SWITCH_DEBOUNCE_MS, so quick back-and-forth flicks all count.
constexpr uint32_t SWITCH_MIDDLE_MS   = 120;
