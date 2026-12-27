// The movie player's heaviest functions for a PS3's vector unit (see fast.cpp). The game decodes its movies on the main
// processor, one number after another and most of it through tables in memory. What comes out here is the same, except for
// colours: they come from whole numbers instead of floats, and one in 400 is one step of 255 away.
#ifndef FAST_TEST
#include "game_image.h"
#include "ps3_runtime.h"
#include <altivec.h>
typedef signed short S16;       // in the test: one with its bytes in a PS3's order
typedef signed int S32;
static inline void clearLine(void* p) { __asm__ volatile("dcbz 0,%0" : : "b"(p) : "memory"); }
#endif
#include <cstdint>
#include <cstring>

typedef vector unsigned char VB; typedef vector signed int VI; typedef vector signed short VS; typedef vector signed char VC;
namespace {
template <class T> inline const T* place(uint32_t a) { return reinterpret_cast<const T*>(ram(a)); }
inline VB bytes(uint32_t a) { const unsigned char* p = place<unsigned char>(a); return (VB)vec_or(vec_lvlx(0, p), vec_lvrx(16, p)); }
inline VS shorts(uint32_t a) { return (VS)bytes(a); }
inline void put(VB v, uint32_t a) { unsigned char* p = const_cast<unsigned char*>(place<unsigned char>(a)); if (a & 15) { vec_stvlx(v, 0, p); vec_stvrx(v, 16, p); } else vec_st(v, 0, p); }
// eight bytes at a multiple of 8: the first eight of v
inline void half(VB v, uint32_t a) { if (a & 8) v = vec_sld(v, v, 8); unsigned int* p = const_cast<unsigned int*>(place<unsigned int>(a)); vec_ste((VI)v, 0, reinterpret_cast<signed int*>(p)); vec_ste((VI)v, 4, reinterpret_cast<signed int*>(p)); }

#define LINE __attribute__((aligned(16)))
const unsigned char s_none[16] LINE = {0}, s_full[16] LINE = {255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255};
const unsigned char s_firsts[16] LINE = {0, 1, 2, 3, 4, 5, 6, 7, 16, 17, 18, 19, 20, 21, 22, 23}, s_seconds[16] LINE = {8, 9, 10, 11, 12, 13, 14, 15, 24, 25, 26, 27, 28, 29, 30, 31};
const unsigned char s_tops[16] LINE = {0, 1, 4, 5, 8, 9, 12, 13, 16, 17, 20, 21, 24, 25, 28, 29};
inline VB constant(const unsigned char* p) { return vec_ld(0, p); }
inline VS constant(const S16* p) { return vec_ld(0, reinterpret_cast<const signed short*>(p)); }
inline VI constant(const S32* p) { return vec_ld(0, reinterpret_cast<const signed int*>(p)); }

// The inverse transform of eight numbers, eight of them at a time. The game multiplies by constants of 17 to 19 bits and keeps
// 32 bits of what comes out. Each constant is a small whole number of 65536ths and a rest of 16 bits here: the rests are
// multiplied and added up in 32 bits, the whole numbers are added in 16, and both meet above the point.
#define FOUR(a, b) {a, b, a, b, a, b, a, b}
const S16 s_odd[7][8] LINE = {FOUR(-9977, -15377), FOUR(15377, 9977), FOUR(-28413, -11769), FOUR(23013, 17169), FOUR(13036, 21746), FOUR(32546, -1792), FOUR(-27146, 27146)};
const S32 s_half[4] LINE = {32768, 32768, 32768, 32768};
const S16 s_32[8] LINE = {32, 32, 32, 32, 32, 32, 32, 32}, s_6[8] LINE = {6, 6, 6, 6, 6, 6, 6, 6};

template <bool ROWS> inline void turn(VS* c) {
    const VB tops = constant(s_tops); const VI round = ROWS ? constant(s_half) : (VI)constant(s_none);
    const VS a13 = vec_mergeh(c[1], c[3]), b13 = vec_mergel(c[1], c[3]), a57 = vec_mergeh(c[5], c[7]), b57 = vec_mergel(c[5], c[7]), a26 = vec_mergeh(c[2], c[6]), b26 = vec_mergel(c[2], c[6]);
    const VI none = (VI)constant(s_none); const VS k0 = constant(s_odd[0]), k1 = constant(s_odd[1]), k2 = constant(s_odd[2]), k3 = constant(s_odd[3]), k4 = constant(s_odd[4]), k5 = constant(s_odd[5]), k6 = constant(s_odd[6]);
    const VI o1a = vec_msum(a57, k1, vec_msum(a13, k0, none)), o1b = vec_msum(b57, k1, vec_msum(b13, k0, none));
    const VI o2a = vec_msum(a57, k3, vec_msum(a13, k2, none)), o2b = vec_msum(b57, k3, vec_msum(b13, k2, none));
    const VI o3a = vec_msum(a57, k5, vec_msum(a13, k4, none)), o3b = vec_msum(b57, k5, vec_msum(b13, k4, none));
    const VI ma = vec_msum(a26, k6, none), mb = vec_msum(b26, k6, none);
    const VI pa = vec_add(round, ma), pb = vec_add(round, mb), na = vec_sub(round, ma), nb = vec_sub(round, mb);
    const auto top = [&](VI a, VI b) -> VS { return (VS)vec_perm((VB)a, (VB)b, tops); };
    const VS r1 = top(vec_add(na, o1a), vec_add(nb, o1b)), r6 = top(vec_sub(na, o1a), vec_sub(nb, o1b)), r2 = top(vec_add(pa, o2a), vec_add(pb, o2b)), r5 = top(vec_sub(pa, o2a), vec_sub(pb, o2b));
    const VS r3 = top(vec_add(round, o3a), vec_add(round, o3b)), r4 = top(vec_sub(round, o3a), vec_sub(round, o3b));
    // the whole numbers
    const VS c52 = vec_add(c[5], c[5]), c72 = vec_add(c[7], c[7]), c75 = vec_add(vec_add(c72, c72), c[7]), c62 = vec_add(c[6], c[6]);
    const VS h0 = vec_add(vec_add(c[1], c[3]), vec_add(c[5], c[7])), h1 = vec_sub(vec_sub(c[1], c52), vec_add(c72, c[7])), h2 = vec_add(vec_sub(c[1], c[3]), vec_add(c72, c72)), h3 = vec_sub(vec_sub(c[5], c[3]), c75);
    VS sum = vec_add(c[0], c[4]), dif = vec_sub(c[0], c[4]); const VS s26 = vec_add(c[2], c[6]);
    if (!ROWS) { const VS k = constant(s_32); sum = vec_add(sum, k); dif = vec_add(dif, k); }
    const VS e0 = vec_add(sum, s26), e3 = vec_sub(sum, s26), e1 = vec_sub(dif, c62), e2 = vec_add(dif, c62);
    c[0] = vec_add(e0, h0); c[7] = vec_sub(e0, h0); c[1] = vec_add(r1, vec_add(e1, h1)); c[6] = vec_add(r6, vec_sub(e1, h1));
    c[2] = vec_add(r2, vec_add(e2, h2)); c[5] = vec_add(r5, vec_sub(e2, h2)); c[3] = vec_add(r3, vec_add(e3, h3)); c[4] = vec_add(r4, vec_sub(e3, h3));
    if (!ROWS) { const vector unsigned short six = (vector unsigned short)constant(s_6);
        c[0] = vec_sra(c[0], six); c[1] = vec_sra(c[1], six); c[2] = vec_sra(c[2], six); c[3] = vec_sra(c[3], six); c[4] = vec_sra(c[4], six); c[5] = vec_sra(c[5], six); c[6] = vec_sra(c[6], six); c[7] = vec_sra(c[7], six); }
}
inline void across(VS* c) {     // lines become columns
    const VS a0 = vec_mergeh(c[0], c[4]), a1 = vec_mergel(c[0], c[4]), a2 = vec_mergeh(c[1], c[5]), a3 = vec_mergel(c[1], c[5]), a4 = vec_mergeh(c[2], c[6]), a5 = vec_mergel(c[2], c[6]), a6 = vec_mergeh(c[3], c[7]), a7 = vec_mergel(c[3], c[7]);
    const VS b0 = vec_mergeh(a0, a4), b1 = vec_mergel(a0, a4), b2 = vec_mergeh(a1, a5), b3 = vec_mergel(a1, a5), b4 = vec_mergeh(a2, a6), b5 = vec_mergel(a2, a6), b6 = vec_mergeh(a3, a7), b7 = vec_mergel(a3, a7);
    c[0] = vec_mergeh(b0, b4); c[1] = vec_mergel(b0, b4); c[2] = vec_mergeh(b1, b5); c[3] = vec_mergel(b1, b5); c[4] = vec_mergeh(b2, b6); c[5] = vec_mergel(b2, b6); c[6] = vec_mergeh(b3, b7); c[7] = vec_mergel(b3, b7);
}

// what the colours are made of, 8192 for one step: y, then Cb and Cr
const S16 s_y[8] LINE = FOUR(9539, 9539), s_red[8] LINE = FOUR(0, 13075), s_green[8] LINE = FOUR(-3208, -6659), s_blue[8] LINE = FOUR(16525, 0);
#define ALL(x) {x, x, x, x}
const S32 s_red0[4] LINE = ALL(-148554 - 128 * 13075), s_green0[4] LINE = ALL(-148554 + 128 * (3208 + 6659)), s_blue0[4] LINE = ALL(-148550 - 128 * 16525), s_13[4] LINE = ALL(13);
struct Chroma { VI r[4], g[4], b[4]; };
inline void chroma(uint32_t cb, uint32_t cr, Chroma& o) {
    const VB none = constant(s_none); const VS u = (VS)vec_mergeh(none, bytes(cb)), v = (VS)vec_mergeh(none, bytes(cr)), a = vec_mergeh(u, v), b = vec_mergel(u, v);
    const auto part = [&](const S16* k, const S32* from, VI* to) { const VS by = constant(k); const VI f = constant(from), x = vec_msum(a, by, f), y = vec_msum(b, by, f); to[0] = vec_mergeh(x, x); to[1] = vec_mergel(x, x); to[2] = vec_mergeh(y, y); to[3] = vec_mergel(y, y); };
    part(s_red, s_red0, o.r); part(s_green, s_green0, o.g); part(s_blue, s_blue0, o.b);
}
struct Line { VB arh, arl, gbh, gbl; };
inline Line colours(uint32_t at, const Chroma& c) {
    const VB none = constant(s_none), y = bytes(at), full = constant(s_full); const VS h = (VS)vec_mergeh(none, y), l = (VS)vec_mergel(none, y), zero = (VS)none, by = constant(s_y); const VI nothing = (VI)none;
    const VI y0 = vec_msum(vec_mergeh(zero, h), by, nothing), y1 = vec_msum(vec_mergel(zero, h), by, nothing), y2 = vec_msum(vec_mergeh(zero, l), by, nothing), y3 = vec_msum(vec_mergel(zero, l), by, nothing);
    const vector unsigned int down = (vector unsigned int)constant(s_13);
    const auto part = [&](const VI* k) -> VB { return vec_packsu(vec_packs(vec_sra(vec_add(y0, k[0]), down), vec_sra(vec_add(y1, k[1]), down)), vec_packs(vec_sra(vec_add(y2, k[2]), down), vec_sra(vec_add(y3, k[3]), down))); };
    const VB r = part(c.r), g = part(c.g), b = part(c.b);
    return {vec_mergeh(full, r), vec_mergel(full, r), vec_mergeh(g, b), vec_mergel(g, b)};
}

inline VB clip(VB from, uint32_t rest) {        // the first eight, with what is left to add
    const VS a = (VS)vec_mergeh(constant(s_none), from), x = vec_add(a, shorts(rest)); return vec_packsu(x, x);
}

// Where a picture before or after this one is copied from: the place, the next one (a line or a column on), and how far lines are apart
struct From { uint32_t to, by, a, b; };
inline From from(uint32_t o) { return {at(o + 24), at(o + 32), at(o + 36), at(o + 40)}; }
template <class F> inline uint32_t small(uint32_t o, F line) {     // 8 by 8
    From f = from(o); const VB firsts = constant(s_firsts);
    for (int i = 0; i < 4; i++, f.to += 16) { const VB x = line(f.a, f.b); f.a += f.by; f.b += f.by; const VB y = line(f.a, f.b); f.a += f.by; f.b += f.by; put(vec_perm(x, y, firsts), f.to); }
    return 0;
}
template <class F> inline uint32_t large(uint32_t o, F line) {     // 16 by 16, into four of 8 by 8
    From f = from(o); const VB firsts = constant(s_firsts), seconds = constant(s_seconds);
    for (int i = 0; i < 8; i++, f.to += i == 4 ? 80 : 16) {
        const VB x = line(f.a, f.b); f.a += f.by; f.b += f.by; const VB y = line(f.a, f.b); f.a += f.by; f.b += f.by;
        put(vec_perm(x, y, firsts), f.to); put(vec_perm(x, y, seconds), f.to + 64);
    }
    return 0;
}
inline VB same(uint32_t a, uint32_t) { return bytes(a); }
inline VB down(uint32_t a, uint32_t b) { return vec_avg(bytes(a), bytes(b)); }
inline VB beside(uint32_t a, uint32_t) { return vec_avg(bytes(a), bytes(a + 1)); }
// (a + b + c + d + 2) / 4: the mean of two means that are rounded up is one too much where either was, and both ends differ
const unsigned char s_ones[16] LINE = {1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1};
inline VB both(uint32_t a, uint32_t b) {
    const VB p = bytes(a), q = bytes(a + 1), r = bytes(b), s = bytes(b + 1), x = vec_avg(p, q), y = vec_avg(r, s);
    return vec_sub(vec_avg(x, y), vec_and(vec_and(vec_or(vec_xor(p, q), vec_xor(r, s)), vec_xor(x, y)), constant(s_ones)));
}
}

