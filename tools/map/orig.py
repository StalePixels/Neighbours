"""The original for the tools: the files on the disk, and the memory of the running
game with the place on the disk image of every byte."""
import json
import os

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
OUT = os.path.join(ROOT, 'build', 'map')
DISK = os.path.join(ROOT, 'original', 'Neighbours.dsk')
DATA = open(DISK, 'rb').read()

TRACK, SECTOR = 4864, 512           # a track in the image, with its header of 256
CODE, MAPS, SCREEN, LOADER = 0x6978, 0x4000, 0xC000, 1


def block(n):
    """The places of the two sectors of 1K block n. The first track is the system's."""
    return [256 + (t + 1) * TRACK + 256 + s * SECTOR for t, s in (divmod(n * 2, 9), divmod(n * 2 + 1, 9))]


def directory():
    """name: the place of each byte of the file, without its +3DOS header."""
    raw = b''.join(DATA[o:o + SECTOR] for n in (0, 1) for o in block(n))
    files = {}
    for e in (raw[n:n + 32] for n in range(0, len(raw), 32)):
        if e[0] == 0xE5:
            continue
        name = bytes(c & 127 for c in e[1:12]).decode().strip()
        files.setdefault(name, []).append((e[12], [b for b in e[16:] if b]))
    out = {}
    for name, parts in files.items():
        places = [o + n for _, blocks in sorted(parts) for b in blocks for o in block(b) for n in range(SECTOR)]
        length = int.from_bytes(bytes(DATA[p] for p in places[11:15]), 'little')
        out[name] = places[128:length], places[:128], places[length:]
    return out


FILES = directory()
MEM, SRC = bytearray(65536), [None] * 65536
for name, first in (('MAP1234', MAPS), ('GAME', CODE)):
    for n, p in enumerate(FILES[name][0]):
        MEM[first + n], SRC[first + n] = DATA[p], p


def pieces(places):
    """Places as runs of offset and length."""
    out = []
    for p in places:
        if out and sum(out[-1]) == p:
            out[-1][1] += 1
        else:
            out.append([p, 1])
    return [{'file': 1, 'offset': a, 'length': n} for a, n in out]


def word(a):
    return MEM[a] | MEM[a + 1] << 8


def rle(a):
    """The strings of the original: n+1 characters as they are (n below 128), or the next
    one 257-n times (n above 128). 128, n starts a part that comes n times, up to the next
    128. 128, 128 is the end. Returns the characters and the address after the end."""
    out, mark, left = [], None, 0
    while True:
        n = MEM[a]
        a += 1
        if n == 128:
            if MEM[a] == 128:
                return out, a + 1
            if not left:
                left, mark, a = MEM[a], a + 1, a + 1
            else:
                left -= 1
                if left:
                    a = mark
        elif n < 128:
            out += MEM[a:a + n + 1]
            a += n + 1
        else:
            out += [MEM[a]] * (257 - n)
            a += 1


def dump(path, value):
    with open(path, 'w') as f:
        json.dump(value, f, indent=1)
        f.write('\n')
