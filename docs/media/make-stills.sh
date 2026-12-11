#!/usr/bin/env bash
# Builds the reader pictures in docs/media/screens/ (saved notes, tasks, timer,
# menu, Edit menu, Light, Draw) from real firmware
# frames: test/host/stills.cpp drives the firmware through its HTTP handlers
# and dumps each screen. Needs g++, git and ImageMagick.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
HOST="$ROOT/native-firmware/x4pro-terminal/test/host"
cd "$HOST"
mkdir -p .deps
[ -d .deps/gfx ] || git clone -q --depth 1 --branch 1.13.0 https://github.com/adafruit/Adafruit-GFX-Library.git .deps/gfx
[ -d .deps/ajson ] || git clone -q --depth 1 --branch v7.4.3 https://github.com/bblanchon/ArduinoJson.git .deps/ajson
GFX=.deps/gfx; [ -f "$GFX/src/Adafruit_GFX.cpp" ] && GFX=$GFX/src
g++ -std=gnu++2a -O1 -w -DARDUINO=10800 -I stubs -I "$GFX" -I .deps/ajson/src \
  -DARDUINOJSON_ENABLE_ARDUINO_STRING=1 -DARDUINOJSON_ENABLE_ARDUINO_STREAM=0 \
  -DARDUINOJSON_ENABLE_ARDUINO_PRINT=0 -DARDUINOJSON_ENABLE_PROGMEM=0 \
  stills.cpp "$GFX/Adafruit_GFX.cpp" -o .deps/stills
rm -rf out/stills && .deps/stills >/dev/null
IM=convert; command -v magick >/dev/null && IM="magick"
for n in notes-save notes-saved all-notes tasks timer-presets timer menu menu-edit light draw; do
  $IM "out/stills/$n.pgm" -colorspace Gray "PNG8:$ROOT/docs/media/screens/$n.png"
done
ls -l "$ROOT"/docs/media/screens/{notes-save,notes-saved,all-notes,tasks,timer-presets,timer,menu,menu-edit,light,draw}.png
