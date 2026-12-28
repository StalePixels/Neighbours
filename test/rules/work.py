#!/usr/bin/env python3
"""The numbers of pass_time in src/rules/rules.c: the best fit of the original's T-states
to what its passes do, over the races of run.py, in 1/256 of a frame of 1/50 second.
Run run.py first. Needs numpy."""
import numpy as np

from run import RACES, files

NAMES = ('a pass', 'scroll across', 'scroll up or down', 'both', 'a tone', 'for its period', 'a rider in view', 'a person or thing', 'a step of the others')
PLUS3 = 0.935           # a pass on a +3, which is a little faster than the 48K of original.c
rows, times = [], []
for name in RACES:
    t = [int(line.split()[1]) for line in open(files(name)[3])]
    for w in ([int(v) for v in line.split()] for line in open(files(name)[4])):
        n, tones, periods, dx, dy, riders, people, did = w
        if n > 60 and n < len(t):
            rows.append([1, dx != 0, dy != 0, dx != 0 and dy != 0, tones, periods, riders, people, bool(did & 1)])
            times.append(t[n] - t[n - 1])
a, y = np.array(rows, float), np.array(times, float)
fit = np.linalg.lstsq(a, y, rcond=None)[0]
for name, v in zip(NAMES, fit * PLUS3 * 256 / 70000):
    print('%-22s %7.2f' % (name, v))
print('%d passes. The whole time is %.4f of the original\'s' % (len(y), sum(float(np.dot(r, fit)) for r in a) / y.sum()))
