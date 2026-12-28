#!/usr/bin/env python3
"""Compares the races on the Next with those of test/rules/run.py, pass by pass, and the
time with the original's. It also counts the frames that have no new picture.

usage: race.py [-r] [-60] [-w] [NAME ...]     races of run.py. Without names, one of each level
  -r   the release build        -60  the video at 60 Hz
  -w   everybody is near the player in all passes. Compares nothing
Run test/rules/run.py first. NB_HARNESS is the folder of pinesy-harness. NB_PASSES is how
many passes of a race to run, 400 without it.
"""
import concurrent.futures
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, os.path.join(ROOT, 'test', 'rules'))
from run import OUT, RACES, files  # noqa: E402
HARNESS = os.environ.get('NB_HARNESS') or sys.exit('NB_HARNESS is not set: the folder of pinesy-harness')
BUILD = os.path.join(ROOT, 'build', 'release' if '-r' in sys.argv else 'debug')
CROWD, SIXTY = '-w' in sys.argv, '-60' in sys.argv
PASSES = int(os.environ.get('NB_PASSES', '400'))


def scenario(name, seconds, more='', disk=True):
    """Starts the program from the autoexec, with only it and the original on the card."""
    os.makedirs(OUT, exist_ok=True)
    path = os.path.join(OUT, name + '.scn')
    with open(path, 'w') as f:
        f.write('put %s/Neighbours.nex /nb/Neighbours.nex\n%sautostart .cd "/nb"\n'
                'autostart .nexload Neighbours.nex\n%sseconds %d\n%s' % (BUILD, 'put %s/original/Neighbours.dsk /nb/Neighbours.dsk\n' % ROOT if disk else '',
                                                           'no-network\nmame -nothrottle\n' if disk else '', seconds, more))    # a download runs at real speed
    return path


def harness(path, **env):
    images = os.environ.get('PINESY_HARNESS_IMAGES')
    env = dict(os.environ, NB_MAP=os.path.join(BUILD, 'tmp', 'Neighbours.map'), **env)
    if images:
        env['PINESY_HARNESS_IMAGES'] = images
    return subprocess.run([os.path.join(HARNESS, 'run.py'), path], env=env, capture_output=True, text=True)


def run(name):
    tag = name + ('-crowd' if CROWD else '') + ('-60' if SIXTY else '') + '-next'
    log = os.path.join(OUT, tag + '.log')
    if os.path.exists(log):
        os.remove(log)
    keys, ours, orig, time, _ = files(name)
    p = harness(scenario(tag, 28 + PASSES // 17), PINESY_HARNESS_PROBE=os.path.join(HERE, 'race.lua'), NB_OUT=log, NB_KEYS=keys,
                NB_SET=','.join(str(v) for v in RACES[name][:5]), NB_PASSES=str(PASSES), NB_60='1' if SIXTY else '', NB_CROWD='1' if CROWD else '')
    lines = open(log).read().splitlines() if os.path.exists(log) else []
    if not lines or not lines[-1].startswith('END'):
        return False, '%s: no end. %s' % (name, (p.stdout + p.stderr)[-600:])
    late = [l for l in lines if l.startswith('LATE')]
    if CROWD:
        return True, '%s: %s' % (name, lines[-1][4:])
    got, want = [l for l in lines if l[0] == 'P'], [l for l in open(ours).read().splitlines() if l[0] == 'P']
    for n, (a, b) in enumerate(zip(got, want)):
        if a != b:
            return False, '%s: pass %d\n next %s\n host %s' % (name, n + 1, a[:300], b[:300])
    t = [float(l.split()[2]) for l in lines if l[0] == 'T']
    o = [int(l.split()[1]) for l in open(time)]
    first, last = 70, min(len(t), len(o)) - 1     # after the wait for a key, at pass 54 or 67
    ratio = (t[last] - t[first]) / ((o[last] - o[first]) * 0.935 / 3500000)
    return abs(ratio - 1) < 0.025 and len(late) < 3, '%s: the same in %d passes; %.1f s, %.3f of the original; %s' % (name, len(got), t[last] - t[first], ratio, lines[-1][4:])


if __name__ == '__main__':
    names = [a for a in sys.argv[1:] if a[0] != '-'] or ['%s%d' % (('drive', 'wild', 'full', 'any')[n % 4], n) for n in range(8)]
    with concurrent.futures.ThreadPoolExecutor(2) as pool:
        results = list(pool.map(run, names))
    for ok, line in results:
        print(('ok    ' if ok else 'FAIL  ') + line)
    sys.exit(not all(ok for ok, _ in results))
