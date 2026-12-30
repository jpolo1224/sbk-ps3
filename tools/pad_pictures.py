#!/usr/bin/env python3
"""pad_pictures.py <disc files> <icons.json>: ps3/gx/src/video/rsx/pad_pictures.inc, where the game's pictures show buttons.

icons.json: [[file, picture inside it, which one of it, [[kind, x, y, width, height, turned], ...]], ...]. A picture is known again by
a mark of a few of its bytes; every other picture on the disc is looked at to make sure that none has the same."""
import sys, os, glob, struct, json
from multiprocessing import Pool

def unpack(s):                      # as the game's archives are packed
    o = bytearray(); p = bits = n = 0
    def bit():
        nonlocal p, bits, n
        if n == 0: bits = s[p]; p += 1; n = 8
        b = bits & 1; bits >>= 1; n -= 1; return b
    while True:
        if bit(): o.append(s[p]); p += 1; continue
        if bit():
            w = s[p] | s[p + 1] << 8; p += 2
            if w == 0: return bytes(o)
            back = (w >> 3) - 8192; k = w & 7
            if k: k += 2
            else: k = s[p] + 1; p += 1
        else: k = bit() << 1; k = (k | bit()) + 2; back = s[p] - 256; p += 1
        for _ in range(k): o.append(o[back])

def mark(b):                        # pad_picture_mark in pad_pictures.c
    t = len(b) // 32; h = 2166136261
    for k in range(24):
        for c in b[(t * k // 24 + t // 48) * 32:][:32]: h = (h ^ c) * 16777619 & 0xFFFFFFFF
    return h

def pictures(path):
    d = open(path, 'rb').read(); r = []
    if path.endswith('.one'):
        n, t = struct.unpack('>2I', d[:8]); parts = []
        for i in range(n):
            e = d[t + 48 * i:][:48]; _, off, size, _ = struct.unpack('>4I', e[32:]); parts.append((e[:32].split(b'\0')[0].decode('latin1'), off, size))
        parts = [(m, unpack(d[o:o + s])) for m, o, s in parts if m.upper().endswith(('.TXD', '.GVR'))]
    else: parts = [(os.path.basename(path), d)]
    for m, b in parts:
        p = k = 0
        while (p := b.find(b'GVRT', p)) >= 0:
            f = b[p + 11]; w, h = struct.unpack('>HH', b[p + 12:p + 16]); at = p + 16
            if f in (9, 6) and w <= 512 and h <= 512:
                at += 512 if f == 9 else 0; r.append((os.path.basename(path), m, k, f, w, h, mark(b[at:at + w * h * (4 if f == 6 else 1)])))
            p += 16; k += 1
    return r

if __name__ == '__main__':
    files = sorted(glob.glob(sys.argv[1] + '/*.one') + glob.glob(sys.argv[1] + '/*.txd'))
    with Pool(5) as pool: every = [x for r in pool.imap_unordered(pictures, files, 4) for x in r]
    icons = {tuple(a[:3]): sorted(map(tuple, a[3])) for a in json.load(open(sys.argv[2]))}
    known = {}; others = set()
    for x in every:
        key = (x[4], x[5], x[6]); i = icons.get(x[:3])
        if i is None: others.add(key)
        elif known.setdefault(key, i) != i: sys.exit(f'two pictures with one mark but other buttons: {x}')
    wrong = others & set(known); print(len(every), 'pictures,', len(known), 'different ones with buttons,', len(wrong), 'marks shared with a picture without')
    for x in every:
        if (x[4], x[5], x[6]) in wrong: print(x)
    if wrong: sys.exit(1)
    K = 'A B Z 2 + - R N P S 1'.split(); places = []; sheets = []
    for (w, h, m), i in sorted(known.items()):
        if i not in [places[s[3]:s[3] + s[4]] for s in sheets]: at = len(places); places += i
        else: at = next(s[3] for s in sheets if places[s[3]:s[3] + s[4]] == i)
        sheets.append((m, w, h, at, len(i)))
    with open(os.path.join(os.path.dirname(__file__), '../ps3/gx/src/video/rsx/pad_pictures.inc'), 'w') as f:
        f.write('/* Made by tools/pad_pictures.py. Which button, turned, x, y, width, height */\nstatic const PadPlace k_places[] = {\n')
        for n in range(0, len(places), 8): f.write('    ' + ' '.join('{%d,%d,%d,%d,%d,%d},' % (K.index(p[0]), p[5], *p[1:5]) for p in places[n:n + 8]) + '\n')
        f.write('};\n/* mark, width, height, first place, how many */\nstatic const PadSheet k_sheets[] = {\n')
        for n in range(0, len(sheets), 6): f.write('    ' + ' '.join('{0x%08Xu,%d,%d,%d,%d},' % s for s in sheets[n:n + 6]) + '\n')
        f.write('};\n')
    print(len(sheets), 'sheets,', len(places), 'places')
