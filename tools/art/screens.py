#!/usr/bin/env python3
"""Paints what is on Layer 2: the room with the TVs, which is wholly this game's own, the
logo, the faces, and the loading screen.

It writes art/face/*.png and art/loading/screen.png, whose masks tools/masks.py makes,
and build/art/panel.bin, the 256 x 192 pixels of the room, and build/art/logo.msk, the mask of the
logo. The original packs its logo, so tools/masks.py cannot make that one."""
import os

from PIL import Image

from look import ART, BLACK, CLEAR, MEM, ROOT, Palette, bits, rgb, rle

HOLE = CLEAR                                # the glass of the large TV: the tilemap is behind it

PANEL = Palette([
    ('black', BLACK),
    ('skin', [(3, 1, 1), (4, 2, 1), (5, 3, 2), (6, 4, 3), (7, 5, 4), (7, 6, 5)]),
    ('brown', [(1, 0, 0), (2, 1, 0), (3, 2, 1), (4, 3, 1), (5, 4, 2)]),
    ('ginger', [(2, 1, 0), (4, 1, 0), (5, 2, 0), (6, 3, 1), (7, 5, 2)]),
    ('blond', [(3, 2, 0), (5, 3, 1), (6, 5, 1), (7, 6, 2), (7, 7, 4)]),
    ('dark', [(0, 0, 0), (1, 0, 1), (1, 1, 2), (2, 2, 3), (3, 3, 4)]),
    ('blue', [(0, 0, 2), (0, 1, 3), (0, 2, 5), (1, 3, 6), (3, 5, 7)]),
    ('lips', [(4, 0, 1), (6, 1, 2)]),
    ('white', [(4, 4, 4), (5, 5, 5), (6, 6, 6), (7, 7, 7)]),
    ('wall', [(1, 2, 3), (1, 3, 3), (2, 3, 4), (2, 4, 4)]),
    ('case', [(1, 1, 1), (2, 2, 2), (3, 3, 3), (4, 4, 4), (5, 5, 5)]),
    ('wood', [(2, 1, 0), (3, 1, 0), (4, 2, 1), (5, 3, 1), (6, 4, 2)]),
    ('sand', [(5, 3, 0), (6, 4, 1), (7, 5, 1), (7, 6, 3)]),
    ('leaf', [(0, 2, 0), (1, 4, 1), (3, 6, 1)]),
    ('gold', [(4, 3, 0), (6, 4, 0), (7, 6, 0), (7, 7, 3)]),
    ('red', [(4, 0, 0), (7, 1, 0)]),
    ('text', [(7, 7, 7), (5, 7, 7), (3, 7, 7), (2, 6, 7), (1, 5, 7), (0, 5, 5), (0, 6, 3), (0, 5, 1)]),
])
# The logo has 128 to 159. The same colours, dark, are 32 after them: the energy that is gone.
LOGO = [(0, 4, 7), (1, 5, 7), (2, 6, 7), (3, 6, 7), (4, 7, 7), (5, 7, 7),                       # the sky, down
        (0, 3, 0), (0, 4, 0), (0, 5, 0), (1, 6, 0), (3, 7, 1), (0, 2, 0),                       # the letters, up; 11: their edge
        (7, 7, 5), (7, 7, 0), (7, 6, 0), (7, 5, 0), (6, 4, 0),                                  # the line around them, down
        (6, 6, 6), (0, 0, 0)]
