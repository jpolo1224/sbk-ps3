// movie <disc folder> [runs]: the movie player's functions of ours (ps3/src/movie.cpp) against the game's own instructions, on the
// same memory. Every byte must agree; of colours one step is allowed, and how many there are is counted.
#define main sim_main
#include "sim.cpp"
#undef main
constexpr u32 B = 0x80C00000u, SIZE = 0x60000; static uint8_t M[SIZE + 256] __attribute__((aligned(128)));
static uint8_t* ram(u32 a) { if (a - B >= SIZE) { printf("%08X is no place\n", a); exit(1); } return &M[a - B]; }
#define FAST_TEST
#include "vmx_host.h"
typedef Be<int16_t> S16; typedef Be<int32_t> S32; static void clearLine(void* p) { memset(p, 0, 128); }
#include "../../out/lift/movie_host.inc"
struct Kind { const char* name; u32 at; u32 (*ours)(u32, u32, u32); };
template <u32 (*F)(u32)> u32 one(u32 a, u32, u32) { return F(a); } template <u32 (*F)(u32, u32)> u32 two(u32 a, u32 b, u32) { return F(a, b); }
static const Kind KINDS[] = {{"turn", 0x81820A48u, two<movie_turn>}, {"colours", 0x8180048Cu, two<movie_colours>}, {"squares", 0x81812C7Cu, movie_squares}, {"one", 0x81813298u, movie_one}, {"two", 0x81813458u, movie_two},
    {"8", 0x8180EFE8u, one<movie_8>}, {"8 down", 0x8180F4C8u, one<movie_8_down>}, {"8 right", 0x8180F95Cu, one<movie_8_right>}, {"8 both", 0x8180FBA4u, one<movie_8_both>},
    {"16", 0x81814438u, one<movie_16>}, {"16 down", 0x81814A58u, one<movie_16_down>}, {"16 right", 0x81814F18u, one<movie_16_right>}, {"16 both", 0x81815378u, one<movie_16_both>}};
