#!/usr/bin/env bash
# Host test: compiles the real firmware (src/main.cpp) against small hardware
# stubs, drives it through the HTTP handlers, checks behavior, and renders each
# reader screen to out/*.png. No device needed. Requires g++ and git; ffmpeg or
# ImageMagick is optional (for PNG output; otherwise you get .pgm files).
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p .deps out
[ -d .deps/gfx ] || git clone -q --depth 1 --branch 1.13.0 https://github.com/adafruit/Adafruit-GFX-Library.git .deps/gfx
[ -d .deps/ajson ] || git clone -q --depth 1 --branch v7.4.3 https://github.com/bblanchon/ArduinoJson.git .deps/ajson
GFX=.deps/gfx; [ -f "$GFX/src/Adafruit_GFX.cpp" ] && GFX=$GFX/src
g++ -std=gnu++2a -O0 -g -Wall -Wno-unused -DARDUINO=10800 \
  -I stubs -I "$GFX" -I .deps/ajson/src \
  -DARDUINOJSON_ENABLE_ARDUINO_STRING=1 -DARDUINOJSON_ENABLE_ARDUINO_STREAM=0 \
  -DARDUINOJSON_ENABLE_ARDUINO_PRINT=0 -DARDUINOJSON_ENABLE_PROGMEM=0 \
  test.cpp "$GFX/Adafruit_GFX.cpp" -o .deps/hosttest
.deps/hosttest
for f in out/*.pgm; do
  if command -v ffmpeg >/dev/null; then ffmpeg -v error -y -i "$f" "${f%.pgm}.png" && rm "$f"
  elif command -v convert >/dev/null; then convert "$f" "${f%.pgm}.png" && rm "$f"; fi
done
echo "Screens rendered to $(pwd)/out"
