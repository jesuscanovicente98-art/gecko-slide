// SES V300 4.2": boot splash: white page, red and black bars, a yellow one, two lines of text (ble_splash_data.h, tools/make_splash42.py).
#include "ble_splash.h"
#include "ble_splash_data.h"

void splash_gen_line(int line, uint8_t *out)
{
  uint8_t bg = 0x55;                             // white
  if (line < 40) bg = 0xFF;                      // red
  else if (line >= 40 && line < 48) bg = 0xAA;   // yellow
  else if (line >= PANEL_LINES - 40) bg = 0x00;  // black
  for (int i = 0; i < PANEL_LINE_BYTES; i++) out[i] = bg;
  if (line < SPL_Y || line >= SPL_Y + SPL_H) return;
  const uint8_t *r = spl_bits + (line - SPL_Y) * (PANEL_PIX / 8);
  for (int x = 0; x < PANEL_PIX; x++) {
    if ((r[x >> 3] >> (7 - (x & 7))) & 1) out[x >> 2] &= (uint8_t)~(3u << (6 - 2 * (x & 3)));     // black
  }
}
