#!/usr/bin/env python3
# ppe_path.py <trace.bin> <code.bin> <map.bin> [n] [instructions to follow, in millions]: like ppe.py, but along the way the
# game really went: a program made with LIFT_TRACE wrote down every piece of code in its order (tools/cache.cpp reads the same
# file for the caches). So waits that reach over calls and returns are seen too: what one function stores and the next one loads.
# Registers are followed as "something + a distance", and what is stored at such a place is known again when it is loaded.
import os, sys, struct, collections, re
HERE = os.path.dirname(os.path.abspath(__file__)); T, C, M = sys.argv[1:4]; N = int(sys.argv[4]) if len(sys.argv) > 4 else 30; MOST = float(sys.argv[5]) * 1e6 if len(sys.argv) > 5 else 1.5e6
src = open(HERE + '/ppe.py').read(); exec(src[src.index('F, V, CR'):src.index('tot = ')])
c = open(C, 'rb').read(); code = struct.unpack('>%dI' % (len(c) // 4), c); m = open(M, 'rb').read(); m = struct.unpack('>%dI' % (len(m) // 4), m); at, host, size_of = m[0::3], m[1::3], m[2::3]
t = open(T, 'rb').read(); n = len(t) // 4 - 1; p = struct.unpack('>I', t[:4])[0] // 4; t = struct.unpack('>%dI' % n, t[4:4 + 4 * n]); t = t[p:] + t[:p]
index = {a: k for k, a in enumerate(at)}; K = len(at); lead = [h & 1 for h in host]; host = [h // 4 for h in host]
# functions of ours stand in for these (game::FAST, own.S): the game's own code behind them never runs
g = open(HERE + '/../ps3/src/game_image.h').read(); i = g.index('FAST[] = {'); OURS = {int(a, 16) for a in re.findall(r'0x([0-9A-Fa-f]{8})', g[i:g.index('};', i)])}
if os.path.exists(HERE + '/lift/own.inc'): OURS |= {int(a, 16) for a in re.findall(r'^\s*\{0x([0-9A-Fa-f]{8})', open(HERE + '/lift/own.inc').read(), re.M)}
stand = collections.Counter()
D = [None] * len(code); STEP = 40
sym = [(('r', r), 0) for r in range(32)]; fresh = 0; ready = [0] * 128; stored = {}; value = {}
now = 0; unit = ''; two = 0; ins = 0; blocks = 0; lost = 0
why = collections.Counter(); who = collections.Counter(); where = collections.Counter(); runs = collections.Counter()
def base(b):
    if isinstance(b, int): return sym[b] if b else (0, 0)
    a, o = sym[b[0]] if b[0] else (0, 0), sym[b[1]]
    return (a[0], o[0], o[1]), a[1]
for x in t:
    if x >> 30 == 1 or x >> 31 or not x: continue
    k = index.get(x | 0x80000000)
    if k is None: lost += 1; continue
    if at[k] in OURS: stand[at[k]] += 1; now += 20; continue
    blocks += 1; e = k + 1
    while e < K and not lead[e] and at[e] == at[e - 1] + 4: e += 1
    begin = now; runs[at[k]] += 1
    for q in range(k, e):
        end = host[q] + size_of[q]
        past = 0; usual = size_of[q] > 3 and code[end - 1] == 0x4E800421 and (code[end - 3] >> 16 == 0x8042 or code[end - 3] >> 26 == 32)   # a call with a usual target: that is taken to be the one
        for h in range(host[q], end):
            if h < past: continue
            w = code[h]
            if usual and (w >> 16 == 0x419E or w >> 26 == 18 and not w & 1): past = end
            if D[h] is None: D[h] = dec(w)
            S, R, lat, u, mem, more, reason = D[h]; ins += 1
            if two or u == unit or unit == 'b': now += 1; two = 0
            else: two = 1
            t1 = now; f = None
            for r in S:
                if ready[r] > now: now = ready[r]; two = 0; f = r
            if now > t1: why['float result' if 32 <= f < 64 else 'vector result' if 64 <= f < 96 else 'other result'] += now - t1
            got = None
            if mem:
                kind, b, off, size = mem; s, o = base(b); o += off
                if kind == 's':
                    for z in range(o & ~3, o + size, 4): stored[s, z >> 2] = (now, h, q)
                    value[s, o] = sym[w >> 21 & 31] if size in (4, 8) and w >> 26 in (36, 62) else None
                else:
                    last = max((stored.get((s, z >> 2), (-99, 0, 0)) for z in range(o & ~3, o + size, 4)))
                    if now - last[0] < STEP: d = last[0] + STEP - now; why['load of a new store'] += d; who[at[q], at[last[2]], w >> 16 & 31] += d; now += d; two = 0
                    if w >> 26 in (32, 58): got = value.get((s, o))
            if more: now += more; two = 0; why[reason] += more
            op = w >> 26; new = None
            if op == 14: a = w >> 16 & 31; s, o = sym[a] if a else (0, 0); new = (s, o + (w & 0xFFFF) - ((w & 0x8000) << 1))
            elif op == 31 and w >> 1 & 1023 == 444 and (w >> 21 & 31) == (w >> 11 & 31): new = sym[w >> 21 & 31]
            elif op == 30 and w & 0xFFFF == 0x0020 | 0 and (w >> 21 & 31) == (w >> 16 & 31): new = sym[w >> 21 & 31]     # clrldi r,r,32
            elif op == 37 or op == 62 and w & 1: a = w >> 16 & 31; s, o = sym[a]; new = (s, o + ((w & 0xFFFF if op == 37 else w & 0xFFFC) - ((w & 0x8000) << 1)))
            for r in R:
                ready[r] = now + lat
                if r < 32:
                    if new is not None: sym[r] = new
                    elif got is not None and r == w >> 21 & 31: sym[r] = got
                    else: fresh += 1; sym[r] = (fresh, 0)
            unit = u
    where[at[k]] += now - begin
    if ins > MOST: break
print('%d instructions of ours in %d pieces, %d pieces not known: %d cycles, %.2f an instruction' % (ins, blocks, lost, now, now / ins))
for a, b in why.most_common(12): print('  %-22s %9d %5.1f%%' % (a, b, 100 * b / now))
print('ours, not in it: ' + ', '.join('%08X %d' % x for x in stand.most_common()))
print('what waits for a new store: where it is loaded, where it was stored, by which register')
for (a, b, r), v in who.most_common(N): print('  %5.2f%% %8d  %08X <- %08X  r%d' % (100 * v / now, v, a, b, r))
print('the pieces that cost most')
for a, v in where.most_common(N): print('  %5.2f%% %8d  %08X %6d times' % (100 * v / now, v, a, runs[a]))
if os.environ.get('PIECES'): open(os.environ['PIECES'], 'w').writelines('%08X %d %d\n' % (a, n, runs[a]) for a, n in where.items())     # every piece, for sums over functions