// 64 numbers, lines first
uint32_t movie_turn(uint32_t block, uint32_t) {
    VS c[8]; for (int i = 0; i < 8; i++) c[i] = shorts(block + 16 * i);
    across(c); turn<true>(c); across(c); turn<false>(c);
    for (int i = 0; i < 8; i++) put((VB)c[i], block + 16 * i);
    return 0;
}

// A whole picture: a plane of brightness and two of colour, half as wide and high, into the Wii's 4 by 4 squares
uint32_t movie_colours(uint32_t src, uint32_t dst) {
    const uint32_t yBy = at(src + 16), cBy = at(src + 32) & ~1u, wide = int(at(src + 8)) / 4, high = int(at(dst + 12)) / 4, over = (at(dst + 16) - at(dst + 8)) * 16 & ~3u, yLine = yBy & ~3u;
    uint32_t y = at(src + 4), cb = at(src + 20), cr = at(src + 36), to = at(dst + 4); const VB firsts = constant(s_firsts), seconds = constant(s_seconds);
    if (int(wide) <= 0 || int(high) <= 0) return 0;
    for (uint32_t row = 0; row < high; row++) {
        uint32_t y0 = y, u = cb, v = cr;
        for (uint32_t left = wide; left; y0 += 16, u += 8, v += 8) {
            unsigned char part[128] __attribute__((aligned(128))); const uint32_t n = left < 4 ? left : 4; unsigned char* o = n == 4 && !(to & 15) ? const_cast<unsigned char*>(place<unsigned char>(to)) : part;
            if (!(uintptr_t(o) & 127) && o != part) clearLine(o);
            Chroma c; chroma(u, v, c); const Line a = colours(y0, c), b = colours(y0 + yLine, c); const uint32_t two = 2 * yBy & ~7u;
            chroma(u + cBy, v + cBy, c); const Line d = colours(y0 + two, c), e = colours(y0 + two + yLine, c);
            vec_st(vec_perm(a.arh, b.arh, firsts), 0, o); vec_st(vec_perm(d.arh, e.arh, firsts), 16, o); vec_st(vec_perm(a.gbh, b.gbh, firsts), 32, o); vec_st(vec_perm(d.gbh, e.gbh, firsts), 48, o);
            vec_st(vec_perm(a.arh, b.arh, seconds), 64, o); vec_st(vec_perm(d.arh, e.arh, seconds), 80, o); vec_st(vec_perm(a.gbh, b.gbh, seconds), 96, o); vec_st(vec_perm(d.gbh, e.gbh, seconds), 112, o);
            // the other two squares
            if (n > 2) {
                unsigned char* q = o == part ? part : o + 128; if (o == part) { std::memcpy(ram(to), part, 128); to += 128; } else if (!(uintptr_t(q) & 127)) clearLine(q);
                vec_st(vec_perm(a.arl, b.arl, firsts), 0, q); vec_st(vec_perm(d.arl, e.arl, firsts), 16, q); vec_st(vec_perm(a.gbl, b.gbl, firsts), 32, q); vec_st(vec_perm(d.gbl, e.gbl, firsts), 48, q);
                vec_st(vec_perm(a.arl, b.arl, seconds), 64, q); vec_st(vec_perm(d.arl, e.arl, seconds), 80, q); vec_st(vec_perm(a.gbl, b.gbl, seconds), 96, q); vec_st(vec_perm(d.gbl, e.gbl, seconds), 112, q);
                if (o == part) { std::memcpy(ram(to), part, 64 * (n - 2)); to += 64 * (n - 2); } else to += 256;
            } else { std::memcpy(ram(to), part, 64 * n); to += 64 * n; }
            left -= n;
        }
        y += 4 * wide + ((4 * yBy - at(src + 8)) & ~3u); cb += 2 * at(src + 32) & ~3u; cr += 2 * at(src + 32) & ~3u; to += over;
    }
    return 0;
}

