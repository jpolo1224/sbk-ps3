// The game's matrix products, turns and skinning for a PS3 (see fast.cpp). The Wii calculates two floats at once and turns
// bytes into floats while it loads them; on a PS3 both take many steps through memory. The sums are the game's own, in its
// order, so that what comes out is the same to the last bit.
#ifndef FAST_TEST
#include "game_image.h"
#include "ps3_runtime.h"
#include <altivec.h>
// This compiler makes a trip through memory of vec_splat (see VSPLAT in gx_render.c)
#undef vec_splat
#define vec_splat(v, n) __extension__ ({ vector float all_; __asm__("vspltw %0,%1,%2" : "=v"(all_) : "v"((vector float)(v)), "i"(n)); all_; })
typedef float F32;       // in the test: one with its bytes in a PS3's order
#endif
#include <cstdint>
#include <cstring>

typedef vector float VF; typedef vector unsigned char VB; typedef vector signed int VI; typedef vector signed short VS; typedef vector signed char VC;
namespace {
inline VF load(uint32_t a) { const float* p = reinterpret_cast<const float*>(ram(a)); return (VF)vec_or(vec_lvlx(0, p), vec_lvrx(16, p)); }
inline VC loadBytes(uint32_t a) { const signed char* p = reinterpret_cast<const signed char*>(ram(a)); return (VC)vec_or(vec_lvlx(0, p), vec_lvrx(16, p)); }
inline void store(VF v, uint32_t a) { float* p = reinterpret_cast<float*>(ram(a)); if (a & 15) { vec_stvlx(v, 0, p); vec_stvrx(v, 16, p); } else vec_st(v, 0, p); }
inline float madd(float a, float b, float c) { return __builtin_fmaf(a, b, c); }
inline float msub(float a, float b, float c) { return __builtin_fmaf(a, b, -c); }
inline float nmadd(float a, float b, float c) { return -__builtin_fmaf(a, b, c); }
inline float nmsub(float a, float b, float c) { return -__builtin_fmaf(a, b, -c); }
const uint32_t s_last[4] __attribute__((aligned(16))) = {0, 0, 0, 0x3F800000u};
const uint32_t s_minus[4] __attribute__((aligned(16))) = {0x80000000u, 0x80000000u, 0x80000000u, 0x80000000u};
const uint32_t s_low[4] __attribute__((aligned(16))) = {0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF};
const uint32_t s_one[4] __attribute__((aligned(16))) = {0x3F800000u, 0x3F800000u, 0x3F800000u, 0x3F800000u};
inline VF choose(VF a, VF b, VI m) { return vec_sel(a, b, (vector unsigned int)m); }
inline VF constant(const uint32_t* p) { return (VF)vec_ld(0, reinterpret_cast<const unsigned int*>(p)); }
}

// a x b, three rows of four each
uint32_t fast_concat(uint32_t a, uint32_t b, uint32_t to) {
    const VF b0 = load(b), b1 = load(b + 16), b2 = load(b + 32), last = constant(s_last), none = constant(s_minus);
    const VF r0 = load(a), r1 = load(a + 16), r2 = load(a + 32);
    VF x0 = vec_madd(b0, vec_splat(r0, 0), none), x1 = vec_madd(b0, vec_splat(r1, 0), none), x2 = vec_madd(b0, vec_splat(r2, 0), none);
    x0 = vec_madd(b1, vec_splat(r0, 1), x0); x1 = vec_madd(b1, vec_splat(r1, 1), x1); x2 = vec_madd(b1, vec_splat(r2, 1), x2);
    x0 = vec_madd(b2, vec_splat(r0, 2), x0); x1 = vec_madd(b2, vec_splat(r1, 2), x1); x2 = vec_madd(b2, vec_splat(r2, 2), x2);
    x0 = vec_madd(last, vec_splat(r0, 3), x0); x1 = vec_madd(last, vec_splat(r1, 3), x1); x2 = vec_madd(last, vec_splat(r2, 3), x2);
    store(x0, to); store(x1, to + 16); store(x2, to + 32); return 0;
}

// The matrix that turns back; 0 when there is none
namespace { bool turnedBack(uint32_t m, float* to) {
    const float a = at<float>(m), b = at<float>(m + 4), c = at<float>(m + 8), x = at<float>(m + 12), d = at<float>(m + 16), e = at<float>(m + 20), f = at<float>(m + 24), y = at<float>(m + 28);
    const float g = at<float>(m + 32), h = at<float>(m + 36), i = at<float>(m + 40), z = at<float>(m + 44);
    float k00 = msub(b, f, e * c), k01 = msub(c, d, f * a), k10 = msub(h, c, b * i), k11 = msub(i, a, c * g), k20 = msub(e, i, h * f), k21 = msub(f, g, i * d);
    float l0 = msub(d, h, e * g), l1 = msub(b, g, a * h), l2 = msub(a, e, b * d);
    const float det = madd(g, k00, madd(d, k10, a * k20));
    if (det == 0.0f) return false;
    float r = 1.0f / det; r = nmsub(r, det * r, r + r);
    k20 *= r; k21 *= r; k10 *= r; k11 *= r; k00 *= r; k01 *= r; l0 *= r; l1 *= r; l2 *= r;
    to[0] = k20; to[1] = k10; to[2] = k00; to[3] = nmadd(k00, z, madd(k10, y, k20 * x));
    to[4] = k21; to[5] = k11; to[6] = k01; to[7] = nmadd(k01, z, madd(k11, y, k21 * x));
    to[8] = l0; to[9] = l1; to[10] = l2; to[11] = nmadd(l2, z, madd(l1, y, l0 * x));
    return true;
} }
uint32_t fast_inverse(uint32_t m, uint32_t to, uint32_t) {
    float k[12]; if (!turnedBack(m, k)) return 0;
    for (int i = 0; i < 12; i++) at<float>(to + 4 * i) = k[i];
    return 1;
}

