#!/usr/bin/env bash
# Run from any directory after the PlatformIO build has installed ArduinoJson.
set -euo pipefail

cd "$(dirname "$0")/.."
python3 station/test_boot.py
python3 station/test_power.py

headers=${ARDUINOJSON_INCLUDE:-.pio/libdeps/mqtt-weather/ArduinoJson/src}
if [[ ! -f "$headers/ArduinoJson.h" ]]; then
    echo "Run pio run first, or set ARDUINOJSON_INCLUDE to the ArduinoJson src directory." >&2
    exit 1
fi

scratch=$(mktemp -d)
trap 'rm -rf -- "$scratch"' EXIT
g++ -std=c++17 -Wall -Wextra -Werror -Iinclude -I"$headers" \
    station/test.cpp -o "$scratch/weather-test"
python3 station/publish.py --demo >"$scratch/demo.json"
"$scratch/weather-test" "$scratch/demo.json" "$scratch" Demo
