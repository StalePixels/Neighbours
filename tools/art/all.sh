#!/bin/sh
# Writes the map, paints every picture again, and writes the palettes and the masks.
set -e
cd "$(dirname "$0")/../.."
python3 -B tools/map/items.py
python3 -B tools/map/check.py
for p in scenery figures screens; do python3 -B tools/art/$p.py; done

split -b 16384 build/art/panel.bin build/art/panel
docker run --rm --user "$(id -u):$(id -g)" -v "$PWD:$PWD" -w "$PWD" z88dk/z88dk:latest sh -c \
    'z88dk-zx7 -f build/art/panelaa src/view/panel0.zx7 && z88dk-zx7 -f build/art/panelab src/view/panel1.zx7 &&
     z88dk-zx7 -f build/art/panelac src/view/panel2.zx7 && z88dk-zx7 -f build/art/logo.msk src/view/logo.zx7'
tools/masks.py palette tiles art/scenery/a.png
tools/masks.py palette things art/player/up0.png
tools/masks.py palette panel art/face/nobody.png
tools/masks.py palette loading art/loading/screen.png
tools/masks.py make
tools/masks.py check
