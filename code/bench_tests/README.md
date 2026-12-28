# Component tests

One small sketch per part of the circuit. Run them in order and wire up one part at a time: each test only needs its own part connected, plus the ones before it on the same bus. Every sketch prints what it sees, with PASS / FAIL hints, in the Serial Monitor at 115200.

**Arduino IDE settings for all of them:** Board "ESP32C3 Dev Module", **USB CDC On Boot "Enabled"** (without it the Serial Monitor stays blank, and switch 2 can't work), library "U8g2 by oliver" for the two OLED tests.

| # | Sketch | Part | Pins | What a pass looks like |
|---|--------|------|------|------------------------|
| 1 | `Test_1_I2C_Bus` | I2C wiring | SDA 6, SCL 7 | Finds 0x3C (OLED) and 0x68 (DS3231). 0x57 is the clock module's spare EEPROM, which is fine. |
| 2 | `Test_2_OLED` | SSD1306 OLED | SDA 6, SCL 7 | Four screens cycle; every pixel lights; the ball reports about 23 ms to send a frame. |
| 3 | `Test_3_Touchpad` | TTP223 | GPIO 10 | `TAP` for short touches, `HOLD` after 0.8 s while your finger is still down. |
| 4 | `Test_4_Switches` | 3 three-position toggles | 0/1, 20/21, 8/2 | Each switch changes only its own line and shows all three positions. With all levers up, all three read `UP`. |
| 5 | `Test_5_RTC` | DS3231 | SDA 6, SCL 7 | Time ticks every second and survives unplugging the USB. Also the easiest place to **set the clock**. |
| 6 | `Test_6_Speaker` | MAX98357A + speaker | BCLK 3, LRC 4, DIN 5 | A beep, a sweep, then all 54 of the stand's sounds. |
| 7 | `Test_7_Face` | OLED + face engine | SDA 6, SCL 7 | The animated face at about 30 fps. Type 1 to 19 to change face. |
| 8 | `Test_8_Virtual_Switches` | the whole stand, with only the OLED and touchpad | SDA 6, SCL 7, touch 10 | Everything FullVersion does, minigames included. Type `1u`, `1m`, `1d` ... `3d` to move the switches; sounds are printed instead of played; the clock starts at the upload time. Type h for the full list of commands. |

**Test 8** is for trying the complete behaviour before the switches, speaker and clock module are wired. It runs the same code as FullVersion and ignores the switch pins, so nothing needs to be connected there. A switch number plus `u`, `m` or `d` puts that lever up, in the middle or down (`3d` opens the games). For the secret codes, hold the pad with one hand and move one switch four times within 6 s with the other (Enter after each): `1u 1m 1u 1m` for the birthday, `2u 2m 2u 2m` for a random message, `3m 3u 3m 3u` for a random 18:00 animation.

## Wiring summary

| Part | Pin | ESP32-C3 |
|------|-----|----------|
| OLED and DS3231 (shared bus) | SDA / SCL / VCC / GND | GPIO6 / GPIO7 / 3V3 / GND |
| TTP223 | I/O / VCC / GND | GPIO10 / 3V3 / GND |
| MAX98357A | BCLK / LRC / DIN / VIN / GND | GPIO3 / GPIO4 / GPIO5 / 5V / GND |
| Switch 1 Animations (MTS-103) | outer legs / middle leg | GPIO1 (up) and GPIO0 (down) / GND |
| Switch 2 Sound & alarm (MTS-103) | outer legs / middle leg | GPIO21 (up) and GPIO20 (down) / GND |
| Switch 3 Mode (MTS-103) | outer legs / middle leg | GPIO2 (up) and GPIO8 (down) / GND |

See [the wiring diagram](../../docs/wiring_diagram.png) for the full circuit.

## Things worth knowing

- **Switch direction.** A toggle's lever closes the leg on the opposite side, so which pin goes LOW with the lever up depends on how the switch is mounted. Test 4 shows it. If a switch reads upside down, swap its two numbers in `PIN_LEVER_UP` / `PIN_LEVER_DOWN` in `code/FullVersion/config.h` (and in the test), or swap its two outer wires.
- **GPIO8** drives the Super Mini's blue LED, so the LED lights with switch 3 down (GAMES). That's harmless.
- **GPIO2** is a boot-strapping pin and is safest HIGH at power-on, and as wired it goes LOW with switch 3 at FACES. If the board ever won't start, move switch 3 to TIME and press reset.
- **GPIO21** is the UART TX pin, which the bootloader drives briefly at power-up. A 1 kΩ resistor in series with it protects it if you want to be careful.
- **Speaker:** never connect either speaker wire to GND. The amp's outputs are bridged.
- Shared files (`clock_time`, `rtc_ds3231`, `synth`, `audio`, `assets`, `face_engine`, `expressions`, `sprites`, and in Test 8 also `device`, `games`, `anims`, `text`, `bitmaps`) are copies of the ones in `code/FullVersion`, because each Arduino sketch has to be self-contained. If you change one there, copy it across.

## On the bench

The full firmware running on loose parts, before they went into the case. Click a clip for the [whole video](../../docs/bench_test_1.mp4), which shows the original version with real photos.

| Faces | Stack |
| --- | --- |
| [![Tapping through the faces](../../docs/images/faces_on_hardware.gif)](../../docs/bench_test_1.mp4) | [![Playing Stack](../../docs/images/stack_game.gif)](../../docs/bench_test_1.mp4) |