// A turn as a matrix
uint32_t fast_turn(uint32_t to, uint32_t q, uint32_t) {
    const float x = at<float>(q), y = at<float>(q + 4), z = at<float>(q + 8), w = at<float>(q + 12);
    const float xx = x * x, yy = y * y, zz = z * z, zw = z * w, yw = y * w, xw = x * w;
    const float n = madd(z, z, xx) + madd(w, w, yy), i = 1.0f / n, s = i * nmsub(n, i, 2.0f) * 2.0f;
    const float p01 = madd(x, y, zw), m01 = msub(x, y, zw), p02 = madd(x, z, yw), p12 = madd(y, z, xw), m02 = nmsub(yw, 2.0f, p02), m12 = nmsub(xw, 2.0f, p12);
    const float d0 = madd(z, z, xx), d1 = zz + yy, d2 = xx + yy;
    at<float>(to) = nmsub(d1, s, 1.0f); at<float>(to + 4) = m01 * s; at<float>(to + 8) = p02 * s; at<float>(to + 12) = 0;
    at<float>(to + 16) = p01 * s; at<float>(to + 20) = nmsub(d0, s, 1.0f); at<float>(to + 24) = m12 * s; at<float>(to + 28) = 0;
    at<float>(to + 32) = m02 * s; at<float>(to + 36) = p12 * s; at<float>(to + 40) = nmsub(d2, s, 1.0f); at<float>(to + 44) = 0;
    return 0;
}

// Moves the corners of a shape that hangs on two bones each, with a direction of three bytes for every corner
uint32_t fast_skin(uint32_t places, uint32_t directions, uint32_t shape, uint32_t bones) {
    const uint32_t n = at<uint16_t>(shape + 2), m = at<uint16_t>(shape + 10);
    const auto room = [](uint32_t size) -> uint32_t {       // from the game's space for such things
        const uint32_t p = (at(game::SDA - 6320) + 15) & ~15u; at(game::SDA - 6320) = p + size; at(game::SDA - 6328) = p + size - at(game::SDA - 6316); return p;
    };
    const uint32_t outP = at(places) = room(n * 12), outD = at(directions) = room(m * 3);
    uint32_t p = at(shape + 4), d = at(shape + 12), k = at(shape + 44), toP = outP, toD = outD;
    const VF none = constant(s_minus), one = constant(s_one); const VI low = (VI)constant(s_low); VF c0 = none, c1 = none, c2 = none, c3 = none; uint32_t had = 0xFFFFFFFFu;
    const VB three = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 16, 17, 18, 19}, two = {4, 5, 6, 7, 8, 9, 10, 11, 16, 17, 18, 19, 20, 21, 22, 23}, rest = {8, 9, 10, 11, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27};
    const VB bytes = {0, 1, 2, 4, 5, 6, 8, 9, 10, 12, 13, 14, 0, 0, 0, 0};
    VF P[4], D[4];
    for (uint32_t i = 0; i < n; i += 4) {
        const uint32_t now = n - i < 4 ? n - i : 4; const VC all = loadBytes(d);
        const VS lo = vec_unpackh(all), hi = vec_unpackl(all); const VI w0 = vec_unpackh(lo), w1 = vec_unpackl(lo), w2 = vec_unpackh(hi), w3 = vec_unpackl(hi);
        const VF b0 = vec_ctf(w0, 6), b1 = vec_ctf(w1, 6), b2 = vec_ctf(w2, 6), b3 = vec_ctf(w3, 6);       // twelve numbers in a row
        const VF dir[4] = {b0, vec_sld(b0, b1, 12), vec_sld(b1, b2, 8), vec_sld(b2, b3, 4)};
        for (uint32_t j = 0; j < now; j++, k += 4, p += 12) {
            const uint32_t which = at(k);
            if (which != had) {
                had = which; const uint32_t A = bones + (which >> 24) * 48, B = bones + (which >> 16 & 255) * 48; const uint32_t share = which & 0xFFFF;
                VF r0 = load(A), r1 = load(A + 16), r2 = load(A + 32);
                if (!(16384 - int32_t(share) < 17)) {       // the second bone's part is 0.001 or more
                    const unsigned int* w = reinterpret_cast<const unsigned int*>(ram(k)); const VB word = (VB)vec_lde(0, w);
                    const VF f = vec_ctf(vec_and((VI)vec_splat((VF)vec_perm(word, word, vec_lvsl(0, w)), 0), low), 14), g = vec_sub(one, f);
                    r0 = vec_madd(r0, f, vec_madd(load(B), g, none)); r1 = vec_madd(r1, f, vec_madd(load(B + 16), g, none)); r2 = vec_madd(r2, f, vec_madd(load(B + 32), g, none));
                }
                const VF u = vec_mergeh(r0, r2), v = vec_mergel(r0, r2), s0 = vec_mergeh(r1, r1), s1 = vec_mergel(r1, r1);
                c0 = vec_mergeh(u, s0); c1 = vec_mergel(u, s0); c2 = vec_mergeh(v, s1); c3 = vec_mergel(v, s1);
            }
            const VF at0 = load(p), e = dir[j];
            VF q = vec_madd(c1, vec_splat(at0, 1), none), r = vec_madd(c1, vec_splat(e, 1), none);
            q = vec_madd(c0, vec_splat(at0, 0), q); r = vec_madd(c0, vec_splat(e, 0), r);
            q = vec_madd(c2, vec_splat(at0, 2), q); r = vec_madd(c2, vec_splat(e, 2), r);
            P[j] = vec_add(c3, q); D[j] = r;
        }
        const VB q = (VB)vec_perm((VB)vec_packs(vec_packs(vec_cts(D[0], 6), vec_cts(D[1], 6)), vec_packs(vec_cts(D[2], 6), vec_cts(D[3], 6))), (VB)none, bytes);
        if (now == 4) {
            store((VF)vec_perm((VB)P[0], (VB)P[1], three), toP); store((VF)vec_perm((VB)P[1], (VB)P[2], two), toP + 16); store((VF)vec_perm((VB)P[2], (VB)P[3], rest), toP + 32);
            if (!(toD & 3)) { unsigned int* t = reinterpret_cast<unsigned int*>(ram(toD)); const VB turn = vec_perm(q, q, vec_lvsr(0, t)); vec_ste((vector unsigned int)turn, 0, t); vec_ste((vector unsigned int)turn, 4, t); vec_ste((vector unsigned int)turn, 8, t); toP += 48; toD += 12; d += 12; continue; }
        }
        unsigned char small[16] __attribute__((aligned(16))); float place[4] __attribute__((aligned(16))); vec_st(q, 0, small);
        for (uint32_t j = 0; j < now * 3; j++) *ram(toD + j) = small[j];
        for (uint32_t j = 0; j < now; j++) { vec_st(P[j], 0, place); std::memcpy(ram(toP + 12 * j), place, 12); }
        toP += 48; toD += 12; d += 12;
    }
    return 0;
}

