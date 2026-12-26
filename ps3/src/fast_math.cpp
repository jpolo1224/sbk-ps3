// The game's matrix products, turns and skinning for a PS3 (see fast.cpp). The Wii calculates two floats at once and turns
// bytes into floats while it loads them; on a PS3 both take many steps through memory. The sums are the game's own, in its
// order, so that what comes out is the same to the last bit.
#ifndef FAST_TEST
#include "game_image.h"
#include "ps3_runtime.h"
#include <altivec.h>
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
