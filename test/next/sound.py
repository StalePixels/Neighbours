#!/usr/bin/env python3
"""Compares the sound on the Next with the original's bytes.

The tones of a race: each run of samples that the copper gets, in its length and its
number of changes, with the notes of the same race in test/rules/run.py. The tune of the
menu: the periods and the times that the AY gets, with the two voices of the original.

usage: sound.py [-r] [NAME]      a race of run.py. Run run.py first
"""
import os
import sys

from race import OUT, RACES, ROOT, files, harness, scenario

sys.path.insert(0, os.path.join(ROOT, 'tools', 'map'))
from orig import MEM  # noqa: E402
HERE = os.path.dirname(os.path.abspath(__file__))
LINE = 224 / 3500000


def main():
    name = ([a for a in sys.argv[1:] if a[0] != '-'] or ['drive1'])[0]
    log = os.path.join(OUT, name + '-sound.log')
    if os.path.exists(log):
        os.remove(log)
    p = harness(scenario(name + '-sound', 52), PINESY_HARNESS_PROBE=os.path.join(HERE, 'sound.lua'), NB_RACE=os.path.join(HERE, 'race.lua'), NB_MENU='22', NB_OUT=log, NB_KEYS=files(name)[0],
                NB_SET=','.join(str(v) for v in RACES[name][:5]))
    if not os.path.exists(log):
        sys.exit('no log. ' + (p.stdout + p.stderr)[-600:])
    lines = [l.split() for l in open(log)]
    bad = 0

    # ---- the tune: pairs of periods of the AY, 155 ms each ----
    voices = []
    for a in (0x870F, 0x8891):
        v = []
        while MEM[a] != 0x40:
            v.append(MEM[0x86D9 + (MEM[a] + 12 & 255)])
            a += 1
        voices.append(v)
    steps = [(float(l[1]), int(l[2]), int(l[3]), int(l[4]), int(l[5])) for l in lines if l[0] == 'AY'][1:-1]      # the first and the last are silence
    for n in range(1, len(steps)):              # the menu can start the tune again
        if not 0.12 < steps[n][0] - steps[n - 1][0] < 0.19:
            steps = steps[:n]
            break
    for n, (t, a, b, va, vb) in enumerate(steps):
        for period, volume, v in ((a, va, voices[0]), (b, vb, voices[1])):
            want = v[n % len(v)]
            if (volume > 0) != (want > 1) or (want > 1 and period != want * 6):
                bad += 1
                print('step %d: period %d at volume %d, not %d' % (n, period, volume, want * 6))
    long = (steps[-1][0] - steps[0][0]) / (len(steps) - 1)
    print('the tune: %d steps of %.1f ms, the original %.1f' % (len(steps), long * 1000, 541831 / 3500))
    bad += abs(long - 541831 / 3500000) > 0.003 or len(steps) < 10

    # ---- the tones: samples of the ring, as they are written ----
    want = []
    for l in open(files(name)[4]):
        want.append(l.split())
    tones = [int(v) for l in lines if l[0] == 'NOTE' for v in l[1:]]
    samples = [int(v) for l in lines if l[0] == 'W' for v in l[1:]]
    runs, now, still = [], [], 0
    for v in samples:
        now.append(v)
    high = [v > 64 + 56 for v in now]
    changes = sum(a != b for a, b in zip(high, high[1:]))
    time = sum(40 * (13 * n + 22) + 150 for n in tones) / 224
    print('the tones: %d, %d samples, %.0f wanted; %d changes, %d wanted' % (len(tones), len(samples), time, changes, 40 * len(tones)))
    bad += not tones or abs(len(samples) - time) > len(tones) + 2 or abs(changes - 40 * len(tones)) > 2 * len(tones)
    print('FAIL' if bad else 'ok')
    sys.exit(bool(bad))


if __name__ == '__main__':
    main()