// Plants that move in the wind. A plant is 164 bytes and a shade for each of its leaves: its place at 20, how far it bends at
// 8, the matrix of its foot at 32 and of its top at 80 (whose place is written here), the colour of its top at 128.
extern "C" void dirty_mark(uint32_t, uint32_t);
namespace {
const uint32_t s_half[4] __attribute__((aligned(16))) = {0x3F000000u, 0x3F000000u, 0x3F000000u, 0x3F000000u};
const uint32_t s_quarter[4] __attribute__((aligned(16))) = {0x3E800000u, 0x3E800000u, 0x3E800000u, 0x3E800000u};
const uint32_t s_steps[4] __attribute__((aligned(16))) = {0x47800000u, 0x47800000u, 0x47800000u, 0x47800000u};     // 65536
const uint32_t s_step[4] __attribute__((aligned(16))) = {0x37800000u, 0x37800000u, 0x37800000u, 0x37800000u};      // 1 / 65536
const uint32_t s_sine[4] __attribute__((aligned(16))) = {0x40C90FDAu, 0xC2255DDBu, 0x42A333B7u, 0xC299197Du};      // of a part of a full turn
const uint32_t s_sinf[4] __attribute__((aligned(16))) = {0x421E259Bu, 0x421E259Bu, 0x421E259Bu, 0x421E259Bu};
const uint32_t s_full[4] __attribute__((aligned(16))) = {255, 255, 255, 255};
const uint32_t s_far[4] __attribute__((aligned(16))) = {0x44160000u, 0xBBA3D70Au, 0x437F0000u, 0x40400000u};       // 600, -1 / 200, 255, 3
inline VF one32(uint32_t a) { const float* p = reinterpret_cast<const float*>(ram(a)); return vec_splat((VF)vec_lvlx(0, p), 0); }
inline void storeAny(VF v, uint32_t a) { float* p = reinterpret_cast<float*>(ram(a)); vec_stvlx(v, 0, p); vec_stvrx(v, 16, p); }
inline void storeOne(VF v, uint32_t a) { vec_ste(v, 0, reinterpret_cast<float*>(ram(a))); }     // all four are the same
inline VF lastIs(VF v, VF last) { return vec_sld(vec_sld(v, v, 12), last, 4); }                  // the first three of v and one of last's
inline void ahead(uint32_t a) { __builtin_prefetch(ram(a)); __builtin_prefetch(ram(a + 128)); }
// two colours of four bytes each, by a half
inline void twoColours(uint32_t a, VF& first, VF& second) {
    const VB none = (VB)vec_sub((VF)constant(s_half), (VF)constant(s_half)), b = (VB)load(a), h = vec_mergeh(none, b);
    first = vec_ctf((VI)vec_mergeh((VS)none, (VS)h), 1); second = vec_ctf((VI)vec_mergel((VS)none, (VS)h), 1);
}
}

