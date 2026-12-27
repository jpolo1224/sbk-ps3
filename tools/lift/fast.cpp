// fast <disc folder> [runs] [which]: the small functions of ours (ps3/src/fast.cpp) against the game's own instructions, on the
// same memory: what they give back and every byte they leave must agree.
#define main sim_main
#include "sim.cpp"
#undef main
static vector<uint8_t> M(0x400000);     // 0x80C00000 to 0x81000000
static uint8_t s_small[0x10000];        // the small data, for the game's space for corners
static uint8_t s_waves[128];           // the ways the wind goes, which the game's start leaves at 80732D48
static uint8_t* ram(u32 a) { if (a >= 0x80732D48u && a < 0x80732DC8u) return &s_waves[a - 0x80732D48u]; if (a >> 16 == (game::SDA - 6320) >> 16) return &s_small[a & 0xFFFF]; static uint8_t s_far[4]; if (a - (game::SDA - 31164) < 4) return &s_far[a - (game::SDA - 31164)]; if (a < 0x80C00000u || a >= 0x81000000u) { printf("outside: %08X\n", a); exit(1); } return &M[a - 0x80C00000u]; }
#define FAST_TEST
typedef u32 VU __attribute__((vector_size(16))); typedef int32_t VI __attribute__((vector_size(16))); typedef float VF __attribute__((vector_size(16)));
#define vector_unsigned_int VU
static void vec_st(VU v, int o, u32* p) { memcpy((char*)p + o, &v, 16); } static void vec_st(VF v, int o, float* p) { memcpy((char*)p + o, &v, 16); } static void vec_st(VI v, int o, int32_t* p) { memcpy((char*)p + o, &v, 16); }
static VI vec_ld(int o, const int32_t* p) { VI v; memcpy(&v, (const char*)p + o, 16); return v; } static VF vec_ld(int o, const float* p) { VF v; memcpy(&v, (const char*)p + o, 16); return v; }
static VF vec_ctf(VI v, int) { VF r; for (int i = 0; i < 4; i++) r[i] = float(v[i]); return r; }
static VI vec_cts(VF v, int) { VI r; for (int i = 0; i < 4; i++) r[i] = v[i] != v[i] ? 0 : v[i] >= 2147483648.0f ? 0x7FFFFFFF : v[i] <= -2147483648.0f ? int(0x80000000) : int(v[i]); return r; }
static u32 s_told[4], s_tolds; extern "C" void dirty_mark(u32 a, u32 n) { if (s_tolds < 4) { s_told[s_tolds++] = a; s_told[s_tolds++] = n; } }
#include "../../out/lift/fast_host.inc"
namespace second {   // the ones with matrices see memory in a PS3's order of bytes
#include "vmx_host.h"
struct Words { uint8_t b[16]; Words(u32 a, u32 b_, u32 c, u32 d) { u32 v[4] = {a, b_, c, d}; for (int i = 0; i < 4; i++) big<u32>(b + 4 * i, v[i]); } operator const u32*() const { return reinterpret_cast<const u32*>(b); } };
#include "../../out/lift/fast_math_host.inc"
}
u32 fast_sway(u32 a, u32 b, u32 c) { return second::fast_sway(a, b, c); } u32 fast_plants(u32 a, u32 b, u32 c) { return second::fast_plants(a, b, c); }
float fast_path(u32 a, u32 b, u32 c, u32 d, float e) { return second::fast_path(a, b, c, d, e); }
void fast_reach(u32 a, u32 b, u32 c, u32 d, u32 e) { second::fast_reach(a, b, c, d, e); } void fast_swing(u32 a, u32 b, u32 c, u32 d, u32 e, u32 f) { second::fast_swing(a, b, c, d, e, f); }
u32 fast_concat(u32 a, u32 b, u32 c) { return second::fast_concat(a, b, c); } u32 fast_inverse(u32 a, u32 b, u32 c) { return second::fast_inverse(a, b, c); }
u32 fast_turn(u32 a, u32 b, u32 c) { return second::fast_turn(a, b, c); } u32 fast_skin(u32 a, u32 b, u32 c, u32 d) { return second::fast_skin(a, b, c, d); }

