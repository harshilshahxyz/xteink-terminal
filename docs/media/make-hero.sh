#!/usr/bin/env bash
# Builds docs/media/hero.gif (and web-installer/hero.gif) from real firmware
# frames: test/host/hero.cpp drives the firmware through its HTTP handlers and
# dumps each screen, then ImageMagick tints them like e-ink, frames them in a
# plain reader bezel and assembles the GIF. Needs g++, git and ImageMagick.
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
  hero.cpp "$GFX/Adafruit_GFX.cpp" -o .deps/hero
rm -rf out/hero && .deps/hero >/dev/null

IM=convert; command -v magick >/dev/null && IM="magick"
SW=600; SH=360; PAD=26           # screen size in the GIF, bezel width
BW=$((SW + 2*PAD)); BH=$((SH + 2*PAD)); MARGIN=18
OW=$((BW + 2*MARGIN)); OH=$((BH + 2*MARGIN))
T=out/hero/framed; mkdir -p "$T"
# Bezel: dark rounded body on the page background.
$IM -size ${OW}x${OH} xc:'#f4f3ef' -fill '#232323' \
  -draw "roundrectangle $MARGIN,$MARGIN $((MARGIN+BW-1)),$((MARGIN+BH-1)) 26,26" "$T/bezel.png"
ARGS=()
while read -r n ms; do
  $IM out/hero/$n.pgm -filter Triangle -resize ${SW}x${SH}! +level-colors '#1d1d1b','#e9e7e1' \
    "$T/bezel.png" +swap -geometry +$((MARGIN+PAD))+$((MARGIN+PAD)) -composite "$T/$n.png"
  ARGS+=(-delay $(( (ms + 5) / 10 )) "$T/$n.png")
done < out/hero/timing.txt
# One fixed palette, no dither: frames stay identical where the screen didn't
# change, so GIF frame optimization keeps the file small.
$IM -size 1x12 gradient:'#1d1d1b-#e9e7e1' \( -size 1x1 xc:'#232323' xc:'#f4f3ef' \) -append "$T/palette.png"
$IM "${ARGS[@]}" -loop 0 +dither -remap "$T/palette.png" -layers Optimize "$ROOT/docs/media/hero.gif"
cp "$ROOT/docs/media/hero.gif" "$ROOT/web-installer/hero.gif"
ls -l "$ROOT/docs/media/hero.gif"