// Where the tops are now: three waves that run over the ground, each a sine of the place and the time
uint32_t fast_sway(uint32_t o, uint32_t, uint32_t) {
    const uint32_t n = at(o + 1428), list = at(o + 1424), T = 0x80732D48u; if (!n) return 0;
    const VF none = constant(s_minus), quarter = constant(s_quarter), steps = constant(s_steps), step = constant(s_step), sine = constant(s_sine);
    const VF s1 = vec_splat(sine, 0), s3 = vec_splat(sine, 1), s5 = vec_splat(sine, 2), s7 = vec_splat(sine, 3), s9 = constant(s_sinf);
    const VF wide = one32(o + 1996), alongX = vec_madd(load(T), wide, none), alongZ = vec_madd(load(T + 12), wide, none);
    const VF time = vec_madd(vec_madd(load(T + 24), one32(o + 2000), none), one32(o + 1992), none), by = one32(o + 2004);
    const VF d0 = vec_madd(load(T + 36), by, none), d1 = vec_madd(load(T + 48), by, none), d2 = vec_madd(load(T + 60), by, none), d3 = load(T + 72);
    const VF u = vec_mergeh(d0, d2), v = vec_mergeh(d1, d3), dx = vec_mergeh(u, v), dy = vec_mergel(u, v), dz = vec_mergeh(vec_mergel(d0, d2), vec_mergel(d1, d3));   // the fourth: how the colour follows
    VF c0, c1; twoColours(o + 2008, c0, c1);
    const auto plant = [&](uint32_t i) -> uint32_t { return at(list + 4 * (i < n ? i : n - 1)); };
#define EACH4(X) X(0) X(1) X(2) X(3)
    for (uint32_t i = 0; i < n; i += 4) {       // four at a time: what one calculates is there when its turn comes again
#define X(k) const uint32_t e##k = plant(i + k); ahead(plant(i + k + 8));
        EACH4(X)
#undef X
#define X(k) const VF p##k = load(e##k + 20); VF a##k = vec_madd(alongX, vec_splat(p##k, 0), none);
        EACH4(X)
#undef X
#define X(k) const VF b##k = vec_madd(alongZ, vec_splat(p##k, 1), none);
        EACH4(X)
#undef X
#define X(k) a##k = vec_add(a##k, b##k);
        EACH4(X)
#undef X
#define X(k) a##k = vec_add(a##k, time);
        EACH4(X)
#undef X
#define X(k) a##k = vec_sub(a##k, vec_trunc(a##k));
        EACH4(X)
#undef X
#define X(k) a##k = vec_trunc(vec_madd(a##k, steps, none));     // the game has 65536 sines in a table: its steps, without the table
        EACH4(X)
#undef X
#define X(k) a##k = vec_madd(a##k, step, none);
        EACH4(X)
#undef X
#define X(k) a##k = vec_sub(a##k, vec_round(a##k));             // -0.5 to 0.5 of a turn
        EACH4(X)
#undef X
#define X(k) const VF m##k = vec_sub(quarter, vec_abs(vec_sub(quarter, vec_abs(a##k))));
        EACH4(X)
#undef X
#define X(k) const VF q##k = vec_madd(m##k, m##k, none);
        EACH4(X)
#undef X
#define X(k) VF r##k = vec_madd(s9, q##k, s7);
        EACH4(X)
#undef X
#define X(k) r##k = vec_madd(r##k, q##k, s5);
        EACH4(X)
#undef X
#define X(k) r##k = vec_madd(r##k, q##k, s3);
        EACH4(X)
#undef X
#define X(k) r##k = vec_madd(r##k, q##k, s1);
        EACH4(X)
#undef X
#define X(k) r##k = vec_or(vec_madd(r##k, m##k, none), vec_and(a##k, none));
        EACH4(X)
#undef X
#define X(k) VF t##k = vec_madd(dy, vec_splat(r##k, 1), none);
        EACH4(X)
#undef X
#define X(k) t##k = vec_madd(dx, vec_splat(r##k, 0), t##k);
        EACH4(X)
#undef X
#define X(k) t##k = vec_madd(dz, vec_splat(r##k, 2), t##k);
        EACH4(X)
#undef X
#define X(k) const VF w##k = vec_madd(t##k, one32(e##k + 8), none), g##k = vec_madd(c1, vec_splat(t##k, 3), c0);
        EACH4(X)
#undef X
#define X(k) const VF h##k = vec_add(p##k, w##k);
        EACH4(X)
#undef X
#define X(k) storeOne(vec_splat(h##k, 0), e##k + 92); storeOne(vec_splat(h##k, 1), e##k + 108); storeAny(vec_sld(vec_splat(h##k, 2), g##k, 12), e##k + 124);
        EACH4(X)
#undef X
    }
    return 0;
}

