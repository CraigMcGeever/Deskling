# Deskling

A desk organiser and makeup stand with a small robot built into the middle. It has an animated face, tells the time, wakes you up, plays three minigames and chirps when you touch it. The electronics module lifts out and works on its own as a bedside clock.

Designed and built by Craig McGeever as a birthday gift, November to December 2026.

![The finished stand: two-tier turning tray, brush pot, robot module and drawers](docs/images/stand.jpg)

Names and photos on the real stand are private. In this copy they are replaced by screens that say `INPUT NAME` and `INPUT PHOTO 1` to `7`. See [Make it your own](#make-it-your-own).

## What it does

| Faces | Games |
| --- | --- |
| [![Changing faces on the real screen](docs/images/faces_on_hardware.gif)](docs/bench_test_1.mp4) | [![Playing Stack on the real screen](docs/images/stack_game.gif)](docs/bench_test_1.mp4) |
| Tap the touchpad for the next face. Hold it to hear that face's chirp. | One of three minigames, played at 1.5 times speed here. |

Click either clip for the full [first bench test](docs/bench_test_1.mp4). There is also a [second one](docs/bench_test_2.mp4), which ends with the simulator running on a laptop. Both show the original version, so real photos and names may appear on screen.

- **Faces:** 19 expressions that blink and glance around.
- **Time:** clock, alarm with snooze, and a photo folder.
- **Games:** Flight, Stack and Robo Run, with saved best scores.
- **Daily events:** good morning at 07:00, a surprise animation or message at 18:00, goodnight at 23:00. The face sleeps overnight.
- **Hidden birthday sequence:** hold the touchpad, move switch 1 back and forth twice, then let go.

![Animated preview of twelve of the faces](docs/images/faces.gif)

The three switches each have three positions:

| Switch | Up | Middle | Down |
| --- | --- | --- | --- |
| 1 Animations | Animations and random faces | Animations only | Still faces |
| 2 Sound | Sound and alarm | Sound only | Mute |
| 3 Mode | Faces | Time | Games |

The [firmware notes](code/FullVersion/README.md) cover every control in detail.

## Try it without the hardware

Download [`code/simulator/OLED_Face_Simulator.html`](code/simulator/OLED_Face_Simulator.html) and open it in a browser. It behaves like the real stand, including the sounds and games. The firmware was ported from it.

## What is in this repository

```text
cad/                  SolidWorks parts and print files (see cad/README.md)
code/
  FullVersion/        The stand's firmware, an Arduino sketch
  bench_tests/        Eight small sketches for testing one part at a time
  simulator/          The stand in a web page
docs/                 Wiring diagram, videos and images
licenses/             Licences for code by other people
REFERENCES.md         Everyone and everything this project builds on
```

## Parts

| Part | Job |
| --- | --- |
| ESP32-C3 Super Mini | Runs everything |
| 1.54 inch 128 × 64 OLED, I2C | Face, clock and games |
| DS3231 module with coin cell | Keeps the time through power cuts |
| TTP223 touch sensor | The touchpad, sensing through the printed front |
| MAX98357A amplifier | Sound |
| Two 28 mm, 8 Ω speakers | Wired in series |
| Three MTS-103 switches | ON-OFF-ON, three positions |
| 608ZZ bearing | Lets the two-tier tray turn |
| 5 V USB-C supply | Power |

## Wiring

![Wiring diagram](docs/wiring_diagram.png)

| ESP32-C3 pin | Connects to |
| --- | --- |
| GPIO6, GPIO7 | SDA and SCL, shared by the OLED and DS3231 |
| GPIO10 | TTP223 output |
| GPIO3, GPIO4, GPIO5 | Amplifier BCLK, LRC and DIN |
| GPIO1, GPIO0 | Switch 1, up and down |
| GPIO21, GPIO20 | Switch 2, up and down |
| GPIO2, GPIO8 | Switch 3, up and down |
| 3V3 | OLED, DS3231 and TTP223 |
| 5V | Amplifier VIN |

Each switch's middle leg goes to ground. No resistors are needed because the firmware uses the ESP32's internal pull-ups.

Three things to get right:

- **Never connect a speaker wire to ground.** Both of the amplifier's outputs are driven.
- **Power the DS3231 module from 3.3 V, not 5 V.** Many of these modules have a charging circuit, and a CR2032 is not rechargeable.
- **Check which way up each switch reads.** The lever closes the leg on the opposite side. Bench test 4 shows this.

![The electronics tray and speakers sliding out of the module](docs/images/electronics.jpg)

## Building it

**Print:** the files are in [`cad/print`](cad/print), and [`cad/README.md`](cad/README.md) says what each one is.

**Program:**

1. Install the Arduino IDE, the Espressif ESP32 boards package and the **U8g2** library by oliver.
2. Choose the board **ESP32C3 Dev Module** and set **USB CDC On Boot** to **Enabled**. Switch 2 won't work without this, because it uses the serial pins.
3. Wire one part at a time and run the matching sketch in [`code/bench_tests`](code/bench_tests).
4. Open `code/FullVersion/FullVersion.ino` and upload it.

## Make it your own

Names, photos and messages are all in [`code/simulator/OLED_Face_Simulator.html`](code/simulator/OLED_Face_Simulator.html).

1. **Names:** change `RECIPIENT` and `SENDER`. Use capital letters. The font also has digits and `! ' , . / : ?`.
2. **Photos:** replace the strings in `PHOTOS`. Each is a 128 × 64 black and white picture written as 2048 hex digits. The [image to byte array converter](https://www.oledanimationmaker.com/tools/image-to-byte-array/) can make them: choose the Adafruit GFX format, then delete every `0x`, comma and space.
3. **Update the firmware:** from `code/FullVersion`, run `.\tools\verify.ps1 -Regenerate` in PowerShell. It needs Node.js and g++. It rebuilds the data files, then checks the firmware still matches the simulator.

Keep your personal version out of any public copy. The `private/` folder is ignored by git for this reason.

## Testing

The firmware's drawing, sound and behaviour code also runs on a PC, where it is compared with the simulator. For this version:

| Check | Result |
| --- | --- |
| Screens | 650 of 652 test frames identical, the other two differ by 1 or 2 pixels |
| Sounds | All 54 match within the test limits |
| Behaviour | 208 of 208 checks pass |
| Calendar and UK clock changes | All pass |

These checks ran on a PC. This version has not been uploaded to a board since the names and photos were replaced. Nothing else in the code changed apart from comments and two help messages.

## Known issues

1. **Switch 3 can affect start-up.** With switch 3 at Faces, GPIO2 is held low. Espressif lists GPIO2 as a boot pin that should be high at power-on. If the stand doesn't start, move switch 3 to Time and unplug it for a moment.
2. **The touchpad once stopped responding,** then recovered overnight without any changes. The cause was not found.

## How the design changed

The first version had five two-position switches and a turning tray on each side. The final one has three three-position switches, which gave more settings with fewer controls, and swaps one tray for drawers.

| First version | Final version |
| --- | --- |
| ![CAD of the first version](docs/images/cad_first_version.png) | ![CAD of the final version](docs/images/cad_assembly.png) |

## Credits

The eyes are based on **Otto** by [txp666](https://github.com/txp666/otto-emoji-gif-component), found through [joelbaby's OLED version](https://github.com/joelbaby/esp32-oled-animated-faces). The way the face moves follows a sketch by [Tech Talkies](https://www.youtube.com/@techtalkies1). The birthday, flower, workout and photo folder animations came from [OLED Animation Maker](https://www.oledanimationmaker.com/), whose icon library includes icons by [Icons8](https://icons8.com). The simulator and firmware were written with help from Claude, an AI model by Anthropic.

[`REFERENCES.md`](REFERENCES.md) has the full list, with licences.
