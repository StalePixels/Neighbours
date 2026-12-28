#!/usr/bin/env python3
"""Compares what the hardware shows with the finished pictures, in a race on the Next.

At some passes it reads the tilemap, its tiles, and the sprites with their patterns. It works out the picture of the glass from them, and once more from the
state of the rules and the PNGs in art/, and compares every pixel.

usage: look.py [-r] [NAME ...]      races of test/rules/run.py. Run run.py first
"""
import os
import sys

from PIL import Image

from race import OUT, RACES, ROOT, files, harness, scenario

HERE = os.path.dirname(os.path.abspath(__file__))
W, H = 176, 128
GLASS = (96, 48)        # in the 320 x 256 of the sprites and the tilemap
WAYS = ('up', 'up_right', 'right', 'down_right', 'down', 'down_left', 'left', 'up_left')
PEOPLE = ('boy0', 'boy1', 'lady0', 'lady1', 'man0', 'man1', 'roo0', 'roo1', 'dog0', 'dog1', None, None, None, None, None, 'lunch', 'film', 'sweet', 'bone', 'points')
CLEAR = 227


def art(name):
    im = Image.open(os.path.join(ROOT, 'art', name + '.png'))
    return im.width, im.height, list(im.getdata())


TILES = [v for n in 'abc' for v in art('scenery/' + n)[2]]


def shown(d):
    """The indexes of the glass from the hardware: (palette, index)."""
    ram, tiles, patterns = d['bank5'], d['bank5'][0x0A00:], d['patterns']
    sx, sy = d['scroll']
    out = []
    for y in range(H):
        for x in range(W):
            u, v = (x + GLASS[0] + sx) % 320, (y + GLASS[1] + sy) % 256
            a = (v >> 3) * 80 + (u >> 3) * 2
            t, look = ram[a] | (ram[a + 1] & 1) << 8, ram[a + 1]
            i, j = u & 7, v & 7
            if look & 8:
                i = 7 - i
            if look & 4:
                j = 7 - j
            c = (tiles[t * 32:t * 32 + 32] or bytes(32))[j * 4 + (i >> 1)]
            out.append(('t', look & 0xF0 | (c & 15 if i & 1 else c >> 4)))
    for n in reversed(range(72)):
        x, y, b, p = d['sprites'][n * d['size']:n * d['size'] + 4]
        if p < 128:
            continue
        x, y = x + 256 * (b & 1) - GLASS[0], y - GLASS[1]
        for j in range(16):
            for i in range(16):
                c = patterns[(p & 63) * 256 + j * 16 + i]
                if c != CLEAR and 0 <= x + i < W and 0 <= y + j < H:
                    out[(y + j) * W + x + i] = ('s', c)
    return out


def wanted(d):
    """The same from the state of the rules. Nothing moves: the last picture of a pass."""
    cx, cy = d['cam'][0] + 16, d['cam'][1] + 16
    out = []
    for y in range(H):
        for x in range(W):
            u, v = x + cx, y + cy
            cell = (v >> 4) * 64 + (u >> 4)
            t, look = d['track'][cell], d['look'][cell]
            i, j = u & 15, v & 15
            if look & 8:
                i = 15 - i
            if look & 4:
                j = 15 - j
            c = TILES[t * 256 + j * 16 + i]
            out.append(('t', look & 0xF0 | c & 15))
    things = []
    for n in range(3, 31):
        x, y, pic, way = d['objs'][n]
        if not x | y:
            continue
        if n >= 27:
            things.append((x, y, 'rival/%s0_%s' % (('bmx', 'cart', 'trike')[pic >> 4], WAYS[way >> 1])))
        else:
            things.append((x, y, 'people/%s_0' % PEOPLE[(pic + (d['anim'] if pic < 0x14 else 0)) >> 1]))
    if not d['hidden']:
        things.append((d['cam'][0] + d['pos'][0], d['cam'][1] + d['pos'][1], 'player/fall%d' % (d['falling'] - 1) if d['falling'] else 'player/%s0' % WAYS[d['facing'] >> 3]))
    for x, y, name in things:
        w, h, p = art(name)
        for j in range(h):
            for i in range(w):
                u, v = x + i - cx, y + j - cy
                if p[j * w + i] != CLEAR and 0 <= u < W and 0 <= v < H:
                    out[v * W + u] = ('s', p[j * w + i])
    return out


def read(path):
    d = {}
    for line in open(path):
        k, v = line.split(' ', 1)
        v = v.strip()
        if k == 'LOOK':
            if d:
                yield d
            d = {'pass': int(v)}
        elif k in ('scroll', 'cam', 'pos'):
            d[k] = tuple(int(n) for n in v.split(','))
        elif k in ('anim', 'hidden', 'falling', 'facing'):
            d[k] = int(v)
        elif k == 'objs':
            d[k] = [tuple(int(n) for n in o.split(',')) for o in v.split()]
        elif k != 'END':
            d[k] = bytes.fromhex(v)
    if d:
        yield d


def run(name):
    log = os.path.join(OUT, name + '-look.log')
    if os.path.exists(log):
        os.remove(log)
    p = harness(scenario(name + '-look', 46), PINESY_HARNESS_PROBE=os.path.join(HERE, 'look.lua'), NB_RACE=os.path.join(HERE, 'race.lua'), NB_OUT=log, NB_KEYS=files(name)[0],
                NB_SET=','.join(str(v) for v in RACES[name][:5]))
    looks = bad = 0
    if not os.path.exists(log):
        return False, name + ': no log. ' + (p.stdout + p.stderr)[-500:]
    for d in read(log):
        if 'bank5' not in d:
            continue
        d['size'] = len(d['sprites']) // 128
        looks += 1
        a, b = shown(d), wanted(d)
        wrong = [n for n in range(W * H) if a[n] != b[n]]
        if wrong:
            bad += 1
            if bad < 4:
                print('  %s, pass %d: %d pixels, the first at %d, %d: %s, not %s' % (name, d['pass'], len(wrong), wrong[0] % W, wrong[0] // W, a[wrong[0]], b[wrong[0]]))
    return looks > 5 and not bad, '%s: %d pictures of the glass, %d wrong' % (name, looks, bad)


if __name__ == '__main__':
    results = [run(n) for n in [a for a in sys.argv[1:] if a[0] != '-'] or ('wild0', 'any3', 'wild5', 'any6')]
    for ok, line in results:
        print(('ok    ' if ok else 'FAIL  ') + line)
    sys.exit(not all(ok for ok, _ in results))