// The matrices and colours to draw them with: near ones whole, further ones as a line of a list that fades out
uint32_t fast_plants(uint32_t o, uint32_t, uint32_t) {
    const uint32_t n = at(o + 1428), list = at(o + 1424); at(o + 1464) = 0; at(o + 1476) = 0; at(o + 1488) = 0; if (!n) return 0;
    const VF none = constant(s_minus), last = constant(s_last), full = constant(s_full), nothing = vec_sub(last, last), v0 = load(o + 1256), v1 = load(o + 1272), v2 = load(o + 1288);
    const VF u = vec_mergeh(v0, v2), v = vec_mergel(v0, v2), w0 = vec_mergeh(v1, v1), w1 = vec_mergel(v1, v1), m0 = vec_mergeh(u, w0), m1 = vec_mergel(u, w0), m2 = vec_mergeh(v, w1), m3 = vec_mergel(v, w1);
    float back[12]; if (!turnedBack(o + 1256, back)) back[3] = back[7] = back[11] = at<float>(game::SDA - 4300);
    const float ex = back[3], ey = back[7], ez = back[11], z0 = at<float>(o + 1288), z1 = at<float>(o + 1292), z2 = at<float>(o + 1296), z3 = at<float>(o + 1300);
    VF tint, c0, c1, unused; twoColours(o + 2016, tint, unused); twoColours(o + 2008, c0, c1); const VF less = vec_sub(c0, c1), more = vec_add(c0, c1), between = vec_sub(more, less);
    const uint32_t matrices = at(o + 1436), colours = at(o + 1448), shapes = at(o + 1460), distant = at(o + 1484); uint32_t nm = 0, nc = 0, ns = 0, nd = 0;
    const auto plant = [&](uint32_t i) -> uint32_t { return at(list + 4 * (i < n ? i : n - 1)); };
    const auto place = [&](VF b0, VF b1, VF b2, uint32_t k) {       // the view and a matrix of three rows
        const uint32_t to = matrices + (nm + k) * 48;
        VF x0 = vec_madd(b0, vec_splat(v0, 0), none), x1 = vec_madd(b0, vec_splat(v1, 0), none), x2 = vec_madd(b0, vec_splat(v2, 0), none);
        x0 = vec_madd(b1, vec_splat(v0, 1), x0); x1 = vec_madd(b1, vec_splat(v1, 1), x1); x2 = vec_madd(b1, vec_splat(v2, 1), x2);
        x0 = vec_madd(b2, vec_splat(v0, 2), x0); x1 = vec_madd(b2, vec_splat(v1, 2), x1); x2 = vec_madd(b2, vec_splat(v2, 2), x2);
        x0 = vec_madd(last, vec_splat(v0, 3), x0); x1 = vec_madd(last, vec_splat(v1, 3), x1); x2 = vec_madd(last, vec_splat(v2, 3), x2);
        store(x0, to); store(x1, to + 16); store(x2, to + 32);
    };
    const auto seen = [&](VF p) { return vec_add(m3, vec_madd(m2, vec_splat(p, 2), vec_madd(m1, vec_splat(p, 1), vec_madd(m0, vec_splat(p, 0), none)))); };
    const auto three = [&](uint32_t a, uint32_t b, uint32_t c) { const VF x = one32(a), y = one32(b), z = one32(c); return vec_mergeh(vec_mergeh(x, z), y); };
    const auto put = [&](const VF* c, uint32_t k) {                 // up to four colours as bytes, with nothing to see through
        const VB q = (VB)vec_or((VI)vec_packsu(vec_packs(vec_cts(c[0], 0), vec_cts(c[1], 0)), vec_packs(vec_cts(c[2], 0), vec_cts(c[3], 0))), (VI)full); const uint32_t to = colours + nc * 4;
        if (k == 4) storeAny((VF)q, to);
        else { storeOne(vec_splat((VF)q, 0), to); if (k > 1) storeOne(vec_splat((VF)q, 1), to + 4); if (k > 2) storeOne(vec_splat((VF)q, 2), to + 8); }
        nc += k;
    };
    for (uint32_t i = 0; i < n; i += 4) {
        uint32_t e[4]; float z[4]; F32 d[4] __attribute__((aligned(16)));
#define X(k) e[k] = plant(i + k); ahead(plant(i + k + 8)); const float x##k = at<float>(e[k] + 44), y##k = at<float>(e[k] + 60), q##k = at<float>(e[k] + 76);
        EACH4(X)
#undef X
#define X(k) const float a##k = z0 * x##k, b##k = z1 * y##k, f##k = ex - x##k, g##k = ey - y##k, h##k = ez - q##k;
        EACH4(X)
#undef X
#define X(k) const float r##k = madd(z2, q##k, a##k), s##k = z3 + b##k, t##k = g##k * g##k, l##k = h##k * h##k;
        EACH4(X)
#undef X
#define X(k) const float j##k = madd(f##k, f##k, t##k); z[k] = r##k + s##k;
        EACH4(X)
#undef X
#define X(k) d[k] = j##k + l##k;
        EACH4(X)
#undef X
        for (uint32_t j = 0; j < 4 && i + j < n; j++) {
            if (z[j] > 0.0f) continue;
            const uint32_t E = e[j]; const float away = d[j];
            if (away < 250000.0f) {
                const uint32_t leaves = at(E + 4), leaf = at(E + 16), line = shapes + 8 * ns++; const VF f0 = load(E + 32), f1 = load(E + 48), f2 = load(E + 64);
                place(f0, f1, f2, 0); at<uint8_t>(line) = at<uint8_t>(E + 1); at<uint8_t>(line + 2) = at<uint8_t>(E); at<uint16_t>(line + 4) = uint16_t(nm); at<uint16_t>(line + 6) = uint16_t(nc);
                if (!leaf) {
                    place(load(E + 80), load(E + 96), load(E + 112), 1); at<uint8_t>(line + 1) = away < 2500.0f ? 0 : away < 32400.0f ? 1 : 2; nm += 2;
                    const VF to = vec_sub(load(E + 128), tint);
                    for (int32_t k = 0; k < int32_t(leaves); k += 4) {
                        const VF s = load(E + 164 + 4 * k); const VF c[4] = {vec_madd(vec_splat(s, 0), to, tint), vec_madd(vec_splat(s, 1), to, tint), vec_madd(vec_splat(s, 2), to, tint), vec_madd(vec_splat(s, 3), to, tint)};
                        put(c, leaves - k < 4 ? leaves - k : 4);
                    }
                } else {                                            // leaves with a place of their own
                    at<uint8_t>(line + 1) = 3; const VF foot = load(E + 20), top = three(E + 92, E + 108, E + 124), topColour = load(E + 128); VF c[4] = {none, none, none, none}; uint32_t have = 0;
                    for (int32_t k = 0; k < int32_t(leaves); k++) {
                        const uint32_t L = leaf + 84 * k; VF colour = topColour;
                        if (!at<uint8_t>(L + 12)) place(load(E + 80), load(E + 96), load(E + 112), k + 1);
                        else {
                            const VF own = vec_add(foot, vec_sub(load(L + 20), load(L + 56))), p = vec_madd(one32(L + 80), vec_sub(own, top), top);
                            place(lastIs(f0, vec_splat(p, 0)), lastIs(f1, vec_splat(p, 1)), lastIs(f2, vec_splat(p, 2)), k + 1); colour = vec_madd(one32(L + 84), between, less);
                        }
                        c[have++] = vec_madd(one32(E + 164 + 4 * k), vec_sub(colour, tint), tint); if (have == 4) { put(c, 4); have = 0; }
                    }
                    if (have) put(c, have);
                    nm += (int32_t(leaves) > 0 ? leaves : 0) + 1;
                }
            } else if (away < 640000.0f) {
                const uint32_t line = distant + 32 * nd++; const VF far = constant(s_far), dd = vec_splat((VF)vec_lvlx(0, reinterpret_cast<const float*>(d + j)), 0);
                const VF foot = seen(three(E + 44, E + 60, E + 76)), top = seen(three(E + 92, E + 108, E + 124)), colour = vec_madd(one32(E + 164), vec_sub(load(E + 128), tint), tint);
                VF r = vec_rsqrte(dd); const VF h = constant(s_half);   // the distance, and what is left of the plant there
                r = vec_madd(vec_madd(r, h, none), vec_sub(vec_splat(far, 3), vec_madd(vec_madd(r, r, none), dd, none)), none);
                r = vec_madd(vec_madd(r, h, none), vec_sub(vec_splat(far, 3), vec_madd(vec_madd(r, r, none), dd, none)), none);
                const VF whole = vec_splat(last, 3), left = vec_min(whole, vec_madd(vec_sub(vec_madd(dd, r, none), vec_splat(far, 0)), vec_splat(far, 1), whole));
                const VS q = vec_packs(vec_cts(lastIs(colour, vec_madd(left, vec_splat(far, 2), none)), 0), vec_cts(nothing, 0));
                storeAny(lastIs(foot, vec_splat(top, 0)), line + 4); storeOne(vec_splat(top, 1), line + 20); at(line + 24) = at(E + 12); storeOne(vec_splat((VF)vec_packsu(q, q), 0), line + 28);
                at<uint8_t>(line) = at<uint8_t>(E); at<uint16_t>(line + 2) = at<uint16_t>(o + at<uint8_t>(E + 1) * 416 + 16);
            }
        }
    }
    at(o + 1464) = ns; at(o + 1488) = nd;
    if (nm) dirty_mark(matrices, nm * 48);
    if (nc) dirty_mark(colours, nc * 4);
    return 0;
}

