#!/bin/sh
# Host test of the panel state machine (needs g++ or clang++). Run from the folder that contains this script.
set -e
cd "$(dirname "$0")"
build() { ${CXX:-g++} -std=gnu++17 -O1 -Wall -Wextra -Wno-unused-function -fpermissive "$@" -Ipanel_stubs -I../../firmware/inc panel_host_test.cpp; }
build -DBOARD_PANEL_HV=1 -o panel_host_test
./panel_host_test
echo "--- as shipped (ble_board.h): no high voltage"
build -o panel_host_test_nohv
./panel_host_test_nohv
