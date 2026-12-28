# The stand's firmware

Everything the [simulator](../simulator/OLED_Face_Simulator.html) does, running on the real circuit. Open `FullVersion.ino` in the Arduino IDE, choose **ESP32C3 Dev Module** with **USB CDC On Boot: Enabled**, and upload. The only library needed is **U8g2 by oliver**.

Run the sketches in [`../bench_tests`](../bench_tests) first. They use the same pins and show any wiring fault far more clearly than the full firmware can.

Names and photos are placeholders in this copy. [The main README](../../README.md#make-it-your-own) explains how to add your own.

## Using it

| Control | Faces (switch 3 up) | Time (switch 3 middle) | Games (switch 3 down) |
|---------|---------------------|------------------------|-----------------------|
| Tap | next face | next screen: clock, alarm, photos folder | menu: next game. Playing: acts the moment the pad goes down |
| Hold 0.8 s | that face's chirp | clock: set the time and date. Alarm screen: set the alarm. Photos: open or close the folder | menu: play. Playing: pause (tap carries on, hold again quits) |
| Alarm ringing | tap snoozes 5 min, hold stops it | same | same (the game pauses) |
| Snoozed | hold cancels the alarm | same | same |

After a game over, tap plays again and hold goes back to the menu. Leaving switch 3's GAMES position pauses a game rather than losing it. The 18:00 event and the 07:00 and 23:00 messages never interrupt a game in play (the night rules still start at 23:00); the alarm does, and pauses it.

Setting the time and date: on the clock screen, hold. The field being set flashes; tap adds 1, hold moves on (hour, minutes, day, month, year), and holding on the year saves. The year runs 2025 to 2040 and wraps round, and the day is trimmed if the month is shorter. It also saves after 15 s untouched, on leaving Time mode, or if the alarm goes off. Seconds reset to 00, and the new time goes straight into the DS3231, so it survives power cuts.

Setting the alarm: on the alarm screen, hold; tap adds an hour; hold; tap adds 5 minutes; hold to save. It also saves after 15 s untouched. The alarm time is kept in flash, so it survives power cuts.

## The switches

| Switch | Up | Middle | Down |
|--------|----|--------|------|
| 1 Animations | ANIM + RANDOM | ANIM ONLY | ALL OFF (still faces) |
| 2 Sound & alarm | SOUND + ALARM | SOUND ONLY | MUTE |
| 3 Mode | FACES | TIME | GAMES |

The alarm can only be armed with sound on. Once it's ringing, nothing mutes it except stopping it, or moving switch 2 off the top.

A real lever passes through the middle, so a flick from one end to the other changes both things but plays only the last step's animation and sound, as in the simulator. The firmware only accepts the middle position once the lever has rested there for 120 ms (`SWITCH_MIDDLE_MS`), so a quick flick isn't mistaken for two moves. The exception is while the pad is held (the secret codes), when the middle counts after 30 ms so quick back-and-forth flicks all register. The reading logic is in `levers.h`.

Every day: 07:00 good morning (or when you stop the alarm at night, whichever comes first), 18:00 a random surprise from the pool of eleven, 23:00 goodnight. At night the face sleeps; if someone changes it, it falls back asleep 30 minutes later.

Secret codes: hold the pad, move one switch four times within 6 s (back and forth between two positions twice, for example middle, up, middle, up), then let go.

| Switch | Code plays |
|--------|------------|
| 1 Animations | the birthday sequence: touch moves through the cake, candle, present and wave |
| 2 Sound & alarm | one of the random messages (cute, compliment or motivational) |
| 3 Mode | one of the 18:00 animations (banner flyby, hearts, flowers, sparkles, wave, middle finger, workout or study) |

Moves on different switches are counted separately, so mixing them does nothing. A flick from one end to the other counts as two moves. Each move still does its usual job, so going back and forth leaves the switch where it started. If you held the pad long enough on the clock or alarm screen to open its setting, that setting closes unsaved when the code starts (a firmware safeguard the simulator doesn't need). If nothing happens, the serial console says how many moves it saw (`released after 3 switch moves, no code`).

## Serial console (115200)

Handy for checking everything without waiting for 07:00:

```
s                     status, including the switch positions and best scores
t 2026-11-15 18:30    set the clock (UK local time)
a 06:45               set the alarm
e   or  e0 .. e10     18:00 event now (random, or a chosen one)
m / n                 good morning / goodnight now
r                     ring the alarm now
b                     birthday sequence
tap / hold            press the touchpad
reset scores          clear the minigames' best scores
```

Every event is logged with the time, including ones skipped for priority (for example a switch animation while the alarm rings, or the 18:00 event during a game).

## Settings (`config.h`)

- Pins, matching [the wiring diagram](../../docs/wiring_diagram.png).
- `PIN_LEVER_UP` / `PIN_LEVER_DOWN`: the two pins of each switch. If Test 4 shows one upside down, swap its two numbers.
- `VOLUME`, 0.3 by default. Keep it at 0.5 or below for the 1 W speaker.
- `UK_SUMMER_TIME`. On by default: the DS3231 keeps GMT and the stand adds the BST hour itself, so the alarm and the daily events stay right when the clocks change.

If the DS3231 is missing or has lost its time, the stand starts from the moment the sketch was compiled and says so on the serial console. Set the right time on the clock screen, or with `t`.

### Switch wiring

Each switch's middle leg goes to GND and its two outer legs to two GPIOs. With the lever in the middle both pins read HIGH (internal pull-ups, no resistors); at either end one reads LOW.

| Switch | Pin LOW when up | Pin LOW when down |
|--------|-----------------|-------------------|
| 1 Animations | GPIO1 | GPIO0 |
| 2 Sound & alarm | GPIO21 | GPIO20 |
| 3 Mode | GPIO2 | GPIO8 |

This is the wiring as built. GPIO2 and GPIO8 are boot pins, and GPIO2 goes LOW with switch 3 at FACES. If the board ever fails to start, move switch 3 to TIME and press reset.

## How the code is organised

| File | What it does | Source |
|------|--------------|--------|
| `FullVersion.ino` | hardware glue: inputs, RTC, display, flash, serial console | new |
| `levers.h` | reading the three-position switches (debounce, the middle position) | new |
| `device.*` | behaviour: switches, modes, priorities, schedule, alarm, night, birthday code | simulator's device script |
| `games.*` | Flight, Stack, Robo Run and the arcade menu | simulator's MINIGAMES section |
| `face_engine.*`, `expressions.*` | the live face | simulator |
| `anims.*`, `text.*` | transitions, lever marker, greetings, alarm, clock, photos, birthday, 18:00 events | simulator |
| `synth.*`, `audio.*` | sound synthesis and the I2S output task | simulator's `renderSound` |
| `clock_time.*`, `rtc_ds3231.*` | calendar, UK summer time, DS3231 driver | new |
| `bitmaps.*`, `assets.*`, `sprites.h` | generated from the simulator: 189 frames, font, messages, 54 sounds | generated |

Everything except `FullVersion.ino`, `audio.cpp` and `rtc_ds3231.cpp` is plain C++ with no Arduino dependencies, so it also runs on a PC. The games run their physics in double precision at a fixed 120 Hz, like the browser, so a game plays out the same on the board as in the simulator.

## Checked against the simulator

`tools/verify.ps1` builds the drawing, sound, game and behaviour code with g++ and compares it with the simulator's own JavaScript:

- **Frames:** 652 test frames covering every face, all six switch steps with the lever marker, greeting, alarm screen, clock, clock-setting screen, photo, birthday step, 18:00 event and message, 140 minigame frames, and the banner flyby at five moments for every banner message with both flyers (plus a check that both sides agree how long each flyby lasts). 650 are pixel-identical. The other two differ by 1 or 2 pixels at the end of the sound switch's strike line (float on the board versus double in the browser). The game frames are whole games played step by step on both sides, by the games' own autopilots and by "clumsy players" pressing at fixed intervals, and the arcade's menu, ready, playing, paused and game-over screens; any difference in the physics or the random numbers would show up as a different frame.
- **Sounds:** all 54 match sample for sample, apart from one sample in the "Cool & confident" chirp where a pulse edge lands one sample apart. That's inaudible.
- **Behaviour:** 208 scripted checks covering the banner flyby (duck or plane, its sound, its length), the random-expression timing, the three secret codes entered by a simulated hand on each switch (contact bounce, quick, slow and very fast flicks, end-to-end flicks, holding the pad on the clock screen first), plus taps, holds, screens, setting the clock and the alarm, ringing, snooze, auto-stop, switch 2 silencing, goodnight, falling back asleep, good morning on stopping the alarm, 07:00 waiting for a ringing alarm, the 18:00 pool, muting, flicks from end to end, the lever marker, the birthday code (including a flick counting as two moves) and its cancel, random expressions, and the games: menu, play, crash, retry, pause, best scores saved and reloaded, mute, leaving and coming back, events skipped during a game and the alarm interrupting one.
- **Clock:** calendar maths across 2000 to 2099 and the UK clock-change dates.

If you change the simulator (new names, photos, sounds or messages), regenerate and re-check from this folder with:

```
.\tools\verify.ps1 -Regenerate
```

It needs Node.js and g++. Then copy the regenerated files to the bench tests that use them (see the [bench test notes](../bench_tests/README.md)).

Changes to drawing, game or behaviour code in the simulator still need porting by hand. The checks will show where the two disagree.