namespace {
inline float root(float x) {
#ifdef __PPC__
    __asm__("fsqrts %0,%1" : "=f"(x) : "f"(x)); return x;
#else
    return sqrtf(x);
#endif
}
inline double root(double x) {
#ifdef __PPC__
    __asm__("fsqrt %0,%1" : "=f"(x) : "f"(x)); return x;
#else
    return sqrt(x);
#endif
}
}
// How far a point is from a path, and where on it the nearest place lies (0x800843A8). A path is a row of points, each with
// how long the path is up to the next one; `window`: only places not much further along than `where` says already are better.
// The game goes from piece to piece and keeps the nearest. Here the distances to all pieces are calculated first, roughly
// and eight at a time; then the game's own steps are taken, to the last bit, for those pieces that can still matter.
float fast_path(uint32_t path, uint32_t point, uint32_t on, uint32_t where, float window) {
    const int32_t head = at<int16_t>(path), kind = head & 0x3FFF, count = at<int16_t>(path + 2); if (kind < 1 || kind > 4) return 0.0f;
    static const uint8_t strides[4] = {20, 28, 28, 48}, places[4] = {8, 16, 16, 0}, lengths[4] = {4, 12, 4, 36};
    const uint32_t first = at(path + 8) + places[kind - 1], stride = strides[kind - 1], length = at(path + 8) + lengths[kind - 1]; const bool closed = head < 0; const int32_t n = closed ? count : count - 1;
    if (n < 1) return 0.0f;
    const auto key = [&](int32_t i) -> uint32_t { return i < count ? first + stride * i : closed ? first : first + stride * (count - 1); };
    const float qx = at<float>(point), qy = at<float>(point + 4), qz = at<float>(point + 8), hint = where ? float(at<float>(where)) : 0.0f; const bool near = where && window > 0.0f;
    float best = 0, ax = 0, ay = 0, az = 0, bx = 0, by = 0, bz = 0; bool raw = false;     // the nearest so far; the piece it was on and the way to it

    const auto piece = [&](int32_t i) -> bool {        // the game's step; says if `best` has changed
        const uint32_t S = key(i), E = key(i + 1); const float before = i ? float(at<float>(length + stride * (i - 1))) : 0.0f;
        const float sx = at<float>(S), sy = at<float>(S + 4), sz = at<float>(S + 8), ex = at<float>(E), ey = at<float>(E + 4), ez = at<float>(E + 8);
        const float x = qx - sx, y = qy - sy, z = qz - sz, dx = ex - sx, dy = ey - sy, dz = ez - sz, dd = madd(dz, dz, madd(dx, dx, dy * dy));
        float nx, ny, nz, d;
        if (madd(z, dz, madd(x, dx, y * dy)) < 0.0f || dd <= 0.0f) { nx = sx; ny = sy; nz = sz; d = madd(z, z, madd(x, x, y * y)); }
        else {
            const float u = ex - qx, v = ey - qy, w = ez - qz;
            if (madd(dz, w, madd(dx, u, dy * v)) < 0.0f) { nx = ex; ny = ey; nz = ez; d = madd(w, w, madd(u, u, v * v)); }
            else {
                const float t = madd(dz, z, madd(dx, x, dy * y)) / dd; nx = madd(dx, t, sx); ny = madd(dy, t, sy); nz = madd(dz, t, sz);
                const float a = qx - nx, b = qy - ny, c = qz - nz; d = madd(c, c, madd(a, a, b * b));
            }
        }
        const auto along = [&] { const float a = nx - sx, b = ny - sy, c = nz - sz; return root(madd(a, a, b * b) + c * c); };
        const auto keep = [&] { best = d; if (on) { at<float>(on) = nx; at<float>(on + 4) = ny; at<float>(on + 8) = nz; } };
        if (before <= 0.0f) { keep(); if (where) at<float>(where) = before + along(); return true; }
        if (near) {
            const float a = nx - qx, b = ny - qy, c = nz - qz;
            if (window >= root(madd(a, a, b * b) + c * c)) {
                const float p = before + along(); if (!(__builtin_fabsf(float(at<float>(where)) - hint) > __builtin_fabsf(p - hint))) return false;
                at<float>(where) = p; keep(); return true;
            }
            if (!(d < best)) return false;
            keep(); at<float>(where) = before + along(); return true;
        }
        if (!(d <= best)) return false;
        const float rx = qx - nx, ry = qy - ny, rz = qz - nz;
        if (d == best) {    // the corner of two pieces: the one that the point lies more beside
            const auto one = [&](float& a, float& b, float& c) { const float l = madd(c, c, madd(a, a, b * b)); if (l > 9.999999747378752e-05f) { const float r = 1.0f / root(l); a *= r; b *= r; c *= r; } };
            float cx = rx, cy = ry, cz = rz, fx = dx, fy = dy, fz = dz; one(cx, cy, cz); one(fx, fy, fz); if (raw) { one(bx, by, bz); one(ax, ay, az); raw = false; }
            const float now = __builtin_fabsf(madd(cz, fz, madd(cx, fx, cy * fy))), then = __builtin_fabsf(madd(az, bz, madd(ax, bx, ay * by)));
            if (!(now < 0.01744999922811985f) && !(now < then)) return false;
            ax = fx; ay = fy; az = fz; bx = cx; by = cy; bz = cz;
        } else { ax = dx; ay = dy; az = dz; bx = rx; by = ry; bz = rz; raw = true; }
        keep(); if (where) { float a = along(); if (a <= 0.009999999776482582f) a = 0.009999999776482582f; at<float>(where) = a + before; }
        return true;
    };

    enum { MOST = 1024 }; bool all = n < 4 || n > MOST;
    if (!all) {
        VF D[MOST / 4 + 2]; const VF none = constant(s_minus), full = constant(s_one), two = vec_add(full, full), zero = vec_sub(full, full), px = one32(point), py = one32(point + 4), pz = one32(point + 8);
        VF lx = one32(first), ly = one32(first + 4), lz = one32(first + 8), wide = zero, least; uint32_t sign = 0;
        for (uint32_t a = 0; a < 6 * 128; a += 128) __builtin_prefetch(ram(first + a));
        for (int32_t i = 0; i < n; i += 8) {
            for (uint32_t a = 0; a < 8 * stride; a += 128) __builtin_prefetch(ram(first + stride * i + 768 + a));
            for (int32_t j = i; j < i + 8 && j + 1 < n; j++) { const uint32_t l = at(length + stride * j); sign |= l | (l - 1); }
#define TWICE(X) X(0) X(1)
#define X(k) const VF a##k = load(key(i + 4 * k + 1)), b##k = load(key(i + 4 * k + 2)), c##k = load(key(i + 4 * k + 3)), d##k = load(key(i + 4 * k + 4));
            TWICE(X)
#undef X
#define X(k) const VF e##k = vec_mergeh(a##k, c##k), f##k = vec_mergeh(b##k, d##k), g##k = vec_mergel(a##k, c##k), h##k = vec_mergel(b##k, d##k); \
             const VF ex##k = vec_mergeh(e##k, f##k), ey##k = vec_mergel(e##k, f##k), ez##k = vec_mergeh(g##k, h##k); \
             const VF sx##k = vec_sld(lx, ex##k, 12), sy##k = vec_sld(ly, ey##k, 12), sz##k = vec_sld(lz, ez##k, 12); lx = ex##k; ly = ey##k; lz = ez##k;
            TWICE(X)
#undef X
#define X(k) const VF dx##k = vec_sub(ex##k, sx##k), dy##k = vec_sub(ey##k, sy##k), dz##k = vec_sub(ez##k, sz##k), x##k = vec_sub(px, sx##k), y##k = vec_sub(py, sy##k), z##k = vec_sub(pz, sz##k);
            TWICE(X)
#undef X
#define X(k) VF l##k = vec_madd(dy##k, dy##k, none), t##k = vec_madd(y##k, dy##k, none);
            TWICE(X)
#undef X
#define X(k) l##k = vec_madd(dx##k, dx##k, l##k); t##k = vec_madd(x##k, dx##k, t##k);
            TWICE(X)
#undef X
#define X(k) l##k = vec_madd(dz##k, dz##k, l##k); t##k = vec_madd(z##k, dz##k, t##k);
            TWICE(X)
#undef X
#define X(k) VF r##k = vec_re(l##k); wide = vec_max(wide, l##k);
            TWICE(X)
#undef X
#define X(k) VF m##k = vec_sub(two, vec_madd(l##k, r##k, none));
            TWICE(X)
#undef X
#define X(k) r##k = vec_madd(r##k, m##k, none);
            TWICE(X)
#undef X
#define X(k) t##k = vec_madd(t##k, r##k, none);
            TWICE(X)
#undef X
#define X(k) t##k = vec_max(zero, vec_min(full, (VF)vec_and((VI)vec_cmpgt(l##k, zero), (VI)t##k)));
            TWICE(X)
#undef X
#define X(k) const VF u##k = vec_sub(px, vec_madd(dx##k, t##k, sx##k)), v##k = vec_sub(py, vec_madd(dy##k, t##k, sy##k)), w##k = vec_sub(pz, vec_madd(dz##k, t##k, sz##k));
            TWICE(X)
#undef X
#define X(k) VF q##k = vec_madd(v##k, v##k, none);
            TWICE(X)
#undef X
#define X(k) q##k = vec_madd(u##k, u##k, q##k);
            TWICE(X)
#undef X
#define X(k) q##k = vec_madd(w##k, w##k, q##k); D[i / 4 + k] = q##k;
            TWICE(X)
#undef X
#undef TWICE
            least = i ? vec_min(least, vec_min(q0, q1)) : vec_min(q0, q1);
        }
        F32 k[8] __attribute__((aligned(16)));
        least = vec_min(least, vec_sld(least, least, 8)); wide = vec_max(wide, vec_sld(wide, wide, 8)); vec_st(vec_min(least, vec_sld(least, least, 4)), 0, k); vec_st(vec_max(wide, vec_sld(wide, wide, 4)), 0, k + 4);
        // what the rough way may be off by: some last places of the largest numbers in it
        const float coarse = __builtin_fabsf(qx) + __builtin_fabsf(qy) + __builtin_fabsf(qz) + root(k[4]);
        const auto upTo = [&](float d) { const float r = root(d); const float s = r + (coarse + 3 * r) * 1.9073486e-6f; return s * s; };
        float limit = upTo(near ? 0.0f : float(k[0])); all = sign >> 31 || !(limit < 1e30f) || !(float(k[0]) < 1e30f);
        if (!all) {
            const auto next = [&] { if (near) limit = upTo(best > window * window ? best : window * window); for (int j = 0; j < 4; j++) k[j] = limit; return (VF)vec_ld(0, reinterpret_cast<const float*>(k)); };
            piece(0); VF most = next(); const F32* one = reinterpret_cast<const F32*>(D);
            for (int32_t i = 0; i < n; i += 4) if (vec_any_le(D[i / 4], most))
                for (int32_t j = i ? i : 1; j < i + 4 && j < n; j++) if (one[j] <= limit && piece(j) && near) most = next();
        }
    }
    if (all) for (int32_t i = 0; i < n; i++) piece(i);
    return best > 0.0f ? float(1.0 / root(double(best)) * best) : 0.0f;
}

