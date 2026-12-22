// board.h - which display board the sketch is built for. Change the FF_BOARD line, nothing else.
// Both config.h and tft_setup.h (the display settings read by the TFT_eSPI library) take their
// board dependent values from this file.
#ifndef FF_BOARD_H
#define FF_BOARD_H

#define FF_BOARD 0
//   0 = ESP32-2432S028R, the 2.8 in. "Cheap Yellow Display" (CYD)
//   1 = Hosyond / LCDWiki 3.2 in. ESP32-32E display, part E32R32P (ST7789P3 IPS, resistive touch)

#if FF_BOARD == 0
// ---------------------------------------------------------------- ESP32-2432S028R (CYD)
#define FF_BOARD_NAME        "ESP32-2432S028R"
#define FF_PANEL_ST7789      0     // 0 = ILI9341 panel (boards with one USB socket)
                                   // 1 = ST7789 panel (boards with two USB sockets)
#define FF_PANEL_BGR         1     // ST7789 only: 1 = blue-green-red colour order, 0 = red-green-blue
#define FF_PANEL_INV_OFF     1     // ST7789 only: 1 = switch the panel's colour inversion off at start
#define FF_TOUCH_ON_TFT_BUS  0     // the touch chip has its own pins
#define PIN_TFT_BL   21            // backlight
#define PIN_LED_R     4            // RGB LED, active LOW. Switched off at start.
#define PIN_LED_G    16
#define PIN_LED_B    17
#define PIN_AMP_EN   -1            // no amplifier enable pin
#define PIN_T_CLK    25            // XPT2046 touch, bit-banged so both hardware SPI buses stay free
#define PIN_T_MOSI   32
#define PIN_T_MISO   39
#define PIN_T_CS     33

#elif FF_BOARD == 1
// ---------------------------------------------------------------- Hosyond / LCDWiki 3.2 in. E32R32P
// Pin list from the LCDWiki page "3.2inch ESP32-32E Display". The display pins are the same as on
// the CYD. Different: panel type, backlight pin, red LED pin, and the touch chip is wired to the
// display's SPI bus (clock 14, data 13 and 12) with only its chip select (33) of its own.
#define FF_BOARD_NAME        "E32R32P 3.2in"
#define FF_PANEL_ST7789      1
#define FF_PANEL_BGR         0     // red and blue exchanged on your panel: set this to 1
#define FF_PANEL_INV_OFF     0     // IPS panel: inversion stays on. A negative picture: set this to 1
#define FF_TOUCH_ON_TFT_BUS  1     // touch chip on the display bus, read through the TFT_eSPI library
#define PIN_TFT_BL   27
#define PIN_LED_R    22
#define PIN_LED_G    16
#define PIN_LED_B    17
#define PIN_AMP_EN    4            // audio amplifier enable, active LOW. Held HIGH: amplifier off.
#define PIN_T_CS     33

#else
#error "board.h: FF_BOARD must be 0 (ESP32-2432S028R) or 1 (Hosyond / LCDWiki 3.2 in. E32R32P)."
#endif

// ---------------------------------------------------------------- the same on both boards
#define PIN_SD_CS     5            // microSD on the VSPI bus
#define PIN_SD_SCK   18
#define PIN_SD_MISO  19
#define PIN_SD_MOSI  23
#define PIN_BOOT      0            // press BOOT while the title is shown to redo the touch setup

#endif
