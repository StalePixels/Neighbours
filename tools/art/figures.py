#!/usr/bin/env python3
"""Paints everything that moves: art/player, art/rival and art/people.

WEAR gives each pixel a ramp of colours by its place, from the top row down. A white
pixel of the original is lit from the top left. A black one that has white around it is a
fold or an edge, and gets the darkest colour. The rest stays transparent."""
from look import CLEAR, THINGS, bits

WAYS = ('up', 'up_right', 'right', 'down_right', 'down', 'down_left', 'left', 'up_left')


def solid(b):
    """The black pixels that belong to the figure: white ones near on both sides."""
    h, w = len(b), len(b[0])

    def near(x, y, i, j, far):
        return any(0 <= x + i * k < w and 0 <= y + j * k < h and b[y + j * k][x + i * k] for k in range(1, far + 1))
    return [[not b[y][x] and ((near(x, y, -1, 0, 2) and near(x, y, 1, 0, 2)) or (near(x, y, 0, -1, 2) and near(x, y, 0, 1, 2)) or
                              (near(x, y, -1, 0, 4) and near(x, y, 1, 0, 4) and near(x, y, 0, -1, 4) and near(x, y, 0, 1, 4)))
             for x in range(w)] for y in range(h)]


def paint(address, width_bytes, wear, name):
    b = bits(address, width_bytes, 24)
    h, w = 24, width_bytes * 8
    dark = solid(b)
    out = [[CLEAR] * w for _ in range(h)]
    for y in range(h):
        row = [x for x in range(w) if b[y][x]]
        for x in range(w):
            if not b[y][x] and not dark[y][x]:
                continue
            u = (x - row[0]) / max(1, row[-1] - row[0]) if row else 0
            m = wear(x, y, u, b[y][x], row)
            if isinstance(m, int):
                out[y][x] = m
                continue
            ramp = THINGS.ramp(m)
            if not b[y][x]:
                out[y][x] = ramp[0]
                continue
            left = x == 0 or not b[y][x - 1]
            top = y == 0 or not b[y - 1][x]
            right = x == w - 1 or not b[y][x + 1]
            low = y == h - 1 or not b[y + 1][x]
            n = 3 if (left or top) and not (right and low) else 1 if right or low else 2
            if left and top:
                n = 4
            out[y][x] = ramp[min(n, len(ramp) - 1)]
    THINGS.save(name, out)


def k(n):
    return THINGS.ramp('black')[n]


# ---- the player on the board: red helmet, yellow shirt, blue shorts, purple board ----
def player(way):
    front = way in ('down', 'down_left', 'down_right')
    back = way in ('up', 'up_left', 'up_right')
    side = way in ('left', 'right')

    def wear(x, y, u, v, row):
        if y <= 5 - side:
            if (front or way == 'left') and 3 <= y <= 5:
                return k(0) if not v else 'skin' if y > 3 else 'red'
            return 'red'
        if y == 5 or (y == 6 and not side):
            return 'skin' if v else 'red'
        if y <= 12:
            if y >= 9 and (u < 0.2 or u > 0.8):
                return 'skin'
            return 'yellow'
        if y <= (15 if side else 16):
            if side and y < 14 and (u < 0.12 or u > 0.88):
                return 'skin'
            return 'blue'
        if side:
            if y >= 18 and 0.22 < u < 0.72:
                return 'purple'
            return 'white' if y > 20 else 'skin'
        if y <= 19:
            return 'skin'
        if y == 20:
            return 'white'
        return 'purple' if y < 23 else 'orange'
    return wear


# ---- the rivals: helmet, clothes, machine ----
KINDS = {'bmx': ('blue', 'green', 'red'), 'cart': ('orange', 'white', 'teal'), 'trike': ('pink', 'purple', 'yellow')}


