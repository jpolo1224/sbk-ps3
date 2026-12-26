// The game's matrix products, turns and skinning for a PS3 (see fast.cpp). The Wii calculates two floats at once and turns
// bytes into floats while it loads them; on a PS3 both take many steps through memory. The sums are the game's own, in its
// order, so that what comes out is the same to the last bit.
#ifndef FAST_TEST
#include "game_image.h"
#include "ps3_runtime.h"
#include <altivec.h>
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
uint32_t fast_inverse(uint32_t m, uint32_t to, uint32_t) {
    const float a = at<float>(m), b = at<float>(m + 4), c = at<float>(m + 8), x = at<float>(m + 12), d = at<float>(m + 16), e = at<float>(m + 20), f = at<float>(m + 24), y = at<float>(m + 28);
    const float g = at<float>(m + 32), h = at<float>(m + 36), i = at<float>(m + 40), z = at<float>(m + 44);
    float k00 = msub(b, f, e * c), k01 = msub(c, d, f * a), k10 = msub(h, c, b * i), k11 = msub(i, a, c * g), k20 = msub(e, i, h * f), k21 = msub(f, g, i * d);
    float l0 = msub(d, h, e * g), l1 = msub(b, g, a * h), l2 = msub(a, e, b * d);
    const float det = madd(g, k00, madd(d, k10, a * k20));
    if (det == 0.0f) return 0;
    float r = 1.0f / det; r = nmsub(r, det * r, r + r);
    k20 *= r; k21 *= r; k10 *= r; k11 *= r; k00 *= r; k01 *= r; l0 *= r; l1 *= r; l2 *= r;
    const float t0 = nmadd(k00, z, madd(k10, y, k20 * x)), t1 = nmadd(k01, z, madd(k11, y, k21 * x)), t2 = nmadd(l2, z, madd(l1, y, l0 * x));
    at<float>(to) = k20; at<float>(to + 4) = k10; at<float>(to + 8) = k00; at<float>(to + 12) = t0;
    at<float>(to + 16) = k21; at<float>(to + 20) = k11; at<float>(to + 24) = k01; at<float>(to + 28) = t1;
    at<float>(to + 32) = l0; at<float>(to + 36) = l1; at<float>(to + 40) = l2; at<float>(to + 44) = t2;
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