SKY, LETTER, LINE, FRAME = 128, 134, 140, 145
for n, c in enumerate(LOGO):
    PANEL.colours[128 + n] = c
    PANEL.colours[160 + n] = tuple(v // 3 for v in c)


# ---- the logo ----
def outside(b):
    """What is black and joined to the frame's inside: the sky behind the letters."""
    h, w = len(b), len(b[0])
    seen, todo = set(), [(x, y) for y in range(2, h) for x in range(2, w) if y in (2, h - 1) or x in (2, w - 1)]
    while todo:
        x, y = todo.pop()
        if (x, y) in seen or not (2 <= x < w and 2 <= y < h) or b[y][x]:
            continue
        seen.add((x, y))
        todo += [(x - 1, y), (x + 1, y), (x, y - 1), (x, y + 1)]
    return seen


def logo_bits():
    raw, _ = rle(0x8D14)
    return [[raw[y * 24 + (x >> 3)] >> (7 - (x & 7)) & 1 for x in range(192)] for y in range(40)]


def logo():
    b = logo_bits()
    sky = outside(b)
    out = []
    for y in range(40):
        row = []
        for x in range(192):
            if y == 0 or x == 0 or b[y][x] and (y < 2 or x < 2) or (y < 2 or x < 2):
                row.append(FRAME if b[y][x] else FRAME + 1)
            elif b[y][x]:
                row.append(LINE + min(4, y // 8))
            elif (x, y) in sky:
                row.append(SKY + min(5, y // 7))
            else:
                near = sum(1 for i, j in ((-1, 0), (1, 0), (0, -1), (0, 1)) if 0 <= x + i < 192 and 0 <= y + j < 40 and b[y + j][x + i])
                small = near >= 3
                row.append(LINE + 3 if small else LETTER + (5 if b[min(39, y + 1)][x] else 4 if b[y - 1][x] else max(0, 3 - y // 12)))
        out.append(row)
    return out, b


# ---- the faces ----
HAIR = {'face0': 'blond', 'face1': 'brown', 'face2': 'ginger', 'face3': 'brown', 'player': 'dark'}
#          centre x, y and half width, half height of the face; the first row of the clothes; their colour
SHAPE = {'face0': (19, 16, 9, 13, 28, 'blue'), 'face1': (22, 16, 10, 14, 28, 'blue'), 'face2': (18, 16, 9, 14, 28, 'gold'),
         'face3': (19, 18, 10, 14, 26, 'wall'), 'player': (20, 16, 12, 15, 28, 'red')}


def face(name, address):
    b = bits(address, 5, 32)
    cx, cy, rx, ry, neck, clothes = SHAPE[name]
    hair, skin, cloth = PANEL.ramp(HAIR[name]), PANEL.ramp('skin'), PANEL.ramp(clothes)
    glass = PANEL.ramp('black')
    out = []
    for y in range(32):
        row = []
        for x in range(40):
            near = [b[j][i] for j in range(max(0, y - 1), min(32, y + 2)) for i in range(max(0, x - 1), min(40, x + 2))]
            light = sum(near) / len(near)
            v = b[y][x]
            in_face = ((x - cx) / rx) ** 2 + ((y - cy) / ry) ** 2 <= 1
            if not v and light < 0.12 and not in_face:
                back = PANEL.ramp('blue')
                c = back[1 + (y > 10) + (y > 21)]
            elif y >= neck and not (abs(x - cx) < 6 and y < neck + 2):
                c = cloth[min(len(cloth) - 1, int(light * len(cloth)))] if v else cloth[0]
            elif in_face:
                mouth = abs(x - cx) < 6 and cy + 4 <= y <= cy + 9
                if name == 'player' and 7 <= y <= 14 and not v:
                    c = glass[0] if (x + y) % 9 else glass[3]
                elif v:
                    c = skin[5 if light > 0.95 and x < cx else 4 if light > 0.8 else 3 if light > 0.6 else 2]
                elif mouth and light < 0.75:
                    c = PANEL.ramp('lips')[1 if y % 3 else 0]
                elif light > 0.4 and light < 0.65 and y > cy - 2:
                    c = skin[3]                                     # the dots of a cheek
                else:
                    c = skin[1] if light > 0.4 else skin[0]
            else:
                c = hair[min(4, 1 + int(light * 4))] if v else hair[0 if light < 0.45 else 1]
            row.append(c)
        out.append(row)
    PANEL.save('face/' + name, out)


def nobody():
    """The sign on a small TV without a face, in gold on blue."""
    b = bits(0xC260, 5, 32)
    gold, back = PANEL.ramp('gold'), PANEL.ramp('blue')
    out = []
    for y in range(32):
        out.append([(gold[3 if y in (0, 3, 14, 15, 24, 25) else 2 if y < 16 or 24 <= y < 28 else 1] if b[y][x] else back[2 if y < 12 else 1 if y < 24 else 0]) for x in range(40)])
    PANEL.save('face/nobody', out)


# ---- the room ----
SMALL = {       # letters of 3 x 5 for the labels
    'A': '757 5', 'C': '7447', 'S': '74717', 'O': '75557', 'R': '65655', 'E': '74647', 'H': '55755', 'I': '72227', 'P': '75744', 'T': '72222', 'N': '57755', 'L': '44447', '-': '00700',
}
SMALL['A'], SMALL['C'] = '75755', '74447'


class Canvas:
    def __init__(self, w, h, c):
        self.w, self.h, self.p = w, h, [[c] * w for _ in range(h)]

    def box(self, x, y, w, h, c):
        for j in range(max(0, y), min(self.h, y + h)):
            for i in range(max(0, x), min(self.w, x + w)):
                self.p[j][i] = c

    def round(self, x, y, w, h, c, r=2):
        cut = {2: (2, 1), 3: (3, 2, 1), 1: (1,)}[r]
        for j in range(h):
            k = cut[j] if j < len(cut) else cut[h - 1 - j] if h - 1 - j < len(cut) else 0
            self.box(x + k, y + j, w - 2 * k, 1, c)

    def text(self, x, y, s, c, shade=None):
        for ch in s:
            if ch in SMALL:
                for j, row in enumerate(SMALL[ch]):
                    for i in range(3):
                        if int(row) >> (2 - i) & 1:
                            if shade is not None:
                                self.p[y + j + 1][x + i + 1] = shade
                            self.p[y + j][x + i] = c
            x += 4


# Australia and Tasmania, as the left and right end of each row, on 48 x 34.
LAND = [(22, 25, 38, 39), (19, 27, 37, 39), (17, 28, 37, 40), (15, 27, 37, 40), (14, 26, 36, 40), (12, 26, 35, 41), (10, 27, 34, 42), (8, 42), (6, 43), (4, 44), (3, 45), (2, 46), (2, 46),
        (2, 47), (2, 47), (3, 47), (3, 47), (4, 47), (4, 47), (5, 46), (5, 46), (6, 46), (6, 20, 25, 45), (6, 17, 28, 45), (6, 13, 30, 44), (7, 11, 32, 43), (34, 42), (36, 41), (0, -1), (0, -1),
        (38, 41), (38, 41), (39, 40)]


def room():
    wall, case, wood, black = (PANEL.ramp(n) for n in ('wall', 'case', 'wood', 'black'))
    c = Canvas(256, 192, wall[1])
    for x in range(0, 256, 16):                                     # wallpaper
        c.box(x, 0, 8, 192, wall[2])
        c.box(x + 3, 0, 2, 192, wall[3])
        c.box(x + 11, 0, 2, 192, wall[0])
    c.box(0, 0, 256, 9, black[1])                                   # the line of the scores
    c.box(0, 9, 256, 1, black[0])
    # The large TV.
    c.round(56, 10, 194, 140, black[0], 3)
    c.round(57, 11, 192, 138, wood[2], 3)
    for y in range(13, 148):                                        # grain
        for x in range(58, 248):
            if (y * 7 + (x // 23) * 5 + (x // 9 + y) // 11) % 9 == 0:
                c.p[y][x] = wood[1]
    c.box(60, 11, 186, 1, wood[4])
    c.round(61, 13, 182, 134, black[0], 3)
    c.round(62, 14, 180, 132, case[1], 2)
    c.box(63, 15, 178, 1, case[3])
    c.box(63, 15, 1, 129, case[2])
    c.box(64, 16, 176, 128, HOLE)
    for y in range(24, 136, 3):                                     # the loudspeaker
        c.box(244, y, 3, 1, black[0])
    c.box(140, 146, 16, 1, wood[4])
    c.box(228, 146, 3, 2, PANEL.ramp('red')[1])
    # The small TVs.
    for n in range(3):
        y = 11 + 48 * n
        c.round(1, y, 53, 44, black[0], 2)
        c.round(2, y + 1, 51, 42, case[2], 2)
        c.box(4, y + 1, 47, 1, case[4])
        c.box(4, y + 42, 47, 1, case[1])
        c.round(6, y + 3, 44, 36, black[0], 2)
        c.box(8, y + 5, 40, 32, black[0])
        c.box(20, y + 40, 12, 1, black[0])
        c.box(42, y + 40, 2, 1, PANEL.ramp('leaf')[2])
        c.box(46, y + 40, 2, 1, PANEL.ramp('red')[1])
        c.box(8, y + 44, 6, 2, black[0])
        c.box(41, y + 44, 6, 2, black[0])
    # The map, with the place and the lap.
    sand, leaf = PANEL.ramp('sand'), PANEL.ramp('leaf')
    for j, ends in enumerate(LAND):
        for k in range(0, len(ends), 2):
            a, b = ends[k], ends[k + 1]
            for x in range(a, b + 1):
                edge = x - a < 2 or b - x < 2 or j == 0
                dry = (x - 20) ** 2 / 200 + (j - 13) ** 2 / 60 < 1
                c.p[156 + j][x + 4] = leaf[1] if edge and x > 24 else sand[0] if edge else sand[2] if dry else sand[1]
            for x in range(a + 1, b + 2):
                if j + 1 < len(LAND) and 157 + j < 192 and c.p[157 + j][x + 4] in wall:
                    c.p[157 + j][x + 4] = black[0]
    c.text(10, 164, 'POSITION', black[0])
    c.text(15, 174, 'LAP', black[0])
    # The logo is at 56, 152.
    c.box(54, 150, 196, 42, black[0])
    text = PANEL.ramp('text')
    c.text(8, 2, 'SCORE', text[2], black[0])
    c.text(164, 2, 'HI-SCORE', text[2], black[0])
    return c.p


# ---- the loading screen ----
def loading():
    with open(os.path.join(ROOT, 'original', 'Neighbours.dsk'), 'rb') as f:
        raw = f.read()
    from orig import FILES
    d = bytes(raw[p] for p in FILES['SCREEN'][0])
    b = [[d[(y & 0xC0) << 5 | (y & 7) << 8 | (y & 0x38) << 2 | x >> 3] >> (7 - (x & 7)) & 1 for x in range(256)] for y in range(192)]
    attr = [[d[6144 + (y >> 3) * 32 + (x >> 3)] for x in range(256)] for y in range(192)]
    colours, out = [], []

    def put(c):
        if c not in colours:
            colours.append(c)
        return c

    def mix(p, q, k):
        return tuple(int(round(u + (v - u) * k)) for u, v in zip(p, q))

    def ramp(points, k):
        k = max(0, min(0.9999, k)) * (len(points) - 1)
        return mix(points[int(k)], points[int(k) + 1], k - int(k))

    # The picture's own colour for each colour of the Spectrum, by the row.
    def hue(n, x, y):
        k = y / 191
        if n == 5:
            return ramp([(0, 3, 7), (1, 4, 7), (3, 6, 7), (5, 7, 7)], y / 100)
        if n == 4:
            return ramp([(1, 6, 0), (0, 5, 0), (0, 4, 0)], (y % 48) / 47) if y < 60 else ramp([(2, 5, 1), (1, 5, 0), (0, 4, 0)], (y - 76) / 115)
        if n == 6:
            return ramp([(7, 7, 4), (7, 7, 0), (7, 5, 0)], y / 66) if y < 66 else ramp([(7, 6, 3), (7, 5, 2), (6, 4, 1)], (y - 80) / 64)
        if n == 2:
            return ramp([(6, 2, 1), (4, 1, 0)], (y - 110) / 40) if y < 150 else ramp([(7, 1, 0), (5, 0, 0)], (y - 160) / 24)
        if n == 7:
            return ramp([(7, 7, 7), (6, 6, 5), (7, 7, 6)], (y - 95) / 90)
        if n == 0:
            return (2, 2, 2) if x > 150 and y > 120 else (0, 0, 0) if y < 60 else (0, 0, 1)
        if n == 1:
            return (0, 1, 6)
        return (6, 1, 5)

    # Around the logo the cells have its green where the sky is.
    sky, todo = set(), [(0, 0), (255, 0)]
    while todo:
        x, y = todo.pop()
        if (x, y) in sky or not (0 <= x < 256 and 0 <= y < 68) or (attr[y][x] & 7 if b[y][x] else attr[y][x] >> 3 & 7) == 6:
            continue
        sky.add((x, y))
        todo += [(x - 1, y), (x + 1, y), (x, y - 1), (x, y + 1)]
    for y in range(192):
        row = []
        for x in range(256):
            a, v = attr[y][x], b[y][x]
            if (x, y) in sky:
                row.append(put(hue(5, x, y)))
                continue
            ink, paper = hue(a & 7, x, y), hue(a >> 3 & 7, x, y)
            near = [b[j][i] for j in range(max(0, y - 1), min(192, y + 2)) for i in range(max(0, x - 1), min(256, x + 2)) if attr[j][i] == a]
            light = sum(near) / len(near)
            side = [b[j][i] for i, j in ((x - 1, y), (x + 1, y), (x, y - 1), (x, y + 1)) if 0 <= i < 256 and 0 <= j < 192]
            dots = sum(s != v for s in side) >= 3 and 0.3 < light < 0.7
            c = mix(paper, ink, 0.5) if dots else ink if v else paper
            # Light on leaves: from above.
            if (a & 7) == 4 and 76 < y < 150 and not dots and (a >> 3 & 7) == 0:
                up = b[y - 1][x]
                c = ((3, 6, 1) if not up else (1, 5, 0)) if v else ((0, 2, 0) if not up else (0, 1, 0))
            row.append(put(c))
        out.append(row)
    pal = Palette([('all', colours)])
    at = {c: pal.ramp('all')[n] for n, c in enumerate(colours)}
    assert len(colours) < 255
    pal.save('loading/screen', [[at[c] for c in r] for r in out])


def main():
    os.makedirs(os.path.join(ROOT, 'build', 'art'), exist_ok=True)
    painted, b = logo()
    with open(os.path.join(ROOT, 'build', 'art', 'logo.msk'), 'wb') as f:
        f.write(bytes(c ^ (255 if v else 0) for r, s in zip(painted, b) for c, v in zip(r, s)))
    for n, name in enumerate(SHAPE):
        face(name, 0x7FE5 + 160 * n)
    nobody()
    rows = room()
    with open(os.path.join(ROOT, 'build', 'art', 'panel.bin'), 'wb') as f:
        f.write(bytes(v for r in rows for v in r))
    with open(os.path.join(ROOT, 'src', 'view', 'inks.h'), 'w') as f:
        f.write('/* The colours of Layer 2 that the program draws with. Written by tools/art/screens.py. */\n#ifndef INKS_H\n#define INKS_H\n\n')
        for name, c in (('BLACK', PANEL.ramp('black')[0]), ('BAR', PANEL.ramp('black')[1]), ('GOLD', PANEL.ramp('gold')[2]), ('WHITE', PANEL.ramp('text')[0]),
                        ('TEXT', PANEL.ramp('text')[0]), ('LOGO_GONE', 32)):
            f.write('#define HUE_%-10s %d\n' % (name, c))
        f.write('\n#endif\n')
    loading()
    # The whole picture, to look at.
    im = Image.new('P', (256, 192))
    im.putpalette([v for c in PANEL.colours for v in rgb(c)])
    for y in range(40):
        rows[152 + y][56:248] = painted[y]
    im.putdata([v for r in rows for v in r])
    for n, name in enumerate(('player', 'face0', 'nobody')):
        im.paste(Image.open(os.path.join(ART, 'face', name + '.png')), (8, 16 + 48 * n))
    os.makedirs(os.path.join(ROOT, 'build', 'sheets'), exist_ok=True)
    im.convert('RGB').resize((1024, 768), 0).save(os.path.join(ROOT, 'build', 'sheets', 'room.png'))


if __name__ == '__main__':
    main()
