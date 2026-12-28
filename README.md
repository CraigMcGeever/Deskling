# Deskling

A desk organiser and makeup stand with a small robot built into the middle. It has an animated face, tells the time, wakes you up, plays three minigames and chirps when you touch it. The electronics module lifts out and works on its own as a bedside clock.

Designed and built by Craig McGeever as a birthday gift, November to December 2026.

[![Mock-up render of the stand in use, with a phone, makeup, stationery and ornaments](docs/images/deskling_in_use.gif)](docs/images/deskling_in_use.jpg)

*Mock-up: a render of the CAD with example objects, not a photo. The face is a recording from the simulator.*

![The stand coming apart and going back together](docs/images/cad_explode.gif)

Jump to the [videos of the finished stand](#the-finished-stand-in-use), the [control guide](#how-to-control-it), the [simulator](#try-it-without-the-hardware) or the [build](#building-it).

Names and photos on the real stand are private. In this copy they are replaced by screens that say `INPUT NAME` and `INPUT PHOTO 1` to `7`. See [Make it your own](#make-it-your-own).

## The finished stand in use

![The real finished stand, with Happy Birthday on its screen](docs/images/stand.jpg)

Filmed on 5 December 2026. Click any clip for the [full captioned video, 3 min 26 s, with sound](docs/using_it.mp4).

| Faces | Switches |
| --- | --- |
| [![Tapping through the faces](docs/images/hardware/faces.gif)](docs/using_it.mp4) | [![Moving switches 1 and 2, each with its own animation](docs/images/hardware/switches.gif)](docs/using_it.mp4) |

| Clock, alarm and photo folder | Choosing a game |
| --- | --- |
| [![Switching to Time and tapping through the screens](docs/images/hardware/time.gif)](docs/using_it.mp4) | [![The games menu, starting and pausing Flight](docs/images/hardware/menu.gif)](docs/using_it.mp4) |

| Stack | Robo Run |
| --- | --- |
| [![Playing Stack](docs/images/hardware/stack.gif)](docs/using_it.mp4) | [![Playing Robo Run](docs/images/hardware/run.gif)](docs/using_it.mp4) |

| Entering the birthday code | Drawers, turning tray and storage |
| --- | --- |
| [![Holding the pad, flicking switch 1, then the birthday sequence](docs/images/hardware/birthday.gif)](docs/using_it.mp4) | [![Opening the drawers, turning the tray and filling the stand](docs/images/hardware/storage.gif)](docs/using_it.mp4) |

There is also one [unbroken take of every control](docs/full_test.mp4), and two earlier bench tests from 28 November, before the electronics went into the case ([first](docs/bench_test_1.mp4), [second](docs/bench_test_2.mp4)). Those three show the original version, with real photos on screen.

## What the screen does

These clips are recorded straight from the simulator, pixel for pixel. The firmware draws the same frames.

| Idle | Tapping through the faces |
| --- | --- |
| ![The face blinking and glancing around](docs/images/screen/idle.gif) | ![Animated preview of twelve of the faces](docs/images/faces.gif) |
| Left alone, it blinks and looks around at random. | 19 faces, one tap each. |

| Birthday sequence | Random messages |
| --- | --- |
| ![Happy birthday banner, cake, present and a wave](docs/images/screen/birthday.gif) | ![Short messages typed onto the screen](docs/images/screen/messages.gif) |
| Hidden behind a [secret code](#secret-codes). Tap to blow out the candle and open the present. | Cute, complimentary or motivational. One can turn up at 18:00. |

| Time | Photos |
| --- | --- |
| ![The clock, alarm and photo folder screens](docs/images/screen/clock_alarm_photos.gif) | ![Opening the photo folder and tapping through seven photos](docs/images/screen/photos.gif) |
| Clock, alarm and photo folder. | Hold to open the folder, tap for the next one. |

| 18:00 surprises | 07:00 and 23:00 |
| --- | --- |
| ![Banner flyby, hearts, flowers, sparkles, wave, workout and study animations](docs/images/screen/surprises.gif) | ![Good morning, then goodnight and a sleeping face](docs/images/screen/morning_and_night.gif) |
| One a day, picked at random. | Good morning, then goodnight. It sleeps in between. |

| Flight | Stack | Robo Run |
| --- | --- | --- |
| ![Flight minigame](docs/images/screen/flight.gif) | ![Stack minigame](docs/images/screen/stack.gif) | ![Robo Run minigame](docs/images/screen/robo_run.gif) |
| Tap to flap through the gaps. | Tap to drop each block. | Tap to jump. |

## How to control it

![The front panel with every control labelled](docs/images/controls.png)

There is one touchpad and three switches. **Tap** means next. **Hold** for 0.8 seconds means select.

![Each control being used, with captions](docs/images/controls_demo.gif)

| | Faces | Time | Games |
| --- | --- | --- | --- |
| **Tap** | Next face | Next screen | Next game, or play |
| **Hold** | Hear that face's chirp | Set the clock or alarm, open or close the photos | Start or pause |

| Switch | Up | Middle | Down |
| --- | --- | --- | --- |
| 1 Animations | Animations and random faces | Animations only | Still faces |
| 2 Sound | Sound and alarm | Sound only | Mute |
| 3 Mode | Faces | Time | Games |

When the alarm rings, tap to snooze for five minutes or hold to stop it.

### Secret codes

Hold the touchpad, move one switch back and forth twice (four moves within six seconds), then let go.

| Switch 1: birthday | Switch 2: message. Switch 3: surprise |
| --- | --- |
| ![Entering the birthday code](docs/images/secret_code_birthday.gif) | ![Entering the message and surprise codes](docs/images/secret_code_messages.gif) |

The [control guide](docs/CONTROLS.md) also shows how to set the clock and the alarm.

## Try it without the hardware

Download [`code/simulator/OLED_Face_Simulator.html`](code/simulator/OLED_Face_Simulator.html) and open it in a browser. It behaves like the real stand, including the sounds and games. The firmware was ported from it.

![Using the simulator: clicking faces, jumping the clock, opening photos and playing a game](docs/images/simulator.gif)

Click the touchpad and switches, or use the keyboard:

| Key | Does |
| --- | --- |
| `Space` or `T` | Touchpad: tap, or hold for 0.8 seconds |
| `1` `2` `3` | Move switch 1, 2 or 3 up a step |
| `Q` `W` `E` | Move switch 1, 2 or 3 down a step |
| Left and right arrows | Step through the faces |

Every screen, message, event and sound also has its own tile to click. Buttons beside the clock jump to just before 07:00, 18:00, 23:00 or the alarm, so there is no waiting.

![Tiles for the time screens, photos and scheduled events](docs/images/simulator_tiles.png)

This is the secret code being tested on a laptop during the bench tests:

![Birthday sequence running in the simulator on a laptop](docs/images/simulator_birthday.gif)

## CAD

![Mock-up render of a phone resting on the stand above the robot](docs/images/phone_stand.jpg)

*Mock-up render with example objects.*

The slot behind the front panel holds a phone upright, leaning on the two pots.

![Exploded view of the whole stand, labelled](docs/images/cad_exploded.jpg)

The robot module is self-contained. The electronics sit on a tray that slides in from the back.

![Exploded view of the robot module, labelled](docs/images/cad_module_exploded.jpg)

| The whole stand | The module on its own, with its arms |
| --- | --- |
| ![Render of the whole empty stand](docs/images/cad_render.jpg) | ![The robot module on its own, with its arms fitted](docs/images/cad_module.jpg) |

## What is in this repository

```text
cad/                  SolidWorks parts and print files (see cad/README.md)
code/
  FullVersion/        The stand's firmware, an Arduino sketch
  bench_tests/        Eight small sketches for testing one part at a time
  simulator/          The stand in a web page
docs/                 Control guide, wiring diagram, videos and images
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

The eyes are based on **Otto** by [txp666](https://github.com/txp666/otto-emoji-gif-component), found through [joelbaby's OLED version](https://github.com/joelbaby/esp32-oled-animated-faces). The way the face moves follows a sketch by [Tech Talkies](https://www.youtube.com/@techtalkies1). The birthday, flower, workout and photo folder animations came from [OLED Animation Maker](https://www.oledanimationmaker.com/), whose icon library includes icons by [Icons8](https://icons8.com). The renders were made in [Blender](https://www.blender.org). The simulator, firmware and renders were made with help from Claude, an AI model by Anthropic.

[`REFERENCES.md`](REFERENCES.md) has the full list, with licences.
