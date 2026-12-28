#!/usr/bin/env python3
"""Paints the tiles of the tracks: art/scenery/a, b and c, 32 tiles each.

A tile is painted from the original's bits. MATTER says what they mean in it: what is
white, and what is black. A chequered part is grass everywhere. One 8 x 8 cell has the
colours of one group."""
from look import CLEAR, TILES, bits

SUBURB, POST, TREE, BUSH, FIELD, BARREL = 0, 4, 5, 6, 7, 8


def noise(x, y, n=0):
    v = (x * 7919 + y * 104729 + n * 1299709 + x * y * 31) & 0xFFFFFF
    return (v ^ v >> 7 ^ v >> 13) % 100


def road(x, y):
    v = noise(x, y, 3)
    return 1 if v < 7 else 2 if v > 94 else 0


def grass(x, y):
    v = noise(x, y, 5)
    return 4 if v < 16 else 6 if v > 86 else 5


def chequer(b, x, y):
    """A pixel of the grass: it differs from the ones beside it."""
    same = near = 0
    for i, j in ((-1, 0), (1, 0), (0, -1), (0, 1)):
        if 0 <= x + i < 16 and 0 <= y + j < 16:
            near += 1
            same += b[y + j][x + i] == b[y][x]
    diagonal = [b[y + j][x + i] == b[y][x] for i in (-1, 1) for j in (-1, 1) if 0 <= x + i < 16 and 0 <= y + j < 16]
    return same <= near // 3 and sum(diagonal) * 2 >= len(diagonal)


def wide(b, x, y, value=0):
    """A pixel of a surface, not of a line: a square of 2 x 2 has it."""
    for i in (-1, 0):
        for j in (-1, 0):
            c = [(x + i + k, y + j + m) for k in (0, 1) for m in (0, 1)]
            if all(0 <= u < 16 and 0 <= v < 16 and b[v][u] == value for u, v in c):
                return True
    return False


ROOF, WALL, SIDE, KERB = 'roof', 'wall', 'side', 'kerb'
MATTER = {}
for t in (0x1B, 0x1C, 0x26, 0x24, 0x2B, 0x23, 0x25, 0x2C, 0x2F, 0x30, 0x34, 0x2E, 0x46, 0x47):
    MATTER[t] = (ROOF, ROOF)
for t in (0x1D, 0x2D, 0x31, 0x32, 0x3D):
    MATTER[t] = (ROOF, SIDE)
for t in (0x1E, 0x28):
    MATTER[t] = (WALL, WALL)
for t in (0x1F, 0x20, 0x27, 0x29, 0x33, 0x35):
    MATTER[t] = (SIDE, SIDE)
for t in (0x06, 0x07, 0x09, 0x0A, 0x0B, 0x0C, 0x21, 0x22, 0x2A, 0x3E, 0x3F, 0x40, 0x42, 0x45, 0x50):
    MATTER[t] = (KERB, 'road')


# The tiles with grass in them, beside the trees. In a side wall it is only below a slope.
LAWN = (0x21, 0x22, 0x23, 0x2A, 0x2B, 0x2E, 0x46, 0x47, 0x50)
LAWN_LOW = (0x1F, 0x20, 0x29, 0x35)


