// FRACTAL//FIELD  v1.0.0   An instrument for living fractals
// Developed by Johannes Kohler. Interactive fractal instrument for the ESP32 Cheap Yellow Display.
//
// Display board: set FF_BOARD in board.h (0 = ESP32-2432S028R CYD, 1 = Hosyond / LCDWiki 3.2 in. E32R32P)
// Board:      Tools > Board > ESP32 Dev Module (esp32 core 3.3.x or 4.0.0)
// Partition:  Tools > Partition Scheme > Huge APP (3MB No OTA/1MB SPIFFS)    <- needed
// Library:    TFT_eSPI by Bodmer 2.5.43. Nothing in the library folder has to be edited:
//             tft_setup.h in this folder holds the display settings.
//
// Files:  board.h      which display board: panel type, colour order, pins
//         config.h     version, build switches and tunable numbers
//         tft_setup.h  display settings for TFT_eSPI (takes the board values from board.h)
//         hal.h        display transport, touch chip, storage, clock, geometry task, radios
//         fmath.h      fast maths          fonts.h    anti-aliased fonts (generated)
//         gfx.h        the sketch's own drawing code (everything is composed in strips)
//         fractal.h    pattern families and coordinate transforms
//         scene.h      a composition: slots, mixer, palettes, motion, 29 presets
//         render.h     index field, geometry task, palette animation, field to screen
//         drawing.h    stylus strokes and their distance field
//         store.h      saved files, Gallery index, PNG export
//         touch.h      stylus input       ui.h       keys, sheets, keyboard, dialogs
//         settings.h   device settings    rf.h       RF Studio engine
//         canvas.h     full-screen artwork: gestures and Quick Controls
//         props.h      every adjustable value as a numbered property
//         clock.h      fractal clock      scratch.h  scratchpad and Fractalize
//         game.h       Recursive Drift, the tube shooter       app.h   menus, pages and the main loop
#include "config.h"
#include "hal.h"
#include "gfx.h"
#include "render.h"
#include "app.h"

void setup() { appBegin(); }
void loop() { appLoop(); }
