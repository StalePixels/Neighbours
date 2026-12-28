"""All colours, and what the programs that paint share.

A colour is three levels from 0 to 7. A ramp goes from dark to light. The tilemap has
groups of 16 colours; the sprites and Layer 2 have palettes of 256."""
import os
import sys

from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(ROOT, 'tools', 'map'))
from orig import MEM, rle, word  # noqa: E402,F401

ART = os.path.join(ROOT, 'art')
CLEAR = 227


def rgb(c):
    return tuple(v * 255 // 7 for v in c)


def bits(address, width_bytes, height):
    """Rows of 0 and 1 of a picture of the original."""
    return [[MEM[address + y * width_bytes + (x >> 3)] >> (7 - (x & 7)) & 1 for x in range(width_bytes * 8)] for y in range(height)]


class Palette:
    """256 colours with names for its ramps. `ramp('red')` gives their indexes."""

    def __init__(self, ramps, first=0):
        self.colours, self.at = [(0, 0, 0)] * 256, {}
        n = first
        for name, colours in ramps:
            self.at[name] = []
            for c in colours:
                if n == CLEAR:
                    n += 1
                self.colours[n] = c
                self.at[name].append(n)
                n += 1
        self.colours[CLEAR] = (7, 0, 7)

    def ramp(self, name):
        return self.at[name]

    def save(self, name, rows):
        im = Image.new('P', (len(rows[0]), len(rows)))
        im.putpalette([v for c in self.colours for v in rgb(c)])
        im.putdata([v for r in rows for v in r])
        path = os.path.join(ART, name + '.png')
        os.makedirs(os.path.dirname(path), exist_ok=True)
        im.save(path)


BLACK = [(0, 0, 0), (1, 1, 1), (2, 2, 2), (3, 3, 3)]
SKIN = [(3, 1, 1), (5, 3, 2), (6, 4, 3), (7, 5, 4), (7, 6, 5)]

THINGS = Palette([
    ('black', BLACK), ('skin', SKIN),
    ('red', [(2, 0, 0), (4, 0, 0), (6, 1, 0), (7, 2, 1), (7, 4, 3)]),
    ('orange', [(3, 1, 0), (5, 2, 0), (7, 3, 0), (7, 5, 1), (7, 6, 3)]),
    ('yellow', [(3, 2, 0), (5, 4, 0), (7, 6, 0), (7, 7, 2), (7, 7, 5)]),
    ('green', [(0, 1, 0), (0, 3, 1), (1, 5, 1), (3, 6, 2), (5, 7, 4)]),
    ('teal', [(0, 1, 2), (0, 3, 3), (1, 5, 5), (3, 6, 6), (5, 7, 7)]),
    ('blue', [(0, 0, 2), (0, 1, 4), (1, 3, 6), (2, 4, 7), (4, 6, 7)]),
    ('purple', [(1, 0, 2), (3, 0, 4), (4, 1, 6), (5, 3, 7), (6, 5, 7)]),
    ('pink', [(3, 0, 1), (5, 1, 3), (7, 2, 4), (7, 4, 5), (7, 6, 6)]),
    ('white', [(2, 2, 3), (4, 4, 4), (5, 5, 6), (6, 6, 7), (7, 7, 7)]),
    ('metal', [(1, 1, 2), (2, 2, 3), (4, 4, 5), (5, 5, 6), (7, 7, 7)]),
    ('brown', [(1, 1, 0), (2, 1, 0), (4, 2, 1), (5, 3, 1), (6, 4, 2)]),
    ('tan', [(2, 1, 0), (4, 2, 1), (6, 4, 2), (7, 5, 3), (7, 6, 4)]),
    ('blond', [(3, 2, 0), (5, 3, 1), (6, 5, 1), (7, 6, 2), (7, 7, 4)]),
])

# ---- the tilemap: groups of 16. Index 3 of a group is the transparent one and free. ----
FREE = (7, 0, 7)
ROADS = {'asphalt': [(2, 2, 2), (1, 1, 2), (3, 3, 3)], 'red': [(4, 2, 1), (3, 1, 0), (5, 3, 2)], 'sand': [(5, 4, 2), (4, 3, 1), (6, 5, 3)]}
ROAD = ROADS['asphalt'] + [FREE]
GRASS = [(0, 3, 0), (1, 4, 0), (2, 5, 1)]
PAVE = [(4, 4, 3), (5, 5, 4)]


def suburb(roof, wall):
    return ROAD + GRASS + PAVE + roof + wall + [(1, 2, 4), (6, 6, 6)]


GROUPS = [
    suburb([(4, 1, 0), (5, 2, 1), (6, 3, 2)], [(3, 1, 1), (5, 3, 2)]),
    suburb([(2, 3, 3), (3, 4, 5), (4, 5, 6)], [(4, 3, 2), (6, 5, 3)]),
    suburb([(1, 3, 2), (2, 4, 3), (3, 5, 4)], [(4, 3, 3), (6, 5, 5)]),
    suburb([(4, 2, 0), (6, 3, 0), (7, 5, 1)], [(3, 2, 1), (5, 4, 2)]),
    # 4 the posts: red, white, yellow, green
    ROAD + [(4, 0, 0), (7, 1, 0), (7, 4, 2), (5, 5, 5), (7, 7, 7), (6, 5, 0), (7, 7, 1), (0, 3, 0), (1, 6, 1), (4, 7, 3), (0, 0, 0), (3, 2, 1)],
    # 5 trees: leaves, trunk
    ROAD + GRASS + PAVE + [(0, 1, 0), (0, 2, 1), (1, 3, 1), (2, 5, 0), (4, 6, 1), (3, 2, 0), (5, 3, 1)],
    # 6 the bush: earth, scrub, a fence of wood
    ROAD + [(3, 3, 0), (4, 3, 0), (4, 4, 0), (5, 4, 1), (2, 2, 0), (3, 1, 0), (4, 2, 0), (5, 3, 1), (6, 4, 2), (7, 6, 4), (6, 2, 0), (1, 1, 0)],
    # 7 the field: long grass, flowers, a white fence
    ROAD + [(0, 2, 0), (1, 3, 0), (2, 4, 0), (3, 5, 0), (5, 6, 1), (7, 7, 2), (7, 7, 6), (7, 3, 3), (4, 4, 4), (6, 6, 5), (7, 7, 7), (1, 1, 1)],
    # 8 the barrels
    ROAD + [(0, 1, 3), (0, 2, 5), (1, 4, 7), (4, 6, 7), (5, 5, 5), (7, 7, 7), (3, 3, 3), (5, 1, 0), (7, 3, 0), (0, 0, 0), (1, 1, 1), (6, 6, 6)],
    # 9 the shrubs of the bush: group 5 on earth. No tile is painted in it: the program takes it.
    ROAD + [(4, 3, 0), (4, 4, 0), (5, 4, 1)] + PAVE + [(0, 1, 0), (0, 2, 0), (1, 3, 1), (2, 4, 1), (4, 5, 2), (3, 2, 0), (5, 3, 1)],
]
TILES = Palette([])
for n, g in enumerate(GROUPS):
    TILES.colours[n * 16:n * 16 + 16] = g