def suburb(t, b):
    white, black = MATTER[t]
    out = [[0] * 16 for _ in range(16)]
    for y in range(16):
        for x in range(16):
            v = b[y][x]
            if t == 0x2A or (chequer(b, x, y) and (t in LAWN or (t in LAWN_LOW and x + y > 15))):
                c = grass(x, y)
            elif t == 0x28:                                 # a window over bricks
                if y < 11:
                    c = 15 if v else 14
                    if not v and x == 8:
                        c = 15
                    elif not v and y < 3:
                        c = 12                              # the shade of the frame
                    elif not v and (x + y) in (9, 10, 17, 18) and 3 < y < 8:
                        c = 8
                else:
                    c = 12 if v else 13
            elif white == WALL:                             # bricks: light joints in the original
                c = 12 if v else 13
                if not v and noise(x // 4, y // 4, 9) > 78:
                    c = 12
            elif white == SIDE:
                c = 12 if not v else 13
            elif white == ROOF:
                if v:
                    if t in (0x2F, 0x34, 0x2E, 0x30) and wide(b, x, y, 1):
                        c = 11 if y % 4 else 10
                    elif t in (0x24, 0x2B, 0x23):
                        c = 11 if b[y - 1][x] == 0 and y else 10
                    else:
                        c = 10
                elif black == SIDE and (wide(b, x, y) or (t == 0x1D and x + y > 22) or (t == 0x2D and x + y > 12)):
                    c = 12
                else:
                    c = 9
                if black == SIDE and v and not wide(b, x, y, 1) and (x + y > 20 or t == 0x32):
                    c = 13
            else:
                if v:
                    c = 8 if noise(x, y, 2) > 12 else 7
                elif wide(b, x, y):
                    c = road(x, y)
                else:
                    c = 7
                    if y >= 13 and t in (0x40, 0x45, 0x3F, 0x3E, 0x06):
                        c = 1
            out[y][x] = c
    return [[c + SUBURB * 16 for c in r] for r in out]


def tree(t, b):
    """Leaves in light from the top left, on grass. The original draws them in black and
    white patches with a dark edge."""
    out = []
    for y in range(16):
        r = []
        for x in range(16):
            v = b[y][x]
            if chequer(b, x, y):
                c = grass(x, y)
            elif t == 0x4E and not any(chequer(b, i, j) for i in range(max(0, x - 2), min(16, x + 3)) for j in range(max(0, y - 2), min(16, y + 3))) and x + y < 16:
                c = 8 if v else 7
            else:
                trunk = t in (0x3B, 0x3C, 0x43, 0x44)
                if trunk:
                    c = 15 if v else 14
                else:
                    light = (x + y) < 15
                    if t in (0x37, 0x39, 0x49, 0x4B, 0x4D):
                        light = (x + y) < 9
                    if t in (0x38, 0x39, 0x4C, 0x4D):
                        light = light and y < 6
                    c = (12 if light else 11) if v else (10 if light else 9)
                    if v and light and noise(x, y, 8) > 60:
                        c = 13
            r.append(c + TREE * 16)
        out.append(r)
    return out


TRIANGLES = {0x12: 'se', 0x13: 'sw', 0x14: 'ne', 0x15: 'nw', 0x16: 'se', 0x17: 'sw', 0x18: 'ne', 0x19: 'nw', 0x53: 'nw', 0x58: 'nw'}


def in_ground(t, x, y):
    k = TRIANGLES.get(t)
    return k is None or {'se': x + y >= 15, 'sw': y >= x, 'ne': x >= y, 'nw': x + y <= 15}[k]


def edge(t, x, y):
    k = TRIANGLES.get(t)
    return k and {'se': x + y == 15, 'sw': x == y, 'ne': x == y, 'nw': x + y == 15}[k]


def bush(t, b):
    out = []
    for y in range(16):
        r = []
        for x in range(16):
            v = b[y][x]
            if t == 0x52 and 1 <= y <= 15 and (3 <= y <= 5 or (y >= 6 and v) or (y == 7)):
                # a fence of logs: rails and posts
                c = 11 if y == 3 else 10 if y in (4, 5) else 9 if x % 8 else 11
                if y in (3, 4, 5) and not v:
                    c = 9
            elif not in_ground(t, x, y):
                c = road(x, y)
            elif edge(t, x, y):
                c = 8
            else:
                up = b[y - 1][x] if y else 0
                c = (6 if up else 7) if v else (4 if up else 5)
                if v and noise(x, y, 4) > 93:
                    c = 12
            r.append(c + BUSH * 16)
        out.append(r)
    return out


def field(t, b):
    out = []
    for y in range(16):
        r = []
        for x in range(16):
            v = b[y][x]
            if t == 0x1A:                                   # weeds on the road
                c = road(x, y) if not v else (7 if y < 12 else 6)
            elif t == 0x56:                                 # a white fence in the grass
                rail = y in (3, 4, 9, 10)
                post = x % 16 in (0, 1)
                if rail or (post and y < 14):
                    c = 14 if y in (3, 9) or post else 13
                elif y in (5, 11):
                    c = 4
                else:
                    c = 6 if v else 5
            elif not in_ground(t, x, y):
                c = road(x, y)
            elif edge(t, x, y):
                c = 4
            elif t == 0x55:
                near = [(i, j) for i, j in ((4, 4), (12, 4), (8, 8), (4, 12), (12, 12), (8, 1), (8, 15), (1, 8), (15, 8)) if abs(i - x) + abs(j - y) <= 2]
                c = 6 if v else 5
                if near:
                    i, j = near[0]
                    if (i, j) == (x, y):
                        c = 9
                    elif v:
                        c = 10 if (i + j) % 8 else 11
            else:
                up = b[y - 1][x] if y else 0
                c = (7 if not up else 6) if v else 5 if noise(x, y, 6) > 25 else 4
            r.append(c + FIELD * 16)
        out.append(r)
    return out


def inside(b, x, y):
    """Between white pixels of its row or its column."""
    row, column = b[y], [r[x] for r in b]
    return (any(row[:x]) and any(row[x + 1:])) and (any(column[:y]) and any(column[y + 1:]))


def post(t, b):
    """0 to 2 are the posts of a gate to come: red and white. 3 to 5, and the last one,
    stand when it is done: green."""
    done = 3 <= t <= 5
    dark, mid, light = (12, 13, 14) if done else (4, 5, 6)
    kind = {0x59: 0}.get(t, t % 3)
    out = []
    for y in range(16):
        r = []
        for x in range(16):
            v = b[y][x]
            if not v and not inside(b, x, y):
                c = road(x, y)
            elif not v:
                c = 15
            elif kind == 0:                                 # a post with a white band
                c = (light if not b[y][x - 1] else mid if b[y][min(15, x + 1)] else dark) if y < 7 or y > 12 else 8 if b[y][min(15, x + 1)] else 7
            elif kind == 1:                                 # a flag on a pole
                c = (light if not b[y - 1][x] else mid) if y < 6 else 8 if (y // 2) % 2 else mid
            else:                                           # a carved pole
                c = 10 if y in (5, 6) else (light if not b[y][x - 1] else mid if y < 11 else dark)
            r.append(c + POST * 16)
        out.append(r)
    return out


def barrel(t, b):
    out = []
    for y in range(16):
        r = []
        row = [x for x in range(16) if b[y][x]]
        for x in range(16):
            v = b[y][x]
            if not row or not min(row) <= x <= max(row):
                c = road(x, y)
            elif y < 3:
                c = 9 if v else 8
            elif v and 3 < y:
                c = 8 if x < 11 else 10
            else:
                c = 7 if x == 3 else 6 if x < 6 else 5 if x < 11 else 4
            r.append(c + BARREL * 16)
        out.append(r)
    return out


def start(t, b):
    return [[(8 if y % 4 < 2 else 15) + POST * 16 if b[y][x] or b[y][x - 1] else road(x, y) + POST * 16 for x in range(16)] for y in range(16)]


def paint(t):
    b = bits(0xB300 + 32 * t, 2, 16)
    if t <= 5 or t == 0x59:
        return post(t, b)
    if t == 0x0D:
        return start(t, b)
    if t in (0x12, 0x13, 0x14, 0x15, 0x51, 0x52, 0x53):
        return bush(t, b)
    if t in (0x16, 0x17, 0x18, 0x19, 0x1A, 0x54, 0x55, 0x56, 0x58):
        return field(t, b)
    if t == 0x57:
        return barrel(t, b)
    if t in range(0x36, 0x3D) or t in (0x43, 0x44, 0x48, 0x49, 0x4A, 0x4B, 0x4C, 0x4D, 0x4E):
        return tree(t, b)
    if t in MATTER:
        return suburb(t, b)
    return [[road(x, y) if not b[y][x] else 8 for x in range(16)] for y in range(16)]


def main():
    for n, name in enumerate('abc'):
        rows = []
        for t in range(32 * n, min(32 * n + 32, 92)):
            rows += paint(t)
        assert not any(c & 15 == 3 or c == CLEAR for r in rows for c in r)
        TILES.save('scenery/' + name, rows)


if __name__ == '__main__':
    main()
