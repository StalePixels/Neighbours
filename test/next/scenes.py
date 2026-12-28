#!/usr/bin/env python3
"""Plays through every scene and makes build/scenes/*.png, to look at. It compares the
loading screen with its finished picture.

usage: scenes.py [-r] [start | race | end | missing]
  start    the loading screen, the menu, the scores, the choice of keys, the questions, a race
  race     a race on each track
  end      the end of a race that is won, the next one, the end of a game, a name for the score
  missing  the card has no original
"""
import concurrent.futures
import glob
import os
import shutil
import sys

from PIL import Image

from race import BUILD, OUT, ROOT, harness, scenario

HERE = os.path.dirname(os.path.abspath(__file__))
SHEETS = os.path.join(ROOT, 'build', 'scenes')
RUNS = {
    # seconds, keys as "second:key", variables as "second name offset value"
    'start': (60, '14:4 18:9 21:2 25:o 27:p 29:q 31:a 33:m 38:1 40:0 43:1 45:3 47:4 54:1', ''),
    'race1': (44, '14:0 17:2 19:3 21:4 28:1', '16 level 0 2'),
    'race2': (44, '14:0 17:2 19:3 21:4 28:1', '16 level 0 4'),
    'race3': (44, '14:0 17:2 19:3 21:4 28:1', '16 level 0 6'),
    'missing': (40, '', ''),
    'end': (75, '14:0 17:1 19:1 21:4 28:1 41:1 53:1 63:1 66:5 67:4 68:5 69:3 70:5 71:5', ''),
}
SNAPS = {'missing': '10 20 38', 'start': '9 13 16.5 20 24 32 37 42 44.5 46.5 48.2 53 57 59', 'end': '30 33 36 40 46 52 56 60 64.8 66.5 68.5 72 74'}


def run(name):
    seconds, keys, pokes = RUNS[name]
    snaps = SNAPS.get(name, '30 32 34 36 38 40 42')
    loading = os.path.join(OUT, name + '-loading.bin')
    folder = os.path.join(OUT, name + '-runs')
    shutil.rmtree(folder, ignore_errors=True)
    more = 'keytiming 0.2 0.1 0.1\nsnap %s\n' % snaps + ''.join('key %s %s\n' % tuple(k.split(':')) for k in keys.split())
    harness(scenario(name + '-scene', seconds, more, name != 'missing'), PINESY_HARNESS_PROBE=os.path.join(HERE, 'scenes.lua'), NB_POKES=pokes, NB_END='1' if name == 'end' else '',
            NB_LOADING=loading if name == 'start' else '', PINESY_HARNESS_RUNS=folder)
    pictures = sorted({os.path.basename(p): p for p in glob.glob(os.path.join(folder, '**', 'snap-*.png'), recursive=True)}.values(), key=os.path.basename)
    os.makedirs(SHEETS, exist_ok=True)
    cells = []
    for p in pictures:
        im = Image.open(p).convert('RGB')
        cells.append(im.resize((im.width // 2, im.height), 0))
    if not cells:
        return False, name + ': no pictures'
    w, h = cells[0].size
    sheet = Image.new('RGB', (4 * w, (len(cells) + 3) // 4 * h))
    for n, c in enumerate(cells):
        sheet.paste(c, (n % 4 * w, n // 4 * h))
    sheet.save(os.path.join(SHEETS, name + '.png'))
    if name == 'start':
        want = bytes(Image.open(os.path.join(ROOT, 'art', 'loading', 'screen.png')).getdata())
        have = open(loading, 'rb').read() if os.path.exists(loading) else b''
        return have == want, 'start: the loading screen is %s, %d pictures' % ('its PNG' if have == want else 'WRONG', len(cells))
    return True, '%s: %d pictures' % (name, len(cells))


if __name__ == '__main__':
    names = [a for a in sys.argv[1:] if a[0] != '-'] or list(RUNS)
    names = sum(([n for n in RUNS if n.startswith('race')] if n == 'race' else [n] for n in names), [])
    with concurrent.futures.ThreadPoolExecutor(2) as pool:
        results = list(pool.map(run, names))
    for ok, line in results:
        print(('ok    ' if ok else 'FAIL  ') + line)
    sys.exit(not all(ok for ok, _ in results))
