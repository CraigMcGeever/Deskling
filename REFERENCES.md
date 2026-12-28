# References

Links were checked in December 2026.

## Code and designs used in this project

| Source | Licence | Used for |
| --- | --- | --- |
| txp666 (小鹏), [otto-emoji-gif-component](https://github.com/txp666/otto-emoji-gif-component) | MIT, [copy](licenses/otto-emoji-LICENSE.txt) | The eye shapes, small decorations and idle movements. Redrawn in code for a 128 × 64 screen in `face_engine.cpp` and `expressions.cpp`. |
| joelbaby, [esp32-oled-animated-faces](https://github.com/joelbaby/esp32-oled-animated-faces) | MIT, [copy](licenses/esp32-oled-animated-faces-LICENSE.txt) | A version of the Otto faces for small OLEDs, used as the guide for that redraw. |
| Tech Talkies, [YouTube channel](https://www.youtube.com/@techtalkies1) and [source code](https://github.com/TechTalkies/YouTube) | None stated | The tall rounded eyes of the Smiley face, and the easing, blinks and glances. The exact video was not noted. |
| olikraus, [U8g2](https://github.com/olikraus/u8g2) | BSD 2-clause | Drives the OLED. Installed separately, not included here. |
| Espressif, [Arduino core for ESP32](https://github.com/espressif/arduino-esp32) | See its repository | Lets the Arduino IDE program the ESP32-C3. Installed separately. |

The mouths, screens, sounds, games, clock and behaviour code were made for this project.

## Pictures, fonts and music

| Source | Used for |
| --- | --- |
| Ashish, [OLED Display Animation Maker](https://www.oledanimationmaker.com/) ([terms](https://www.oledanimationmaker.com/terms-of-service.html), [source](https://github.com/AshishY794/arduino-oled-animation-maker)) | Exported frames for the photo folder, cake, present, present opening, flowers, middle finger, deadlift, bench press and pull-up animations. These are the `GALLERY`, `BOOT_` and `POOL_` frames in `bitmaps.cpp`. |
| Icons by [Icons8](https://icons8.com) ([licence](https://icons8.com/license)) | The site above includes animated icons from Icons8, and some of the frames may come from them. |
| [IBM Plex](https://github.com/IBM/plex) through [Google Fonts](https://fonts.google.com/specimen/IBM+Plex+Sans), SIL Open Font Licence | Text on the simulator page. Loaded from Google, not included here. The stand's own pixel font was drawn for this project. |
| "Good Morning to All", Patty and Mildred Hill, 1893 | The Happy Birthday tune. |

## Ideas

| Source | What it inspired |
| --- | --- |
| Fitbit, [Fitbit Flight on the Charge 2](https://community.fitbit.com/t5/Other-Charge-Trackers/How-to-get-the-Fitbit-Charge-2-Game/td-p/1996375) | How the Flight minigame plays. The code and artwork are new. |
| Fitbit Charge 3 goal celebration | The banner flyby animation. |
| Pixar, *WALL-E* (2008) | The robot's character and chirps. No sounds or images from the film are used. |
| IKEA, [BRUNBÅGE work lamp with storage](https://www.ikea.com/gb/en/p/brunbage-led-work-lamp-with-storage-dimmable-turquoise-20550987/) | The first idea for a compact organiser with a phone stand. |

## Component documents

| Document | Used for |
| --- | --- |
| Espressif, [ESP32-C3 Series Datasheet](https://www.espressif.com/documentation/esp32-c3_datasheet_en.pdf) and [ESP32-C3 board notes](https://docs.espressif.com/projects/arduino-esp32/en/latest/boards/ESP32-C3-DevKitM-1.html) | Choosing pins, and the boot pins GPIO2, GPIO8 and GPIO9 |
| Adafruit, [MAX98357 I2S Class-D Mono Amp guide](https://learn.adafruit.com/adafruit-max98357-i2s-class-d-mono-amp/pinouts) | Amplifier pins, and the GAIN and SD defaults |
| Analog Devices, [DS3231 datasheet](https://www.analog.com/media/en/technical-documentation/data-sheets/ds3231.pdf) | Clock registers |
| Tontek, [TTP223-BA6 datasheet](https://cdn.shopify.com/s/files/1/2267/1961/files/Sensor_Touch_Capacitivo_Tactil_Digital_TTP223B_1_Canal.pdf) | Touch sensor behaviour |

## CAD models of bought parts

These were downloaded to check that everything fitted. They belong to their authors, so they are **not included** in this repository. The download pages were not noted at the time. File names are given as downloaded.

| File | Part |
| --- | --- |
| `esp32 c3 supermini.step`, `ESP32-C3 supermini v5.step` | ESP32-C3 Super Mini |
| `Oled 1.54 Inch SSD1309 TZT.step` | 1.54 inch OLED |
| `Pantalla OLED 0.96'' 128x64.stp` | 0.96 inch OLED, not used in the end |
| `Teyleten Robot 1.28 Inch GC9A01 240x240 v1.step` | Round screen, not used in the end |
| `DS3231 RTC.step` | DS3231 module |
| `max98357a adafruit.SLDPRT`, with `Header` and `2-Pin-connector` | MAX98357A amplifier |
| `28mm 2W 8 Ohm Speaker.step`, author given in the file as rouven.schweitzer | Speaker |
| `touch sensor.step`, `JZK TTP223.step`, `touch button TTP223.IGS` | TTP223 touch sensor |
| `mts102.step` | Toggle switch |
| `608zz.step` | 608ZZ bearing |
| `830 Tie Breadboard.SLDPRT` | Breadboard |
| `OK 2 Hands Sitting Pot.SLDPRT` | Pot with hands, looked at for ideas |

## Tools

SolidWorks, ElegooSlicer, Arduino IDE, Node.js, g++, [Blender](https://www.blender.org) (CAD renders) and [FFmpeg](https://ffmpeg.org) (video clips). [Claude](https://claude.ai) by Anthropic, an AI model, helped write the simulator, firmware, tests and this documentation, drew the wiring diagram and control guide, and made the renders and screen recordings.
