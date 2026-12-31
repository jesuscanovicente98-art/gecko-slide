#!/bin/sh
# Host test of the advertising loop (app.c). Run from the folder that contains this script.
set -e
cd "$(dirname "$0")"
${CC:-gcc} -O1 -Wall -Wextra -Wno-missing-field-initializers -Iadv_stubs -I../../firmware/inc -o adv_host_test adv_host_test.c
./adv_host_test
