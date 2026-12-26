#!/bin/sh
# Host test of the firmware logic as shipped in ble_board.h: no external flash, no NFC (needs g++; the C sources are built as C++ for the GPIO model).
set -e
cd "$(dirname "$0")"
S=../../firmware/src
${CXX:-g++} -std=gnu++17 -O1 -DBATT_HOST -Wall -Wextra -Wno-unused-function -fpermissive -Islide_stubs -Ipanel_stubs -I../../firmware/inc -o noflash_host_test \
  -x c++ noflash_host_test.cpp $S/ble_slide.c $S/ble_batt.c $S/ble_up.c $S/ble_flash.c $S/ble_nfc.c $S/ble_acc.c $S/ble_ctl.c
./noflash_host_test