// A controller's movements: a ring of 640 times three numbers. The game looks at the last hundred of them in every step, through
// memory each time, which costs a PS3 more than the sums do.
// The least and the most of each number, and how long ago that was; `slot`: which controller's, times four
void fast_reach(uint32_t rings, uint32_t slot, uint32_t next, uint32_t range, uint32_t when) {
    const uint32_t ring = at(rings + slot); int32_t i = next; VF most = load(range), least = load(range + 12); VI mostAt = (VI)load(when), leastAt = (VI)load(when + 12);
    const VF one = constant(s_one); VF ago = vec_sub(one, one); VF mostF = vec_ctf(mostAt, 0), leastF = vec_ctf(leastAt, 0);
    for (int n = 0; n < 100; n++) {
        if (--i < 0) i = 639;
        const VF v = load(ring + 12 * i); const VI more = (VI)vec_cmpgt(v, most), less = (VI)vec_cmpgt(least, v);
        most = choose(most, v, more); mostF = choose(mostF, ago, more); least = choose(least, v, less); leastF = choose(leastF, ago, less); ago = vec_add(ago, one);
    }
    float out[8] __attribute__((aligned(16))); int32_t of[8] __attribute__((aligned(16)));
    vec_st(most, 0, out); vec_st(least, 16, out); vec_st(vec_cts(mostF, 0), 0, of); vec_st(vec_cts(leastF, 0), 16, of);
    std::memcpy(ram(range), out, 12); std::memcpy(ram(range + 12), out + 4, 12); std::memcpy(ram(when), of, 12); std::memcpy(ram(when + 12), of + 4, 12);
}

