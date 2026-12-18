#!/usr/bin/env bash
# Render a synthetic example with the firmware's own layout. Requires zlib.
set -euo pipefail
cd "$(dirname "$0")/.."
headers=${ARDUINOJSON_INCLUDE:-.pio/libdeps/mqtt-weather/ArduinoJson/src}
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
g++ -std=c++17 -Iinclude -I"$headers" station/test.cpp -o "$tmp/render"
g++ -std=c++17 station/png.cpp -lz -o "$tmp/png"
python3 -B - >"$tmp/demo.json" <<'PY'
from datetime import datetime, timezone
import json
from station.publish import example

ts = int(datetime(2025, 4, 1, 5, 0, tzinfo=timezone.utc).timestamp())
data = example(ts)
data.update(indoor_c=20.5, indoor_at=ts, solar_at=ts+13*3600, setting=True)
print(json.dumps(data))
PY
"$tmp/render" "$tmp/demo.json" "$tmp" DEMO
mkdir -p docs
"$tmp/png" < "$tmp/weather.ppm" > docs/display-nb.png
"$tmp/png" < "$tmp/weather-en.ppm" > docs/display.png
