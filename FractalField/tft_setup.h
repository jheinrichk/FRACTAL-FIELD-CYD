// tft_setup.h - display settings for the TFT_eSPI library.
// TFT_eSPI reads this file from the sketch folder in place of its own User_Setup.h, so nothing in the
// library folder has to be edited. Keep this file next to FractalField.ino.
// The board dependent values (panel type, colour order, backlight pin, touch wiring) come from board.h.
//
// FRACTAL//FIELD uses TFT_eSPI only to start the panel and to send finished pixel rows. All drawing,
// including the text, is done by the sketch (gfx.h), so no library fonts are loaded.
#ifndef FF_TFT_SETUP_H
#define FF_TFT_SETUP_H

#include "board.h"

#define USER_SETUP_INFO FF_BOARD_NAME " (FRACTAL//FIELD)"
#define DISABLE_ALL_LIBRARY_WARNINGS   // switches off the "TOUCH_CS pin not defined" compile warning

// ---- panel type (chosen in board.h) -------------------------------------------------------------
#if FF_PANEL_ST7789
  #define ST7789_DRIVER
  #if FF_PANEL_BGR
    #define TFT_RGB_ORDER TFT_BGR
  #else
    #define TFT_RGB_ORDER TFT_RGB
  #endif
  #if FF_PANEL_INV_OFF
    #define TFT_INVERSION_OFF
  #endif
#else
  #define ILI9341_2_DRIVER
#endif

#define TFT_WIDTH  240
#define TFT_HEIGHT 320

#define TFT_MISO 12
#define TFT_MOSI 13
#define TFT_SCLK 14
#define TFT_CS   15
#define TFT_DC    2
#define TFT_RST  -1
#define TFT_BL   PIN_TFT_BL
#define TFT_BACKLIGHT_ON HIGH
#define USE_HSPI_PORT             // display on HSPI. The microSD card uses VSPI.

// 40 MHz is safe on these boards. 55000000 gives a higher picture rate on most boards. If the picture
// shows sparkles or shifted colours go back to 40000000.
#define SPI_FREQUENCY       40000000
#define SPI_READ_FREQUENCY  16000000
#define SPI_TOUCH_FREQUENCY  2500000   // only used when the touch chip is on the display bus
#if FF_TOUCH_ON_TFT_BUS
  #define TOUCH_CS PIN_T_CS            // lets the library read the touch chip on the shared bus
#endif

// esp32 core 4.0.0 does not give TFT_eSPI 2.5.43 these two bus names. The values are the ones
// ESP-IDF itself uses for the ESP32. Cores that still define the names keep their own definition.
#ifndef HSPI_HOST
  #define HSPI_HOST SPI2_HOST
#endif
#ifndef VSPI_HOST
  #define VSPI_HOST SPI3_HOST
#endif

#endif
