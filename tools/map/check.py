#!/usr/bin/env python3
"""Decodes every item of map.json and writes pictures, tracks and texts to build/map/.

It stops when an item is outside the file or over another one, when a string or a voice
does not end where its item ends, and when a level, a list or a route leads to something
that is not an item. Then it lists the bytes of the disk that are in no item.
"""
import json
import os
import sys

from PIL import Image

from orig import DATA, MEM, OUT, SRC, rle, word

ITEMS = json.load(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'map.json')))
INKS = [(0, 0, 0), (0, 0, 255), (255, 0, 0), (255, 0, 255), (0, 255, 0), (0, 255, 255), (255, 255, 0), (255, 255, 255)]
owner, by_name, texts = {}, {i['id']: i for i in ITEMS}, []


def need(true, it, why):
    if not true:
        sys.exit('%s: %s' % (it['id'], why))


def save(it, im):
    path = os.path.join(OUT, it['id'] + '.png')
    os.makedirs(os.path.dirname(path), exist_ok=True)
    im.save(path)


def bits(d, w, h):
    im = Image.new('L', (w * 8, h))
    im.putdata([255 if d[y * w + (x >> 3)] >> (7 - (x & 7)) & 1 else 0 for y in range(h) for x in range(w * 8)])
    return im


def inside(a, *names):
    return any(int(by_name[n]['address'], 16) <= a < int(by_name[n]['address'], 16) + by_name[n]['length'] for n in names)


for it in ITEMS:
    d = b''
    for p in it['pieces']:
        need(0 <= p['offset'] and p['offset'] + p['length'] <= len(DATA), it, 'outside the file')
        d += DATA[p['offset']:p['offset'] + p['length']]
        for o in range(p['offset'], p['offset'] + p['length']):
            need(o not in owner, it, 'over ' + owner.get(o, ''))
            owner[o] = it['id']
    kind, a = it['kind'], int(it.get('address', '0'), 16)
    if a:
        need(len(d) == it['length'] and SRC[a] == it['pieces'][0]['offset'] and bytes(MEM[a:a + len(d)]) == d, it, 'the address and the place do not agree')
    if kind in ('bitmap', 'font'):
        save(it, bits(d, it['width_bytes'], it['height'] * it.get('count', 1)))
    elif kind == 'screen':
        need(len(d) == 6912, it, 'the length')
        im = Image.new('RGB', (256, 192))
        for y in range(192):
            for x in range(256):
                b = d[(y & 0xC0) << 5 | (y & 7) << 8 | (y & 0x38) << 2 | x >> 3] >> (7 - (x & 7)) & 1
                c = d[6144 + (y >> 3) * 32 + (x >> 3)]
                im.putpixel((x, y), INKS[c & 7 if b else c >> 3 & 7])
        save(it, im)
    elif kind == 'raster':
        out, end = rle(a)
        need(end == a + len(d) and len(out) == it['width_bytes'] * it['height'], it, 'the end')
        save(it, bits(out, it['width_bytes'], it['height']))
    elif kind == 'strings':
        out, end = rle(a + (0 if it['id'] == 'text/panel' else 4))
        need(end == a + len(d), it, 'the end')
        texts.append('%s: %s' % (it['id'], ''.join(chr(c) if 32 <= c < 127 else '{%d}' % c for c in out)))
    elif kind == 'track':
        need(max(d) < 92, it, 'a tile that is not there')
        im = Image.new('L', (1024, 480))
        for n, c in enumerate(d):
            im.paste(bits(MEM[0xB300 + 32 * c:0xB320 + 32 * c], 2, 16), (n % 64 * 16, n // 64 * 16))
        save(it, im)
    elif kind == 'people':
        n = lists = 0
        while n < len(d):
            if d[n] == 0xFF:
                lists, n = lists + 1, n + 1
                continue
            need(d[n] < 64 and d[n + 1] % 50 < 50 and d[n + 2] <= 0x24 and not d[n + 2] & 1, it, 'an entry')
            n += 3
        need(lists == 2, it, 'the lists')
    elif kind == 'voice':
        need(d[-1] == 0x40 or word(a + len(d) - 2) or d[-3] == 0x40, it, 'the end')
    elif kind == 'filler' and a:
        texts.append('%s: %d values' % (it['id'], len(set(d))))

# ---- what the levels lead to ----
levels = by_name['level/table']
for n in range(8):
    at = word(0xDAC1 + 2 * n)
    need(inside(at, 'level/table'), levels, 'an entry')
    w = [word(at + 2 * k) for k in range(8)]
    need(inside(w[0], 'gate_list/all') and inside(w[2], 'level/starts') and inside(w[6], 'route/pace'), levels, 'level %d' % n)
    need(w[3] in (0xEEC1, 0xEF69), levels, 'the way')
    for k in (4, 5):
        need(inside(w[k], 'people_list/track%d' % (n >> 1)), levels, 'a list')
    # The gates of a lap, from the first, until a lap ends.
    p, back, gates = w[0], w[3] == 0xEEC1, []
    while True:
        x, y = MEM[p], MEM[p + 1]
        if x | y:                       # 0, 0 only comes before the end of a lap
            gates.append((x & 63, y & 63))
        track = MEM[0x6A00 if n >> 1 == 3 else 0x4000 + 1920 * (n >> 1):][:1920]
        second = 2 if x < 64 else 128 if y < 64 else 192
        for o in (0, second) if x | y else ():
            need(track[(y & 63) * 64 + (x & 63) + o] in (0, 1, 2, 0x59), levels, 'level %d: no post at %d, %d' % (n, x & 63, y & 63))
        if back:
            if MEM[p - 1] == 0xFF:
                break
            p -= 2
        else:
            p += 2
            if MEM[p] == 0xFF:
                break
    # The routes of the rivals come back to a place where they were.
    for k in range(4):
        p, seen = word(w[2] + 6 * k + 4), set()
        reverse = MEM[at + 18]
        while p not in seen:
            seen.add(p)
            need(inside(p, 'route/rivals'), levels, 'level %d: rival %d leaves its route' % (n, k))
            c = MEM[p]
            if c == 0xFF or not c & 15:
                p = word(p - 2) if reverse else word(p + 1)
            else:
                p += -1 if reverse else 1
    texts.append('level %d: %d gates: %s' % (n, len(gates), gates))

with open(os.path.join(OUT, 'texts.txt'), 'w') as f:
    f.write('\n'.join(texts) + '\n')
print(len(ITEMS), 'items decoded')
free, start = [], None
for o in range(len(DATA) + 1):
    if o < len(DATA) and o not in owner:
        start = o if start is None else start
    elif start is not None:
        free.append((start, o - start))
        start = None
back = {p: a for a, p in enumerate(SRC) if p is not None}
for o, n in free:
    d = DATA[o:o + n]
    print('in no item: %d:%d%s, %s' % (o, n, ' (0x%04X)' % back[o] if o in back else '', 'all 0x%02X' % d[0] if len(set(d)) == 1 else 'data'))