// Six squares of 8 by 8 into the picture: numbers alone
uint32_t movie_squares(uint32_t rest, uint32_t places, uint32_t) {
    for (int k = 0; k < 6; k++, places += 8) { uint32_t to = at(places + 4); const uint32_t by = at(places + 8);
        for (int i = 0; i < 4; i++, rest += 32, to += 2 * by) { const VB x = vec_packsu(shorts(rest), shorts(rest + 16)); half(x, to); half(vec_sld(x, x, 8), to + by); } }
    return 0;
}
// a copy with what is left to add, for the squares that `with` has a bit for, from its top
uint32_t movie_one(uint32_t o, uint32_t places, uint32_t with) {
    uint32_t rest = at(o + 4), a = at(o + 8);
    for (int k = 0; k < 6; k++, places += 8, with <<= 1, rest += 128, a += 64) { uint32_t to = at(places + 4); const uint32_t by = at(places + 8);
        if (int(with) < 0) for (int i = 0; i < 8; i++, to += by) half(clip(bytes(a + 8 * i), rest + 16 * i), to);
        else for (int i = 0; i < 8; i += 2, to += 2 * by) { const VB x = bytes(a + 8 * i); half(x, to); half(vec_sld(x, x, 8), to + by); } }
    return 0;
}
// the same from the mean of two
uint32_t movie_two(uint32_t o, uint32_t places, uint32_t with) {
    uint32_t rest = at(o + 4), a = at(o + 8), b = at(o + 12);
    for (int k = 0; k < 6; k++, places += 8, with <<= 1, rest += 128, a += 64, b += 64) { uint32_t to = at(places + 4); const uint32_t by = at(places + 8);
        for (int i = 0; i < 8; i += 2, to += 2 * by) { const VB x = vec_avg(bytes(a + 8 * i), bytes(b + 8 * i)), y = vec_sld(x, x, 8);
            if (int(with) < 0) { half(clip(x, rest + 16 * i), to); half(clip(y, rest + 16 * i + 16), to + by); } else { half(x, to); half(y, to + by); } } }
    return 0;
}
uint32_t movie_8(uint32_t o) { return small(o, same); }
uint32_t movie_8_down(uint32_t o) { return small(o, down); }
uint32_t movie_8_right(uint32_t o) { return small(o, beside); }
uint32_t movie_8_both(uint32_t o) { return small(o, both); }
uint32_t movie_16(uint32_t o) { return large(o, same); }
uint32_t movie_16_down(uint32_t o) { return large(o, down); }
uint32_t movie_16_right(uint32_t o) { return large(o, beside); }
uint32_t movie_16_both(uint32_t o) { return large(o, both); }
