// What the firmware may use on the VUSION 2.6 BWRY (GU140) board. Everything is OFF until the pins have been verified on a real tag;
// a part that is off never touches its pins. (The host tests set these with -D.)
#ifndef BLE_BOARD_H
#define BLE_BOARD_H

// External SPI flash: PA0 CLK, PB0 MOSI, PA4 MISO, PA5 CS (on the V300 7.4" tag also PA6 supply, low = on: not handled yet).
// Off: no slides, the settings are lost at every restart, and the Bluetooth address and name are new at every restart.
#ifndef BOARD_HAS_FLASH
#define BOARD_HAS_FLASH 0
#endif

// NFC chip: PC5 supply, PD2 SDA, PD3 SCL, PA8 field detect.
// Off: no taps. Instead, power-up or the reset pin allows the dangerous commands (OTA, reboot) while the start-up window is open.
#ifndef BOARD_HAS_NFC
#define BOARD_HAS_NFC 0
#endif

// Panel high voltage. Off: an update reads chip ID and OTP, then ends with error 13; the DC/DC is never switched on.
#ifndef BOARD_PANEL_HV
#define BOARD_PANEL_HV 0
#endif

#endif