// The sines are calculated and not looked up, and a root is another's: a millionth of what is added, one step of a colour
static bool close(Run& R, u32 i, int f) {
    u32 g = 0, o = 0; for (u32 k = 0; k < 4; k++) { g = g << 8 | R.gm.w[0x80C00000u + i + k]; o = o << 8 | M[i + k]; }
    if (f == 14) return i >= 0x29000 && (g ^ o) < 256 && abs(int(g & 255) - int(o & 255)) <= 1;
    static float worst = 0; const float d = fabsf(fl(g) - fl(o)); if (d > worst) { worst = d; if (d > 1e-3f) printf("  a place or colour %g away: %g and the game's %g\n", d, fl(o), fl(g)); } return d <= 5e-4f;
}

// The loops of ours (game::LOOPS): the last hundred movements of a controller, made up, through the game's own and through ours
static int loops_test(Lift& L, int runs) {
    static vector<u32> none; int bad = 0; long long total = 0, found = 0; constexpr u32 B = 0x80C00000u, TAB = B + 0x100, RING = B + 0x1000, OUT = B + 0x200, WHEN = B + 0x240, LIMITS = B + 0x280;
    for (int x = 0; x < 2; x++) for (int n = 0; n < runs; n++) {
        u64 q = mix(n * 7919 + x); auto rnd = [&](u32 m) { q = mix(q); return u32(q >> 8) % m; }; static Run* r; delete r; r = new Run(L, none, 1); Run& R = *r;
        auto w = [&](u32 a, u32 v) { for (int k = 0; k < 4; k++) R.gm.w[a + k] = *ram(a + k) = uint8_t(v >> (24 - 8 * k)); }; auto num = [&](u32 a, float v) { u32 y; memcpy(&y, &v, 4); w(a, y); };
        const u32 slot = 4 * rnd(4), at0 = rnd(3) ? rnd(640) : rnd(120); w(TAB + slot, RING); const float swing[4] = {0.02f, 0.5f, 3.f, 1.f}; float size = swing[rnd(4)], v[3] = {}, sp[3] = {}; const bool whole = rnd(3) == 0;
        for (u32 i = 0; i < 640; i++) { if (rnd(20) == 0) size = swing[rnd(4)]; for (int k = 0; k < 3; k++) { if (rnd(5) == 0) sp[k] = float(int(rnd(2001)) - 1000) * 1e-3f * size; v[k] = v[k] * 0.9f + sp[k]; if (rnd(30) == 0) v[k] = 0; const float y = whole ? roundf(v[k] * 4) / 4 : v[k]; num(RING + 12 * i + 4 * k, rnd(3000) ? y : -y); } }
        for (int k = 0; k < 3; k++) num(LIMITS + 4 * k, whole ? 0.25f * rnd(8) : rnd(3) ? 0.6f + 0.001f * rnd(1500) : 0.001f * rnd(400)); num(LIMITS + 12, 1); num(game::SDA - 31164, 0.65f);
        { u32 z = 0; const u32 A = 0x80668944u; for (u32 i = 0; i < 16; i++) R.gm.w[A + i] = L.mem[A + i - game::MEM1]; for (u32 i = 0; i < 4; i++) R.gm.w[game::SDA2 - 29544 + i] = uint8_t(z); }
        const u32 now = (at0 + 639) % 640; for (int k = 0; k < 6; k++) { u32 y; memcpy(&y, ram(RING + 12 * now + 4 * (k % 3)), 4); if (x == 0) w(OUT + 4 * k, __builtin_bswap32(y)); else w(OUT + 4 * k, 7); w(WHEN + 4 * k, x ? 7 : 0); }
        for (int i = 0; i < 32; i++) { R.g.r[i] = 0x1000 + i; R.g.f[i] = R.g.p[i] = i; } R.g.cr = 0; R.g.ca = 0; R.g.ctr = 0; R.g.gk = 0xFF; for (u32& z : R.g.gq) z = 0; R.g.r[1] = 0x80DF0000u; R.g.r[2] = game::SDA2; R.g.r[13] = game::SDA; R.g.lr = 0x80000100u; R.g.r[29] = TAB;
        if (x == 0) { R.g.r[4] = slot; R.g.r[5] = at0; R.g.r[30] = OUT; R.g.r[31] = WHEN; } else { R.g.r[18] = slot; R.g.r[16] = at0; R.g.r[31] = LIMITS; R.g.r[30] = OUT; R.g.r[14] = WHEN; }
        u32 pc = game::LOOPS[x].from; long steps = 0; while (pc != game::LOOPS[x].to && steps < 200000) { pc = R.guest(pc); R.gw.clear(); steps++; } total += steps;
        if (x == 0) fast_reach(TAB, slot, at0, OUT, WHEN); else fast_swing(TAB, slot, at0, LIMITS, OUT, WHEN);
        for (int k = 0; k < 12; k++) { const u32 a = k < 6 ? OUT + 4 * k : WHEN + 4 * k - 24; u32 g = 0, o = 0; for (int j = 0; j < 4; j++) { g = g << 8 | R.gm.w[a + j]; o = o << 8 | *ram(a + j); } if (k > 5) found += g != 0; if (g != o) { if (bad++ < 9) printf("loop %d run %d: number %d is %08X, the game's %08X\n", x, n, k, o, g); break; } }
    }
    printf("loops: %d of %d differ, %lld instructions of the game's, %lld times found\n", bad, 2 * runs, total, found); return bad != 0;
}