int main(int c, char** v) {
    static Lift L; if (!L.load(v[1])) return 1; L.run(); static vector<u32> none; const int runs = c > 2 ? atoi(v[2]) : 200; int bad = 0;
    for (const Kind& K : KINDS) { long total = 0, off = 0, colours = 0; int wrong = 0; const int f = int(&K - KINDS);
        for (int n = 0; n < (f == 1 ? runs / 10 + 1 : runs); n++) {
            u64 q = mix(n * 7919 + f); auto rnd = [&](u32 m) { q = mix(q); return u32(q >> 8) % m; }; for (u32 i = 0; i < 0x30000; i += 4) { const u32 x = u32(q = mix(q)); memcpy(&M[i], &x, 4); } memset(M + 0x30000, 0, 0x30000);
            u32 r3 = B + 0x100, r4 = 0, r5 = 0; auto w = [&](u32 a, u32 x) { at(a) = x; }; auto h = [&](u32 a, int x) { at<int16_t>(a) = int16_t(x); }; const u32 CLIP = B + 0x2F000; for (int i = -384; i < 640; i++) *ram(CLIP + i) = i < 0 ? 0 : i > 255 ? 255 : i;
            if (f == 0) { r3 = B + 0x100 + 16 * rnd(8); const int last = rnd(64), size = 1 << (4 + rnd(12)); static const uint8_t Z[64] = {0,1,8,16,9,2,3,10,17,24,32,25,18,11,4,5,12,19,26,33,40,48,41,34,27,20,13,6,7,14,21,28,35,42,49,56,57,50,43,36,29,22,15,23,30,37,44,51,58,59,52,45,38,31,39,46,53,60,61,54,47,55,62,63};
                for (int i = 0; i < 64; i++) h(r3 + 2 * Z[i], i > last || rnd(3) == 0 ? 0 : int(rnd(2 * size)) - size); r4 = Z[last]; }
            if (f == 1) { const u32 wide = 4 * (1 + rnd(24)), high = 4 * (1 + rnd(8)), yBy = wide + 8 * rnd(5) + 7 & ~7u, cBy = wide / 2 + 4 * rnd(5) + 3 & ~3u; r4 = B + 0x200; w(r3 + 8, wide); w(r3 + 16, yBy); w(r3 + 32, cBy); w(r3 + 4, B + 0x4000 + 8 * rnd(8)); w(r3 + 20, B + 0x10000 + 4 * rnd(8)); w(r3 + 36, B + 0x18000 + 4 * rnd(8));
                w(r4 + 4, B + 0x30000 + 32 * rnd(8)); w(r4 + 8, wide); w(r4 + 12, high); w(r4 + 16, wide + 4 * rnd(3)); r5 = 0; }
            if (f == 2 || f == 3 || f == 4) { const u32 P = B + 0x400; u32 to = B + 0x30000 + 32 * rnd(4); for (int k = 0; k < 6; k++) { const u32 by = 32 * (1 + rnd(20)); w(P + 4 + 8 * k, to + 8 * rnd(4)); w(P + 8 + 8 * k, by); to += 0x1800; }
                const u32 R = B + 0x1000; for (int i = 0; i < 384; i++) h(R + 2 * i, f == 2 ? int(rnd(1000)) - 380 : int(rnd(760)) - 384); r4 = P;
                if (f == 2) { r3 = R; r5 = CLIP; } else { w(r3, CLIP); w(r3 + 4, R); w(r3 + 8, B + 0x2000); w(r3 + 12, B + 0x2400); r5 = u32(q = mix(q)); } }
            if (f > 4) { const u32 by = 32 * (1 + rnd(24)), s = B + 0x4000 + rnd(64); w(r3 + 24, B + 0x30000 + 64 * rnd(4)); w(r3 + 32, by); w(r3 + 36, s); w(r3 + 40, (f - 5) % 4 == 2 ? s + 1 : s + by); }
            static Run* r; delete r; r = new Run(L, none, 1); Run& R = *r; for (u32 i = 0; i < SIZE; i++) R.gm.w[B + i] = M[i];
            for (int i = 0; i < 32; i++) { R.g.r[i] = 0x1000 + i; R.g.f[i] = R.g.p[i] = i; } R.g.cr = 0; R.g.ca = 0; R.g.ctr = 0; R.g.gk = 0; for (u32& x : R.g.gq) x = 0; R.g.r[1] = 0x80DF0000u; R.g.r[2] = game::SDA2; R.g.r[13] = game::SDA; R.g.lr = 0x80000100u; R.g.r[3] = r3; R.g.r[4] = r4; R.g.r[5] = r5;
            long steps = 0; u32 where = 0; const auto walk = [&](u32 pc) { while (pc != 0x80000100u) { where = pc; const u32 i = game::be32(&L.mem[pc - game::MEM1]); if (i >> 26 == 31 && (i >> 1 & 1023) == 1014) { const u32 a = (i >> 16 & 31 ? u32(R.g.r[i >> 16 & 31]) : 0) + u32(R.g.r[i >> 11 & 31]) & ~31u; for (u32 k = 0; k < 32; k++) R.gm.w[a + k] = 0; pc += 4; } else if (i >> 26 == 31 && (i >> 1 & 1023) == 278) pc += 4; else if (const u32 spr = (i >> 16 & 31) | (i >> 6 & 0x3E0); i >> 26 == 31 && ((i >> 1 & 1023) == 339 || (i >> 1 & 1023) == 467) && spr >= 912 && spr < 920) { if ((i >> 1 & 1023) == 339) R.g.r[i >> 21 & 31] = R.g.gq[spr - 912]; else { R.g.gq[spr - 912] = u32(R.g.r[i >> 21 & 31]); R.g.gk |= 1 << (spr - 912); } pc += 4; } else pc = R.guest(pc); steps++; R.gw.clear(); } };
            try { if (f == 1) { walk(0x81800310u); for (u32 a = 0; a < 2; a++) R.g.r[3 + a] = a ? r4 : r3; R.g.lr = 0x80000100u; steps = 0; } walk(K.at); } catch (Bad& e) { printf("%s: %s at %08X\n", K.name, e.s.c_str(), where); return 1; } catch (Out&) { printf("%s: leaves at %08X, word %08X\n", K.name, where, game::be32(&L.mem[where - game::MEM1])); bad++; break; }
            K.ours(r3, r4, r5); total += steps;
            for (u32 i = 0; i < SIZE; i++) { const int g = R.gm.w[B + i], o = M[i]; if (f == 1 && i >= 0x30000) { colours += g != 0; if (abs(g - o) == 1) { off++; continue; } } if (g != o) { if (wrong++ < 4) printf("%s, run %d: byte %x is %d, the game's %d\n", K.name, n, i, o, g); break; } }
        }
        printf("%-9s %d runs differ, %ld instructions of the game's a run", K.name, wrong, total / (f == 1 ? runs / 10 + 1 : runs)); if (f == 1) printf(", %.3f%% of the colours one step away", 100.0 * off / colours); printf("\n"); bad += wrong; }
    return bad != 0;
}
