#!/bin/sh
# Chay tu thu muc pc_tools:  sh run_tests.sh
set -e
SK=../esp32_air_station
OUT="${TMPDIR:-/tmp}/air_station_test"
gcc -std=c99 -Wall -Wextra -Wconversion -I"$SK" -o "$OUT" tests/test_all.c \
    $SK/aqi.c $SK/pm_correct.c $SK/pms.c $SK/sht31.c $SK/api_json.c $SK/filter.c $SK/nowcast.c
"$OUT"