// the movie player's have a test of their own (movie.cpp)
u32 movie_turn(u32, u32) { return 0; } u32 movie_colours(u32, u32) { return 0; } u32 movie_squares(u32, u32, u32) { return 0; } u32 movie_one(u32, u32, u32) { return 0; } u32 movie_two(u32, u32, u32) { return 0; } u32 movie_8(u32) { return 0; } u32 movie_8_down(u32) { return 0; } u32 movie_8_right(u32) { return 0; } u32 movie_8_both(u32) { return 0; } u32 movie_16(u32) { return 0; } u32 movie_16_down(u32) { return 0; } u32 movie_16_right(u32) { return 0; } u32 movie_16_both(u32) { return 0; }
#include "own_test.h"
int main(int c, char** v) {
    static Lift L; if (!L.load(v[1])) return 1; L.run(); if (c > 3 && atoi(v[3]) == 99) return own_test(L, atoi(v[2])); if (c > 3 && atoi(v[3]) == 98) return loops_test(L, atoi(v[2])); static vector<u32> none;
    if (c > 3 && atoi(v[3]) == 9) {     // the square root against the instruction
        int bad = 0, n = atoi(v[2]) * 20; for (int k = 0; k < n; k++) {
            u64 q = mix(k * 31 + 7); double x = k == 0 ? 0 : k == 1 ? -0.0 : k == 2 ? 1 : k == 3 ? INFINITY : k == 4 ? NAN : k % 5 == 0 ? double(float(q % 100000) / 7) : k % 5 == 1 ? dbl(q >> 1) : k % 5 == 2 ? dbl(q >> 14) : dbl((q >> 12) | u64(1000 + q % 47) << 52);
            Run R(L, none, k); for (int i = 0; i < 32; i++) { R.g.r[i] = i; R.g.f[i] = R.g.p[i] = i; } R.g.cr = 0; R.g.ca = 0; R.g.gk = 0; R.g.r[1] = 0x80DF0000u; R.g.r[2] = game::SDA2; R.g.r[13] = game::SDA; R.g.lr = 0x80000100u; R.g.f[1] = x;
            u32 pc = game::ROOT; for (int i = 0; pc != 0x80000100u && i < 9000; i++) { pc = R.guest(pc); R.gw.clear(); }
            if (bits(nan1(R.g.f[1])) != bits(nan1(sqrt(x))) && bad++ < 9) printf("root of %.17g: %.17g, the game's %.17g\n", x, sqrt(x), R.g.f[1]);
        } printf("root: %d of %d differ\n", bad, n); return bad != 0;
    } const int runs = c > 2 ? atoi(v[2]) : 400; int bad = 0; long long total = 0;
    const int only = c > 3 ? atoi(v[3]) : -1;
    for (int f = 0; f < 16; f++) if ((f < 9 || f > 12) && (only < 0 || f == only)) for (int n = 0; n < (f == 3 ? runs / 4 + 1 : runs); n++) {
        static const vector<uint8_t> asLoaded = L.mem; if (n == 0) L.mem = asLoaded;   // a test may have put a table over code
        u64 q = mix(n * 7919 + f); auto rnd = [&](u32 m) { q = mix(q); return u32(q >> 8) % m; };
        for (size_t i = 0; i < 0x40000; i += 4) { u32 x = u32(q = mix(q)); memcpy(&M[i], &x, 4); }
        u32 a = 0, b = 0, d = 0, e4 = 0; const u32 B = 0x80C00000u; bool words = false;
        if (f == 0) { d = rnd(4) ? rnd(300) : rnd(9000); a = B + 0x4000 + rnd(64); b = rnd(2) ? a - 400 + rnd(800) : B + 0x10000 + rnd(64); }
        if (f == 1) { d = rnd(4) ? rnd(700) : rnd(9000); a = B + 0x4000 + rnd(256); b = rnd(2) ? rnd(1000) : 0; }
        if (f == 2) {   // a packed file made up: valid lengths and distances
            vector<uint8_t> o; size_t at = 0; int left = 0; u32 made = 0; auto bit = [&](int x) { if (!left) { at = o.size(); o.push_back(0); left = 8; } o[at] |= x << (8 - left); left--; };
            auto byte = [&](u32 x) { o.push_back(uint8_t(x)); };
            for (int k = 0, e = 1 + rnd(900); k < e; k++) {
                u32 w = made ? rnd(4) : 0;
                if (w < 2) { bit(1); byte(rnd(256)); made++; }
                else if (w == 2) { u32 back = 1 + rnd(min(made, 256u)), len = 2 + rnd(4); bit(0); bit(0); bit((len - 2) >> 1); bit((len - 2) & 1); byte(256 - back); made += len; }
                else { u32 back = 1 + rnd(min(made, 8191u)), len = rnd(2) ? 3 + rnd(7) : 1 + rnd(256); bool s = len >= 3 && len <= 9; u32 x = (8192 - back) << 3 | (s ? len - 2 : 0); bit(0); bit(1); byte(x); byte(x >> 8); if (!s) byte(len - 1); made += len; }
            }
            bit(0); bit(1); byte(0); byte(0); a = B + 0x100 + rnd(4); b = B + 0x8000 + rnd(4); copy_n(o.begin(), o.size(), ram(a));
        }
        if (f == 4) { a = B + 0x4000 + rnd(256); b = rnd(5) ? rnd(3000) : 0; }
        auto num = [&](u32 at, float x) { u32 v; memcpy(&v, &x, 4); v = __builtin_bswap32(v); memcpy(ram(at), &v, 4); }; auto some = [&] { return float(int(rnd(2000000)) - 1000000) * (rnd(3) ? 1e-6f : 1e-3f); };
        if (f == 5) { a = B + 0x100 + 4 * rnd(8); b = B + 0x200 + 4 * rnd(8); d = rnd(4) == 0 ? a : rnd(3) == 0 ? b : B + 0x300 + 4 * rnd(8); for (int i = 0; i < 12; i++) { num(a + 4 * i, some()); num(b + 4 * i, some()); } }
        if (f == 6) { a = B + 0x100 + 4 * rnd(8); b = rnd(2) ? a : B + 0x200 + 4 * rnd(8); for (int i = 0; i < 12; i++) num(a + 4 * i, rnd(20) ? some() : 0); if (rnd(15) == 0) for (int i = 0; i < 4; i++) num(a + 4 * i, 0); }
        if (f == 7) { a = B + 0x100 + 4 * rnd(8); b = B + 0x200 + 4 * rnd(8); for (int i = 0; i < 4; i++) num(b + 4 * i, some()); }
        if (f == 8) {
            auto w = [&](u32 at, u32 x) { x = __builtin_bswap32(x); memcpy(ram(at), &x, 4); }; const u32 n = rnd(130), S = B + 0x40, V = B + 0x1000 + 4 * rnd(4), N = B + 0x3000 + rnd(16), K = B + 0x5000 + 4 * rnd(4);
            a = B + 0x20; b = B + 0x24; d = S; e4 = B + 0x8000 + 4 * rnd(4); w(S, n); w(S + 4, V); w(S + 8, n); w(S + 12, N); w(S + 44, K); w(game::SDA - 6316, B + 0x20000); w(game::SDA - 6320, B + 0x20000 + rnd(64)); w(game::SDA - 6328, 0);
            for (u32 i = 0; i < 3 * n; i++) { num(V + 4 * i, some()); *ram(N + i) = uint8_t(rnd(256)); } for (u32 i = 0; i < 12 * 40; i++) num(e4 + 4 * i, some());
            u32 last = 0; for (u32 i = 0; i < n; i++) { if (rnd(3)) last = rnd(40) << 24 | rnd(40) << 16 | (rnd(3) ? rnd(16385) : 16384 - rnd(20)); w(K + 4 * i, last); }
        }
        float reach = 0; if (f == 15) {  // a path: smooth or with corners, on whole numbers often, so that two pieces are as near as each other
            auto w = [&](u32 at, u32 x) { x = __builtin_bswap32(x); memcpy(ram(at), &x, 4); }; const u32 kind = rnd(30) ? 1 + rnd(4) : rnd(6), P = B + 0x1000 + 4 * rnd(32), n = rnd(4) ? 5 + rnd(250) : rnd(9); a = B + 0x100 + 4 * rnd(4); b = B + 0x200 + 4 * rnd(4); d = rnd(6) ? B + 0x300 : 0; e4 = rnd(8) ? B + 0x400 : 0;
            const u32 strides[6] = {12, 20, 28, 28, 48, 12}, places[6] = {0, 8, 16, 16, 0, 0}, lengths[6] = {4, 4, 12, 4, 36, 4}; w(a, (kind | (rnd(4) == 0 ? 0x8000 : 0)) << 16 | n); w(a + 8, P);
            const bool whole = rnd(2); const float step = whole ? 1 : rnd(2) ? 0.3f : 25.f, off = rnd(2) ? 0 : float(int(rnd(20001)) - 10000); float x[3] = {off, off * 0.1f, -off}, dir[3] = {1, 0, 0}, sofar = 0; vector<float> pts;
            for (u32 i = 0; i < n; i++) {
                for (int k = 0; k < 3; k++) { num(P + strides[kind] * i + places[kind] + 4 * k, x[k]); pts.push_back(x[k]); }
                if (!whole || rnd(3) == 0) for (int k = 0; k < 3; k++) dir[k] = whole ? float(int(rnd(3)) - 1) : dir[k] * 0.9f + float(int(rnd(2001)) - 1000) * 4e-4f;
                const float l = step * sqrtf(dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2]); sofar += l; num(P + strides[kind] * i + lengths[kind], rnd(200) ? sofar : 0); for (int k = 0; k < 3; k++) x[k] += dir[k] * step;
            }
            const u32 by = n ? rnd(n) : 0; for (int k = 0; k < 3; k++) num(b + 4 * k, (n ? pts[3 * by + k] : 0) + (whole ? float(int(rnd(7)) - 3) * (rnd(2) ? 1 : 0.5f) : float(int(rnd(2001)) - 1000) * 1e-3f * step * (1 << rnd(6))));
            if (e4) num(e4, sofar * 0.01f * rnd(101)); reach = rnd(2) ? 0 : rnd(5) == 0 ? -1 : step * 0.1f * rnd(200);
        }
        if (f == 13 || f == 14) {   // a field of plants
            auto w = [&](u32 at, u32 x) { x = __builtin_bswap32(x); memcpy(ram(at), &x, 4); }; const u32 O = a = B + 0x100 + 4 * rnd(4), list = B + 0x1000 + 4 * rnd(4), count = rnd(12) ? rnd(70) : 0; u32 to = B + 0x2000 + 4 * rnd(4); b = 0x1001; d = 0x1002;
            for (int i = 0; i < 21; i++) num(0x80732D48u + 4 * i, float(int(rnd(2001)) - 1000) * 1e-3f); w(O + 1424, list); w(O + 1428, count); num(O + 1992, float(rnd(100000)) * 0.01f); num(O + 1996, float(rnd(1000)) * 1e-4f); num(O + 2000, float(rnd(1000)) * 1e-3f); num(O + 2004, float(rnd(1000)) * 1e-3f);
            const float far = float(100 + rnd(900)); for (int i = 0; i < 12; i++) num(O + 1256 + 4 * i, i % 4 == 3 ? some() * 100 : (i % 5 == 0 ? 1 : 0) + some() * 0.3f); if (rnd(20) == 0) for (int i = 0; i < 4; i++) num(O + 1256 + 4 * i, 0);
            w(O + 1436, B + 0x10000 + 16 * rnd(4)); w(O + 1448, B + 0x24000 + 4 * rnd(4)); w(O + 1460, B + 0x28000); w(O + 1484, B + 0x29000 + 4 * rnd(8)); for (int i = 0; i < 3; i++) w(O + 16 + 416 * i, rnd(1 << 30));
            for (u32 i = 0; i < count; i++) {
                const u32 e = to, leaves = rnd(9); to += 168 + 4 * leaves + 4 * rnd(4); w(list + 4 * i, e); *ram(e) = uint8_t(rnd(200)); *ram(e + 1) = uint8_t(rnd(3)); w(e + 4, leaves); num(e + 8, float(rnd(1000)) * 1e-2f); num(e + 12, some());
                for (int k = 0; k < 3; k++) num(e + 20 + 4 * k, float(int(rnd(20001)) - 10000) * 1e-4f * far); for (u32 m : {32u, 80u}) for (int k = 0; k < 12; k++) num(e + m + 4 * k, k % 4 == 3 ? float(int(rnd(20001)) - 10000) * 1e-4f * far : some());
                for (int k = 0; k < 3; k++) num(e + 128 + 4 * k, float(rnd(3000)) * 0.1f - 20); for (u32 k = 0; k <= leaves; k++) num(e + 164 + 4 * k, float(rnd(1100)) * 0.001f);
                if (rnd(3)) { w(e + 16, 0); continue; } w(e + 16, to); for (u32 k = 0; k < leaves; k++, to += 84) { *ram(to + 12) = uint8_t(rnd(2)); for (int j = 20; j <= 84; j += 4) if (j < 84 || k + 1 == leaves) num(to + j, some()); num(to, some()); } to += 4;
            }
            if (to > B + 0x10000) { printf("too many\n"); return 1; }
        }
        if (f == 3) {
            words = true; a = B; b = B + 0x100; u32 p = B + 0x1000; auto w = [&](u32 at, u32 x) { memcpy(ram(at), &x, 4); }; auto fl32 = [&](u32 at, float x) { memcpy(ram(at), &x, 4); };
            auto line = [&](u32 size) { u32 r = p; for (u32 i = 0; i < size; i++) fl32(p + 4 * i, float(int(rnd(2000000)) - 1000000) * 0.37f); p += 4 * size; return r; };
            auto sound = [&] { u32 r = p, wide = rnd(8) ? 60000 : 90000000; for (int i = 0; i < 96; i++) w(p + 4 * i, rnd(wide) - wide / 2); p += 384; return r; };
            u32 e[5]; for (u32& x : e) x = 20 + rnd(600); if (rnd(3) == 0) e[1] = 0; u32 z[2] = {20 + rnd(300), 20 + rnd(300)};
            for (int s = 0; s < 3; s++) { w(a + 4 * s, sound()); w(b + 4 * s, line(e[0])); w(b + 28 + 4 * s, e[1] ? line(e[1]) : 0); w(b + 52 + 8 * s, line(e[2])); w(b + 56 + 8 * s, line(e[3])); w(b + 108 + 8 * s, line(z[0])); w(b + 112 + 8 * s, line(z[1])); fl32(b + 160 + 4 * s, float(rnd(1000))); }
            w(b + 12, rnd(e[0])); w(b + 16, e[0]); w(b + 40, e[1] ? rnd(e[1]) : 0); w(b + 44, e[1]); w(b + 76, rnd(e[2])); w(b + 80, rnd(e[3])); w(b + 84, e[2]); w(b + 88, e[3]);
            w(b + 132, rnd(z[0])); w(b + 136, rnd(z[1])); w(b + 140, z[0]); w(b + 144, z[1]);
            for (u32 o : {24u, 100u, 104u, 156u, 172u, 208u, 212u, 224u, 228u}) fl32(b + o, 0.01f * rnd(100));
            w(b + 176, rnd(12) ? 0 : 1 + rnd(3)); for (u32 o : {216u, 220u}) { if (rnd(2)) { w(b + o, B + 0x40 + (o - 216) * 4); for (int s = 0; s < 3; s++) w(B + 0x40 + (o - 216) * 4 + 4 * s, sound()); } else w(b + o, 0); }
        }
        static Run* r; delete r; r = new Run(L, none, 1); Run& R = *r; for (size_t i = 0; i < 0x40000; i++) R.gm.w[0x80C00000u + u32(i)] = M[words ? i ^ 3 : i];
        for (u32 i = 0x80800000u; i < 0x80806000u; i++) if (f == 5 || f >= 14) R.gm.w[i] = L.mem[i - game::MEM1];
        if (f == 14) for (u32 i = 0x8069A8F8u; i < 0x8069A910u; i++) R.gm.w[i] = L.mem[i - game::MEM1];
        if (f == 13 || f == 14) { for (u32 i = 0; i < 128; i++) R.gm.w[0x80732D48u + i] = s_waves[i]; s_tolds = 0; const u32 S = 0x80400000u;   // and its table of sines, where nothing of this runs
            if (n == 0) for (u32 i = 0; i < 65536; i++) { float x = float(sin(double(3.141592025756836f * (2.0f * float(i)) / 65536.0f))); u32 y; memcpy(&y, &x, 4); y = __builtin_bswap32(y); memcpy(&L.mem[S - game::MEM1 + 4 * i], &y, 4); }
            for (int k = 0; k < 4; k++) R.gm.w[game::SDA - 10752 + k] = uint8_t(S >> (24 - 8 * k)); }
        for (int i = 0; i < 32; i++) { R.g.r[i] = 0x1000 + i; R.g.f[i] = R.g.p[i] = i; } R.g.cr = 0; R.g.ca = 0; R.g.ctr = 0; R.g.gk = 0; for (u32& x : R.g.gq) x = 0;
        R.g.r[1] = 0x80DF0000u; R.g.r[2] = game::SDA2; R.g.r[13] = game::SDA; R.g.lr = 0x80000100u; R.g.r[3] = a; R.g.r[4] = b; R.g.r[5] = d; R.g.r[6] = e4; if (f == 15) R.g.f[1] = R.g.p[1] = reach; if (f == 8) for (u32 i = 0; i < 0x10000; i++) if (i >= ((game::SDA - 6328) & 0xFFFF) && i < ((game::SDA - 6312) & 0xFFFF)) R.gm.w[(game::SDA - 6320 & ~0xFFFFu) + i] = s_small[i];
        u32 pc = game::FAST[f]; long steps = 0; try { while (pc != 0x80000100u && steps < 4000000) { if (u32 w = game::be32(&L.mem[pc - game::MEM1]); w >> 26 == 31 && (w >> 1 & 1023) == 1014) { for (u32 i = 0; i < 32; i++) R.gm.w[(u32(R.g.r[w >> 11 & 31]) & ~31u) + i] = 0; pc += 4; } else if (w == 0x44000002u) pc += 4; else pc = R.guest(pc); steps++; R.gw.clear(); } } catch (Bad& e) { printf("%d: %s at %08X\n", f, e.s.c_str(), pc); return 1; }
       if (f == 15) { const float o = ((float (*)(u32, u32, u32, u32, float))ps3_fast[f])(a, b, d, e4, reach), g = float(R.g.f[1]); if (!(fabsf(o - g) <= 1e-6f * fabsf(g)) && bad++ < 12) printf("run %d: %g away, the game says %g\n", n, o, g);
            for (u32 at : {d, e4}) if (at) for (int k = 0; k < (at == d ? 3 : 1); k++) { u32 x = 0, y = 0; for (int j = 0; j < 4; j++) { x = x << 8 | *ram(at + 4 * k + j); y = y << 8 | R.gm.w[at + 4 * k + j]; } if (at == e4 ? !(fabsf(fl(x) - fl(y)) <= 1e-6f * fabsf(fl(y)) || x == y) : x != y && fl(x) != fl(y)) { if (bad++ < 12) printf("run %d: %s %d is %.9g, the game's %.9g (kind %08X, reach %g)\n", n, at == d ? "place" : "length", k, fl(x), fl(y), game::be32(ram(a)), reach); break; } }
            total += steps; if (n == 0) printf("function %d: %ld instructions of the game's\n", f, steps); continue; }
       const u32 back = ((u32 (*)(u32, u32, u32, u32))ps3_fast[f])(a, b, d, e4); total += steps; string why;
        if ((f == 0 || f == 2 || f == 6) && back != u32(R.g.r[3])) why = "gives back " + to_string(back) + ", the game's " + to_string(u32(R.g.r[3]));
        for (size_t i = 0; i < 0x40000 && why.empty(); i++) if (R.gm.w[0x80C00000u + u32(i)] != M[words ? i ^ 3 : i]) { if (f > 12 && close(R, u32(i) & ~3u, f)) { i |= 3; continue; } if (f >= 5 && i % 4 == 0 && !(R.gm.w[0x80C00000u + u32(i)] & 127) && !(M[i] & 127) && !M[i + 1] && !M[i + 2] && !M[i + 3]) continue;  /* +0 and -0 */ char t[80]; snprintf(t, 80, "byte %zx: %02X, the game's %02X", i, M[words ? i ^ 3 : i], R.gm.w[0x80C00000u + u32(i)]); why = t; }
        if (!why.empty() && bad++ < 12) printf("function %d run %d (%08X %08X %u): %s\n", f, n, a, b, d, why.c_str());
        if (f == 8 && !why.empty() && bad < 6) { auto rd = [&](u32 at, bool g) { u32 v = 0; for (int k = 0; k < 4; k++) v = v << 8 | (g ? R.gm.w[at + k] : *ram(at + k)); return v; }; const u32 O = rd(a, true), n2 = rd(d, true); printf(" n %u out %08X (ours %08X) dirs %08X\n", n2, O, rd(a, false), rd(b, true));
            for (u32 i = 0; i < n2 * 3; i++) if (rd(O + 4 * i, true) != rd(O + 4 * i, false)) { printf("  corner %u part %u: ours %g, the game's %g, weight %08X, before %08X\n", i / 3, i % 3, fl(rd(O + 4 * i, false)), fl(rd(O + 4 * i, true)), rd(rd(d + 44, true) + 4 * (i / 3), true), rd(rd(d + 44, true) + 4 * (i / 3) - 4, true)); break; } }
        if (n == 0) printf("function %d: %ld instructions of the game's\n", f, steps);
    }
    printf("%d runs differ, %lld instructions of the game's run\n", bad, total); return bad != 0;
}
