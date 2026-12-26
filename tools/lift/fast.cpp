// fast <disc folder> [runs] [which]: the small functions of ours (ps3/src/fast.cpp) against the game's own instructions, on the
// same memory: what they give back and every byte they leave must agree.
#define main sim_main
#include "sim.cpp"
#undef main
static vector<uint8_t> M(0x400000);     // 0x80C00000 to 0x81000000
static uint8_t* ram(u32 a) { if (a < 0x80C00000u || a >= 0x81000000u) { printf("outside: %08X\n", a); exit(1); } return &M[a - 0x80C00000u]; }
#define FAST_TEST
typedef u32 VU __attribute__((vector_size(16))); typedef int32_t VI __attribute__((vector_size(16))); typedef float VF __attribute__((vector_size(16)));
#define vector_unsigned_int VU
static void vec_st(VU v, int o, u32* p) { memcpy((char*)p + o, &v, 16); } static void vec_st(VF v, int o, float* p) { memcpy((char*)p + o, &v, 16); } static void vec_st(VI v, int o, int32_t* p) { memcpy((char*)p + o, &v, 16); }
static VI vec_ld(int o, const int32_t* p) { VI v; memcpy(&v, (const char*)p + o, 16); return v; } static VF vec_ld(int o, const float* p) { VF v; memcpy(&v, (const char*)p + o, 16); return v; }
static VF vec_ctf(VI v, int) { VF r; for (int i = 0; i < 4; i++) r[i] = float(v[i]); return r; }
static VI vec_cts(VF v, int) { VI r; for (int i = 0; i < 4; i++) r[i] = v[i] != v[i] ? 0 : v[i] >= 2147483648.0f ? 0x7FFFFFFF : v[i] <= -2147483648.0f ? int(0x80000000) : int(v[i]); return r; }
#include "../../out/lift/fast_host.inc"

int main(int c, char** v) {
    static Lift L; if (!L.load(v[1])) return 1; L.run(); static vector<u32> none;
    if (c > 3 && atoi(v[3]) == 9) {     // the square root against the instruction
        int bad = 0, n = atoi(v[2]) * 20; for (int k = 0; k < n; k++) {
            u64 q = mix(k * 31 + 7); double x = k == 0 ? 0 : k == 1 ? -0.0 : k == 2 ? 1 : k == 3 ? INFINITY : k == 4 ? NAN : k % 5 == 0 ? double(float(q % 100000) / 7) : k % 5 == 1 ? dbl(q >> 1) : k % 5 == 2 ? dbl(q >> 14) : dbl((q >> 12) | u64(1000 + q % 47) << 52);
            Run R(L, none, k); for (int i = 0; i < 32; i++) { R.g.r[i] = i; R.g.f[i] = R.g.p[i] = i; } R.g.cr = 0; R.g.ca = 0; R.g.gk = 0; R.g.r[1] = 0x80DF0000u; R.g.r[2] = game::SDA2; R.g.r[13] = game::SDA; R.g.lr = 0x80000100u; R.g.f[1] = x;
            u32 pc = game::ROOT; for (int i = 0; pc != 0x80000100u && i < 9000; i++) { pc = R.guest(pc); R.gw.clear(); }
            if (bits(nan1(R.g.f[1])) != bits(nan1(sqrt(x))) && bad++ < 9) printf("root of %.17g: %.17g, the game's %.17g\n", x, sqrt(x), R.g.f[1]);
        } printf("root: %d of %d differ\n", bad, n); return bad != 0;
    } const int runs = c > 2 ? atoi(v[2]) : 400; int bad = 0; long long total = 0;
    const int only = c > 3 ? atoi(v[3]) : -1;
    for (int f = 0; f < 5; f++) if (only < 0 || f == only) for (int n = 0; n < (f == 3 ? runs / 4 + 1 : runs); n++) {
        u64 q = mix(n * 7919 + f); auto rnd = [&](u32 m) { q = mix(q); return u32(q >> 8) % m; };
        for (size_t i = 0; i < 0x40000; i += 4) { u32 x = u32(q = mix(q)); memcpy(&M[i], &x, 4); }
        u32 a = 0, b = 0, d = 0; const u32 B = 0x80C00000u; bool words = false;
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
        for (int i = 0; i < 32; i++) { R.g.r[i] = 0x1000 + i; R.g.f[i] = R.g.p[i] = i; } R.g.cr = 0; R.g.ca = 0; R.g.ctr = 0; R.g.gk = 0; for (u32& x : R.g.gq) x = 0;
        R.g.r[1] = 0x80DF0000u; R.g.r[2] = game::SDA2; R.g.r[13] = game::SDA; R.g.lr = 0x80000100u; R.g.r[3] = a; R.g.r[4] = b; R.g.r[5] = d;
        u32 pc = game::FAST[f]; long steps = 0; try { while (pc != 0x80000100u && steps < 4000000) { if (u32 w = game::be32(&L.mem[pc - game::MEM1]); w >> 26 == 31 && (w >> 1 & 1023) == 1014) { for (u32 i = 0; i < 32; i++) R.gm.w[(u32(R.g.r[w >> 11 & 31]) & ~31u) + i] = 0; pc += 4; } else pc = R.guest(pc); steps++; R.gw.clear(); } } catch (Bad& e) { printf("%d: %s at %08X\n", f, e.s.c_str(), pc); return 1; }
       const u32 back = ps3_fast[f](a, b, d); total += steps; string why;
        if (f != 1 && f < 3 && back != u32(R.g.r[3])) why = "gives back " + to_string(back) + ", the game's " + to_string(u32(R.g.r[3]));
        for (size_t i = 0; i < 0x40000 && why.empty(); i++) if (R.gm.w[0x80C00000u + u32(i)] != M[words ? i ^ 3 : i]) { char t[80]; snprintf(t, 80, "byte %zx: %02X, the game's %02X", i, M[words ? i ^ 3 : i], R.gm.w[0x80C00000u + u32(i)]); why = t; }
        if (!why.empty() && bad++ < 12) printf("function %d run %d (%08X %08X %u): %s\n", f, n, a, b, d, why.c_str());
        if (n == 0) printf("function %d: %ld instructions of the game's\n", f, steps);
    }
    printf("%d runs differ, %lld instructions of the game's run\n", bad, total); return bad != 0;
}
