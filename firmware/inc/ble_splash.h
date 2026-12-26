// SES V300 (not badge154): boot splash picture, generated line by line (no frame buffer needed).
#ifndef BLE_SPLASH_H
#define BLE_SPLASH_H

#include <stdint.h>

#define PANEL_LINES 296   // panel "lines" (the panel's long direction)
#define PANEL_PIX   152   // pixels per line
#define PANEL_LINE_BYTES 38

// Mapping of the landscape picture (u = column 0..295, v = row 0..151) onto panel lines (as in Epd266Y.cpp):
//   FPC end on the RIGHT (default): line = u,        pixel = 151 - v
//   FPC end on the LEFT:            line = 295 - u,  pixel = v          (define SPLASH_FPC_LEFT)
// out = 38 bytes of one line, 2 bits per pixel, first pixel in the high bits: 00 black, 01 white, 10 yellow, 11 red.
void splash_gen_line(int line, uint8_t *out);

#endif
