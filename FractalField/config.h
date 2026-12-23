// config.h - FRACTAL//FIELD: version, build switches and tunable numbers. Edit here, not in the other files.
// The board (display type and pins) is chosen in board.h.
#pragma once
#include "board.h"

#define FF_NAME    "FRACTAL//FIELD"
#define FF_VERSION "1.0.0"
#define FF_REV     "r5"         // revision of this sketch, shown in Settings beside the version
#define FF_AUTHOR  "Johannes Kohler"

#define SCREEN_W 320
#define SCREEN_H 240
#define TOUCH_Z_MIN 350     // pressure needed to count as a touch (raise if you get phantom taps)

// ---------------------------------------------------------------- build switches
#define FF_RF          1    // 1 = RF Studio (Wi-Fi and Bluetooth LE scanning). 0 = build without any radio code.
#define FF_BLE         1    // 1 = Bluetooth LE passive scanning. 0 = Wi-Fi only (saves about 90 KB of memory).
#define FF_CLASSIC_BT  0    // 1 = also offer the optional Classic Bluetooth inquiry (active, uses more memory).
#define FF_SD          1    // 1 = use a microSD card when one is present.
#define FF_SHOW_FPS    0    // 1 = picture rate in the corner of the artwork (also a Settings switch).

// ---------------------------------------------------------------- rendering
#define STRIP_H        12   // rows composed and sent to the display at a time
#define ITER_MAX      200   // upper limit of the iteration depth slider
#define POINT_BUDGET 110000 // points plotted for fern, dragon and attractor families
#define WORKER_STACK 6144   // bytes of stack for the geometry task
#define FIELD_SMOOTH 1      // 1 = a reduced artwork field (240x180, 160x120) is stretched to the screen with a blend, 0 = element doubling

// ---------------------------------------------------------------- gestures (pixels, milliseconds)
#define HOLD_MENU_MS   5000 // stationary hold that opens the menu (specification: five seconds)
#define HOLD_SHOW_MS    900 // the hold ring appears after this long
#define HOLD_TOL_PX       8 // movement that cancels a hold
#define DRAG_START_PX     8 // movement that turns a touch into a drag
#define TAP_MAX_MS      450
#define DOUBLE_TAP_MS   300
#define EDGE_LEFT_PX     24 // left edge strip: zoom
#define EDGE_RIGHT_PX    24 // right edge strip: colour rate
#define EDGE_BOTTOM_PX   16 // bottom edge strip: Quick Controls
#define DOCK_HIDE_MS   3000 // Quick Controls retract after this much inactivity

// ---------------------------------------------------------------- storage
#define FF_DIR        "/ff"         // folder for compositions, drawings, clock themes and game progress
#define FF_IMG_DIR    "/ff/img"     // exported PNG pictures
#define GALLERY_MAX   120           // entries listed in the Gallery
#define AUTOSAVE_MS   300000        // the running session is saved at most this often (and on leaving the artwork)

// ---------------------------------------------------------------- scratchpad
#define DRAW_MAX_PTS     2400
#define DRAW_MAX_STROKES  160
#define SRC_MAX_PTS       600       // simplified drawing kept inside a fractalized composition
#define DF_W 96                     // distance field of a drawing
#define DF_H 72

// ---------------------------------------------------------------- game
#define GAME_BPM 140                // Recursive Drift: beats per minute of the tunnel's pulse and its shifts
#define GAME_STROBE 1               // 1 = flashes at events (never more than three in a second), 0 = none
#define GAME_STAGE_S 75             // seconds of flight before the warden of a stage appears
