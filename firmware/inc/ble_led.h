// V300 4.2": front LED (fw 2.1). Pins as measured by sagacis/ShelfKit on the 7.4" V300: PB1 green, PB2 red, PB3 blue, PB4 white (high = on);
// they only light while PC7 toggles (charge pump, 5 kHz from TIMER0). Not verified on the 4.2" board. Touched only while a colour is on.
#ifndef BLE_LED_H
#define BLE_LED_H
#include <stdint.h>
#include <stdbool.h>
void led_show(uint8_t mask, uint8_t secs, bool blink);   // mask: 1 green, 2 red, 4 blue, 8 white; 0 or 0 s = off
void led_poll(void);                                     // main loop: blinking and switching off
bool led_busy(void);                                     // a colour is on: no deep sleep
#endif
