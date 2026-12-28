#!/usr/bin/env python3
"""Compares src/rules/ with the original, pass by pass, over whole races.

Both run on this computer: host.c drives the rules and writes its keys, and original.c
runs the original's code in a small Spectrum with the same keys. The state is compared
after each pass. The original must be in original/.

usage: run.py [NAME ...]    the races, or all. Needs a C compiler
"""
import concurrent.futures
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, os.path.join(ROOT, 'tools', 'map'))
from orig import MEM  # noqa: E402
OUT = os.path.join(ROOT, 'build', 'rules')

# level, fast, people, rivals, random, passes, player, seed
RACES = {}
for n in range(8):
    RACES['any%d' % n] = (n, 0, 20, 4, n % 4, 2600, 2, n)
    RACES['drive%d' % n] = (n, 1, 4, n % 4 + 1, n % 4, 6000, 0, n)
    RACES['wild%d' % n] = (n, 0, 10, 4, n % 4, 6000, 1, n)
    RACES['slow%d' % n] = (n, 0, 4, 2, n % 4, 9000, 0, n + 1)
    RACES['full%d' % n] = (n, 1, 4, 4, n % 4, 9000, 0, n + 2)


def build():
    os.makedirs(OUT, exist_ok=True)
    memory = bytearray(MEM)
    memory[0x028E:0x0291] = b'\x1E\x00\xC9'         # the ROM's key routine: a key is down
    with open(os.path.join(OUT, 'memory.bin'), 'wb') as f:
        f.write(memory)
    cc = [os.environ.get('CC', 'cc'), '-O1', '-w', '-o']
    subprocess.run(cc + [os.path.join(OUT, 'host'), '-I' + os.path.join(ROOT, 'src'), os.path.join(HERE, 'host.c'), os.path.join(ROOT, 'src/rules/rules.c'),
                         os.path.join(ROOT, 'src/rules/state.c')], check=True)
    subprocess.run(cc + [os.path.join(OUT, 'original'), os.path.join(HERE, 'original.c')], check=True)


def files(name):
    return [os.path.join(OUT, name + e) for e in ('.keys', '.ours', '.orig', '.time', '.work')]


def run(name):
    args = [str(v) for v in RACES[name]]
    keys, ours, orig, time, work = files(name)
    memory = os.path.join(OUT, 'memory.bin')
    subprocess.run([os.path.join(OUT, 'host'), memory, keys, ours] + args, check=True, stdout=subprocess.DEVNULL, env=dict(os.environ, NB_WORK=work))
    subprocess.run([os.path.join(OUT, 'original'), memory, keys, orig, time] + args[:5], check=True)
    a, b = (open(p).read().splitlines() for p in (ours, orig))
    for n, (x, y) in enumerate(zip(a, b)):
        if x != y:
            return False, '%s: pass %d\n  rules    %s\n  original %s' % (name, n + 1, x[:300], y[:300])
    return len(a) == len(b), '%s: the same in %d passes, %s' % (name, len(a) - 1, {'0': 'not to its end', '2': 'won', '3': 'the game is over'}[a[-1].split()[1]])


if __name__ == '__main__':
    build()
    with concurrent.futures.ThreadPoolExecutor(4) as pool:
        results = list(pool.map(run, sys.argv[1:] or RACES))
    for ok, line in results:
        print(('ok    ' if ok else 'FAIL  ') + line)
    sys.exit(not all(ok for ok, _ in results))
