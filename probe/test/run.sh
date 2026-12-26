#!/bin/sh
# Host test of the probe (needs g++)
set -e
cd "$(dirname "$0")"
${CXX:-g++} -std=gnu++17 -O1 -Wall -Wextra -Wno-unused-function -fpermissive -I../../tests/host/panel_stubs -o probe_host_test probe_host_test.cpp
./probe_host_test
python3 ../decode.py probe_result.bin