def rival(kind, way):
    helmet, clothes, machine = KINDS[kind]
    front = way in ('down', 'down_left', 'down_right')

    def wear(x, y, u, v, row):
        head = 4 if kind == 'bmx' else 5
        if y <= head:
            if not v and 2 <= y <= 4 and way != 'up':
                return k(0)
            if v and y >= 3 and way != 'up' and (front or way in ('left', 'right')):
                return 'skin' if y == head else helmet
            return helmet
        if y == head + 1:
            return 'skin' if len(row) < 6 else clothes
        body = {'bmx': 11, 'cart': 11, 'trike': 12}[kind]
        if y <= body:
            if y >= 9 and (u < 0.15 or u > 0.88):
                return 'skin' if y < 11 else 'metal'
            return clothes
        if kind == 'cart':
            if y >= 14 and (u < 0.28 or u > 0.72):
                return 'metal' if v else k(0)
            return machine
        if way in ('up', 'down'):
            if kind == 'trike' and y >= 15 and (u < 0.33 or u > 0.67):
                return "metal" if v else k(0)
            return 'metal' if y >= 18 else clothes if y < 15 else machine
        if y >= 16:                                         # wheels
            return ('metal' if y % 5 else k(3)) if v else k(0)
        return machine if y >= 13 else clothes
    return wear


# ---- the fall ----
def fall(n):
    def wear(x, y, u, v, row):
        if n == 0:
            return 'red' if y <= 5 else 'skin' if y == 6 else 'yellow' if y <= 11 and x > 8 else 'skin' if y <= 10 else 'blue' if y <= 15 else 'skin' if y < 21 else 'white'
        if n == 1:
            return 'red' if y <= 10 and x > 15 else 'yellow' if x > 12 and y < 18 else 'blue' if y < 15 else 'skin' if y < 22 else 'white'
        return 'red' if x > 15 and y < 14 else 'yellow' if x > 11 else 'blue' if x > 6 else 'skin'
    return wear


# ---- the people ----
def boy(x, y, u, v, row):
    if y <= 1:
        return 'brown'
    if y == 2:
        return 'red' if v else 'brown'
    if y <= 6:
        return 'skin'
    if y <= 13:
        return 'skin' if u > 0.75 and y > 8 else 'orange'
    return 'teal' if y <= 20 else 'white'


def lady(x, y, u, v, row):
    if y <= 5:
        return 'blond' if y <= 1 or u > 0.6 else 'skin' if v else k(0)
    if y <= 13:
        return 'skin' if x < 6 and y < 11 else 'white'
    if y <= 19:
        return 'pink'
    return 'skin' if y < 22 else 'red'


def man(x, y, u, v, row):
    if y <= 2:
        return 'brown'
    if y <= 6:
        return 'skin' if v else k(0)
    if y <= 13:
        if x >= 6 and y in (8, 9, 10, 11, 12):
            return 'brown'                                  # the parcel
        return 'teal'
    return 'black' if y > 21 else 'blue'


def roo(x, y, u, v, row):
    return 'tan' if v else 'brown'


def dog(x, y, u, v, row):
    if x < 4 and y in (8, 9, 10):
        return 'brown' if v else k(0)
    return 'white' if (x + 2 * y) % 13 > 3 or y > 15 else 'brown'


def thing(a, b):
    return lambda x, y, u, v, row: a if v else b


def points(x, y, u, v, row):
    return 'yellow' if v else CLEAR


PEOPLE = {
    'boy0': (0, boy), 'boy1': (2, boy), 'lady0': (4, lady), 'lady1': (6, lady), 'man0': (8, man), 'man1': (10, man), 'roo0': (12, roo), 'roo1': (14, roo),
    'dog0': (16, dog), 'dog1': (18, dog), 'lunch': (30, thing('red', 'white')), 'film': (32, thing('yellow', 'black')), 'sweet': (34, thing('pink', 'purple')),
    'bone': (36, thing('white', 'metal')), 'points': (38, points),
}


def main():
    for n, way in enumerate(WAYS):
        paint(0x9980 + 576 * n, 3, player(way), 'player/%s0' % way)
        for m, kind in enumerate(KINDS):
            paint(0x718D + 72 * (m * 16 + n * 2), 3, rival(kind, way), 'rival/%s0_%s' % (kind, way))
    for n in range(3):
        paint(0x7F0D + 72 * n, 3, fall(n), 'player/fall%d' % n)
    for name, (n, wear) in PEOPLE.items():
        paint(0x9080 + 48 * n, 2, wear, 'people/%s_0' % name)


if __name__ == '__main__':
    main()
