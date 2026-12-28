#!/usr/bin/env python3
"""Looks for the original in the release and in the files that git takes: its
texts, and runs of 16 bytes of its disk that are not all alike."""
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
RUN = 16
with open(os.path.join(ROOT, 'original', 'Neighbours.dsk'), 'rb') as f:
    disk = f.read()
runs = {disk[i:i + RUN]: i for i in range(len(disk) - RUN) if len(set(disk[i:i + RUN])) > 6}
# single letters with spaces between them are texts too
texts = [t for t in re.findall(rb'[A-Z0-9 .]{12,}', disk) if len(set(t)) > 6]

files = subprocess.run(['git', 'ls-files', '-co', '--exclude-standard'], cwd=ROOT, stdout=subprocess.PIPE, text=True).stdout.split('\n')
files = [f for f in files if f and os.path.isfile(os.path.join(ROOT, f))]
bad = 0
for name in ['build/release/Neighbours.nex'] + files:
    data = open(os.path.join(ROOT, name), 'rb').read()
    for i in range(len(data) - RUN):
        if data[i:i + RUN] in runs:
            print('%s: offset %d has bytes of the disk, from %d' % (name, i, runs[data[i:i + RUN]]))
            bad += 1
            break
    for t in texts:
        if t in data:
            print('%s: has the text %r' % (name, t.decode()))
            bad += 1
print('%d files, %d texts, %d runs: %s' % (len(files) + 1, len(texts), len(runs), 'nothing of the original' if not bad else 'NOT CLEAN'))
sys.exit(bool(bad))
