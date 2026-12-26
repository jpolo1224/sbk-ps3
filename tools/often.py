#!/usr/bin/env python3
# often.py <out.bin> <list.txt>...: which pieces of the game's code ran in recorded play, for the converter
# (tools/lift/often.bin): two bits for each instruction of its code, 2: a piece begins there that ran in a quarter of the
# recordings or more, 1: in fewer. The lists have an address and how often it ran, a line each.
import sys, collections
files = sys.argv[2:]; b = bytearray((0x80662E40 - 0x80004000) // 16 + 1); c = collections.Counter()
for f in files: c.update({int(l.split()[0], 16) for l in open(f)})
most = max(1, len(files) / 4); n = [0, 0, 0]
for a, k in c.items():
    if 0x80004000 <= a < 0x80662E40: q = (a - 0x80004000) // 4; v = 2 if k >= most else 1; b[q // 4] |= v << 2 * (q % 4); n[v] += 1
open(sys.argv[1], 'wb').write(b); print(len(files), 'recordings:', n[2], 'pieces in a quarter of them or more,', n[1], 'in fewer')
