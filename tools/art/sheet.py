#!/usr/bin/env python3
"""Makes build/sheets/GROUP.png: the pictures of a group, large, each beside the
original's, on a colour of the game. usage: sheet.py GROUP [columns [scale]]"""
import glob
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from look import ART, CLEAR, MEM, ROOT  # noqa: E402,F401
import json  # noqa: E402

from PIL import Image  # noqa: E402

group = sys.argv[1]
columns, scale = int(sys.argv[2]) if len(sys.argv) > 2 else 8, int(sys.argv[3]) if len(sys.argv) > 3 else 4
tables = json.load(open(os.path.join(ROOT, 'gfx', 'pictures.json')))
cells = []
for p in tables['pictures']:
    if not p['id'].startswith(group + '/'):
        continue
    im = Image.open(os.path.join(ART, p['id'] + '.png'))
    w, h = im.size
    a, k = int(p['address'], 16), w // 8
    out = Image.new('RGB', (w * 2 + 3, h + 2), (72, 72, 72))
    pal = im.getpalette()
    for y in range(h):
        for x in range(w):
            v = im.getpixel((x, y))
            if v != CLEAR:
                out.putpixel((x, y), tuple(pal[v * 3:v * 3 + 3]))
            if MEM[a + y * k + (x >> 3)] >> (7 - (x & 7)) & 1:
                out.putpixel((x + w + 1, y), (255, 255, 0))
    cells.append(out.resize((out.width * scale, out.height * scale), 0))
w, h = cells[0].size
sheet = Image.new('RGB', (columns * w, (len(cells) + columns - 1) // columns * h))
for n, c in enumerate(cells):
    sheet.paste(c, (n % columns * w, n // columns * h))
os.makedirs(os.path.join(ROOT, 'build', 'sheets'), exist_ok=True)
sheet.save(os.path.join(ROOT, 'build', 'sheets', group + '.png'))
