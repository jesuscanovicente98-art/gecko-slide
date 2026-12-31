// SES V300 4.2": boot splash picture, generated line by line.
#ifndef BLE_SPLASH_H
#define BLE_SPLASH_H

#include <stdint.h>

#define PANEL_LINES 300   // rows of the landscape picture
#define PANEL_PIX   400   // pixels per row
#define PANEL_LINE_BYTES 100

// out = one row, 2 bits per pixel, first pixel in the high bits: 00 black, 01 white, 10 yellow, 11 red.
void splash_gen_line(int line, uint8_t *out);

#endif
