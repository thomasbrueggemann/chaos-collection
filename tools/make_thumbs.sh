#!/bin/zsh
# Level select pictures: the game draws each place (no HUD, a fixed camera behind the truck towards the first house) into
# assets/thumbs/1..6.png, which the build puts into the program. Run after the look of a place changed, then rebuild:
#   zsh tools/make_thumbs.sh build/chaos && cmake --build build
set -e
BIN=${1:-build/chaos}
ROOT=${0:A:h:h}
TMP=$(mktemp -d)
mkdir -p "$ROOT/assets/thumbs"
for SH in 1 2 3 4 5 6; do
  "$BIN" --config-dir "$TMP/cfg" --scene thumb --shift $SH --seed 3 --bots --width 960 --height 540 --screenshot-at 6 --out "$TMP/s$SH" >/dev/null 2>&1
  sips -z 270 480 "$TMP/s$SH/thumb_600.png" --out "$ROOT/assets/thumbs/$SH.png" >/dev/null
done
ls -la "$ROOT/assets/thumbs"
