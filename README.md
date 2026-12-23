# FRACTAL//FIELD v1.0.0 for the ESP32-2432S028R (CYD) and the Hosyond 3.2 in. ESP32 display

An instrument for living fractals on a 320 x 240 touch screen. Arduino sketch written to the December 2026 development specification.

![Sixteen screens of FRACTAL//FIELD from the PC simulator: main menu, artwork, Quick Controls, generator console, colour stops, RF Studio, Gallery, fractal clock, scratchpad, Fractalize and the Recursive Drift game](docs/fractal-field-screens.png)

*Sixteen screens of the sketch. The pictures come from the PC simulator, not from a board.*

## What it does

- **Artwork:** 13 pattern families, 29 presets, 16 palettes, two layers with 8 ways to mix them, colour and geometry motion, touch gestures.
- **RF Studio:** Wi-Fi networks and Bluetooth LE adverts nearby can drive the picture.
- **Gallery:** compositions, drawings and clock themes on microSD or internal flash, PNG export.
- **Clock:** a fractal clock with network time.
- **Scratchpad:** draw with the stylus, then Fractalize the drawing.
- **Recursive Drift:** a full-screen tube shooter whose wall is the fractal.
- **Browser version:** the same sketch compiled to WebAssembly, in `web/site/`.

Physical hardware validation is pending.

## Contents

| Folder | Purpose |
|---|---|
| `FractalField/` | The sketch. Open `FractalField.ino` in the Arduino IDE. |
| `sim/`, `tools/` | PC simulator and test scripts used to check the sketch. Not needed to build or run it. |
| `web/` | Browser version of the simulator. Open `web/site/index.html` in Chrome or Edge to play the sketch with the mouse as stylus. |
| `docs/` | The picture on this page. |

## Arduino IDE settings

| Item | Value |
|---|---|
| Board | ESP32 Dev Module |
| Board package | esp32 by Espressif, 3.3.x or 4.0.0 |
| Partition Scheme | **Huge APP (3MB No OTA/1MB SPIFFS)**. Required. The default scheme is too small. |
| Library | TFT_eSPI by Bodmer, 2.5.43. No other library. |

Nothing in the TFT_eSPI library folder has to be edited. `tft_setup.h` in the sketch folder holds the display settings and takes the board values from `board.h`.

## Board (`board.h`)

Set the `FF_BOARD` line at the top of `board.h`, then compile and upload.

| `FF_BOARD` | Board | Panel | Backlight | Touch chip | Red LED |
|---|---|---|---|---|---|
| 0 (default) | ESP32-2432S028R, 2.8 in. CYD | ILI9341 | GPIO 21 | Own pins 25/32/39, CS 33 | GPIO 4 |
| 1 | Hosyond / LCDWiki 3.2 in. ESP32-32E, part E32R32P | ST7789P3 IPS | GPIO 27 | On the display bus 14/13/12, CS 33 | GPIO 22 |

- CYD with two USB sockets (ST7789 panel): keep `FF_BOARD 0` and set `FF_PANEL_ST7789 1` in the board 0 block.
- Red and blue exchanged: change `FF_PANEL_BGR` in the block of your board.
- Negative picture: Settings > Invert colours or change `FF_PANEL_INV_OFF`.
- On board 1 the touch chip is read through the TFT_eSPI library on the shared bus. GPIO 4 (audio amplifier enable) is held off.
- Each board stores its own touch setup. The first start on a new board opens the touch setup page.

## First start

1. The touch setup page asks for three taps on targets and one check tap. The result is stored.
2. To repeat it later: Settings > Touch setup. At start-up: press BOOT while the title is on screen. Do not hold BOOT while switching on or pressing RST. The ESP32 then starts its upload mode and the sketch does not run.
3. Internal flash storage is formatted on the first start. This takes a few seconds.

## Controls

| Where | Action | Result |
|---|---|---|
| Artwork | Tap | Sets the focal point and starts a colour wave |
| Artwork | Double tap | Zooms in at that point (Settings can assign next palette or next preset) |
| Artwork | Drag | Explore: move the view. Sculpt: change coefficients and warp. Paint Flow: steer phase and palette |
| Left edge | Vertical drag | Zoom |
| Right edge | Vertical drag | Colour rate and a numeric readout |
| Bottom edge | Short swipe inward | Quick Controls (two rows of six keys). Retracts after 3 s or on a swipe down |
| Artwork | Hold still for 5 s | Opens the menu of that mode. A ring near the stylus shows progress |

Quick Controls: Pal -, Pal +, Freeze/Animate, Reverse, Rate -, Rate +, Glide, Surge, Hybrid, Phase, Save, More.

Main menu: Create, Resume, RF Studio, Gallery, Clock, Scratchpad, Fractal game, Settings, About / Help. The rows A, B and Mixer open the generator console at that tab. A tap on the preview resumes the artwork.

The Help page on the device describes every control.

## Recursive Drift (the game)

A tube shooter in the manner of N2O. The ship flies down a tube whose wall is the fractal, stays at the bottom of the screen, and the tube turns around it. The tube fills the whole screen.

| Action | Result |
|---|---|
| Drag left or right | The tube turns under the ship. 350 pixels are one full turn (0.018 rad per pixel). Only the movement counts: the stylus may be lifted and put down anywhere |
| Stylus down | The ship fires up its lane |
| NOVA, bottom left | Fills with kills, lights and gates. A tap when it is full clears the tube |
| Key at the top right | Pause and game menu. A 5 s still hold in the top 30 pixels does the same |

| On the wall | Hits | Points | |
|---|---|---|---|
| Mite | 1 | 60 | Rows, columns, spirals and turning rings |
| Weaver | 2 | 100 | Slides sideways while it comes |
| Shell | 5 | 180 | Slow. Costs two shield cells |
| Spitter | 3 | 220 | Stops and fires. A bolt in the ship's lane can be shot down |
| Thorn (white star) | - | 35 | Cannot be shot. Turn away |
| Light | - | 25 | Rows of ten. A full row gives 500 |
| Shield cell, weapon pod, nitro | - | 100 | One cell back; two, then three shots; faster flight and double points for 6 s |
| Prism | - | 500 | Hypernode for 16 s: colours turned over, triple points, nothing can hurt the ship |
| Gate | - | 150 | A ring with one or two gaps. Missing the gap costs a cell |
| Warden | 38 and up | 1200 | Arrives after the flight time. Its core takes triple while it shines |

The ship has five shield cells. Eight kills in a row raise the multiplier (to x9); a hit sets it back to x1. A stage is the flight time (`GAME_STAGE_S`, 75 s), five gates and the warden. Speed, density and the warden grow with the stage; from stage 2 the tube also turns and sways by itself. Relaxed play (game menu) takes no shield cells and does not count for the high score. RF challenge seeds the waves from the networks around and sends more when the band is busy.

The look: a beat clock (`GAME_BPM`, 140) changes two things every bar: palette, colour flow, number of mirrored segments (2 to 16), twist, swirl, ribs, the width of the texture strip, sway, band count, an elastic warp or the shape of the pattern itself. Every fourth bar, at every gate, at the hypernode and when the warden arrives, the wall moves on to the next of 22 patterns (non-point presets of the composition engine, drawn again by the geometry task into a 160 x 120 texture). Rings of light run down the wall on each bar.

Flashes: never more than three in any second, then a second of rest. Their strength follows Settings > Safe flash limit. `GAME_STROBE 0` removes them.

Each cleared stage unlocks its pattern (game menu > Open a reward pattern): it opens as ordinary artwork, seen down a tube.

## Build switches (`config.h`)

| Switch | Default | Meaning |
|---|---|---|
| `FF_RF` | 1 | RF Studio and network time. 0 removes all radio code |
| `FF_BLE` | 1 | Bluetooth LE passive scanning |
| `FF_CLASSIC_BT` | 0 | Optional Classic Bluetooth inquiry (active scan, more memory) |
| `FF_SD` | 1 | Use a microSD card when present |
| `FF_SHOW_FPS` | 0 | Picture rate in the corner |
| `GAME_BPM` | 140 | Recursive Drift: beats per minute of the pulse and of the changes of look |
| `GAME_STROBE` | 1 | Recursive Drift: 0 removes the flashes |
| `GAME_STAGE_S` | 75 | Recursive Drift: seconds of flight before the warden arrives |

Pins, gesture timing and limits are in the same file.

## Storage

- Compositions, drawings and clock themes: folder `/ff` on the microSD card when present, otherwise on internal flash (about 0.9 MB with the Huge APP scheme).
- Exported pictures: `/ff/img/<name>.png`.
- A save is written to a temporary file, read back and only then put in place. The earlier file is kept until the new one is confirmed.

## Browser version (`web/`)

`web/site/index.html` runs the sketch in a web page. It is the same program as the PC simulator, compiled to WebAssembly: the unchanged sketch files plus a browser hardware layer (`web/hal_web.h`, `web/main.cpp`, `web/app.js`).

- Mouse or finger is the stylus. RST and BOOT keys are on the drawn board.
- Chrome and Edge build the picture up in steps as the board does. Other browsers compute each picture in one step.
- Wi-Fi and Bluetooth counts are invented and set by sliders. Free memory is a fixed figure. Speed is not the board's speed.
- To rebuild after changing the sketch: `pip install ziglang`, then `tools/build_web.sh`. `tools/test_web.py` plays it in headless Chrome (needs Playwright).

## Practical notes

### RF Studio

RF is not drawn as a spectrum. The board measures nearby 2.4 GHz activity and lets those measurements gently change the artwork. Wi-Fi sweeps and Bluetooth listening windows take turns on the ESP32's shared radio. RF Studio cannot detect 5 GHz or 6 GHz signals or every Bluetooth transmission.

#### How it works

1. **Listen:** Wi-Fi is swept passively at adjustable intervals of 3 to 8 seconds without joining a network. Bluetooth LE adverts are counted between sweeps. RF Studio does not retain network names, device addresses or packet contents.
2. **Measure:** the measurements become five signals. Use Calibrate baseline to set the current surroundings as a reference.
3. **Map:** each signal drives a property of the artwork. Choose the target in RF Studio > Mapping.
4. **Smooth:** changes fade in over about 3 seconds. Influence (default 60%) limits how far RF can pull a value from your own setting. If measurements become stale, the effect fades out.

| Measurement | Drives by default |
|---|---|
| Busiest Wi-Fi channel | Fold count |
| Number of Wi-Fi networks | Pattern density |
| BLE adverts per second | Speed of colour travel |
| Average signal level | Brightness |
| Wi-Fi/BLE balance | Mix ratio of the two layers |

Other targets include orientation, pattern family, palette richness, morph speed, pulse rate, depth and ripple size.

Two events also show directly. A sudden change in the BLE advert rate starts a wave of colour across the picture. A jump in signal level gives a short warp.

#### What you see in RF Studio

- Network count, busiest channel and dBm for Wi-Fi.
- Adverts per second, an estimated device count and dBm for BLE.
- A bar chart of networks per Wi-Fi channel, with the busiest bar highlighted.
- The age of the data and the current influence.

#### To use it

Set RF Studio > Radios to Wi-Fi, BLE or Both and turn RF response on. Switching Bluetooth on or off requires a restart; use Restart to apply radios in RF Studio.

- With Bluetooth enabled, Automatic artwork detail renders at 240 x 180 and scales to the full screen. Settings > Artwork detail lets you select another size.
- Classic Bluetooth inquiry is disabled by default. Set `FF_CLASSIC_BT 1` in `config.h` before compiling to add it to RF Studio.

In the browser version, counts are simulated and set by sliders. The radios have not yet been validated on physical hardware.

### Artwork, storage and clock

- Weighted blend uses an ordered dot pattern to mix the two layers.
- Exported PNGs are uncompressed: indexed pictures are about 79 KB and 24-bit pictures about 232 KB.
- Saved compositions use a binary recipe format, not JSON.
- Clock themes save the face, options and composition. Backlight level remains a device-wide setting.