// Where each number began to rise, or to fall, from beyond a limit and went on for more than a certain way: the first time of
// each, how high it had been and how long ago. One limit for all three. Nothing begins while all three are within their limits, and that is most of the time.
void fast_swing(uint32_t rings, uint32_t slot, uint32_t next, uint32_t limits, uint32_t peaks, uint32_t when) {
    const uint32_t ring = at(rings + slot); const float far = at<float>(game::SDA - 31164); const float most = at<float>(limits); const VF limit = vec_splat(load(limits), 0), below = vec_sub(vec_sub(limit, limit), limit);
    float peak[6] = {0, 0, 0, 0, 0, 0}, way[3] = {0, 0, 0}; int32_t ago[6] = {0, 0, 0, 0, 0, 0}, since[3] = {0, 0, 0}; int dir[3] = {0, 0, 0}, busy = 0; uint32_t done = 0;
    int32_t i = next; uint32_t before = 0, now = ring + 12 * i;
    for (int n = 0; n < 100; n++) {
        if (--i < 0) i = 639;
        const uint32_t then = ring + 12 * i; const VF v = load(now);
        if (busy || vec_any_le(limit, v) || vec_any_le(v, below)) for (int k = 0; k < 3; k++) {
            const uint32_t up = 1u << k, down = 8u << k; if ((done & (up | down)) == (up | down)) continue;
            const float here = at<float>(now + 4 * k), there = at<float>(then + 4 * k), d = here - there;
            if (dir[k]) {
                const bool on = dir[k] > 0 ? d > 0.0f : d < 0.0f; if (on) { way[k] += d; continue; }
                const int q = dir[k] > 0 ? k : k + 3; if (__builtin_fabsf(way[k]) > far) { ago[q] = since[k]; peak[q] = way[k] + there; done |= 1u << q; }
                dir[k] = 0; since[k] = 0; busy--;
            }
            if (!before) continue;      // nothing came before the first
            const float was = at<float>(before + 4 * k) - here;
            if (d > 0.0f && was < 0.0f && here >= most && !ago[k] && !(done & up)) { way[k] = d; dir[k] = 1; since[k] = n; busy++; }
            else if (d < 0.0f && was > 0.0f && here <= -most && !ago[k + 3] && !(done & down)) { way[k] = d; dir[k] = -1; since[k] = n; busy++; }
        }
        if (done == 63) break;
        before = now; now = then;
    }
    for (int k = 0; k < 6; k++) { at<float>(peaks + 4 * k) = peak[k]; at<uint32_t>(when + 4 * k) = uint32_t(ago[k]); }
}
