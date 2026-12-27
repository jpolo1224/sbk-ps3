// Small functions of the game's that it runs all the time, written for a PS3. The game's code comes here almost straight
// away (glue.S: ps3_fast_entry), without the whole context being kept: they take whole numbers and pointers only, and use
// no float that a function has to leave as it was. Their order is that of game::FAST (game_image.h).
#ifndef FAST_TEST
#include "game_image.h"
#include "ps3_runtime.h"
#include <altivec.h>
#endif
#include <cstdint>
#include <cstring>
extern "C" void dirty_mark(uint32_t, uint32_t);   // ps3/gx/src: what of the game's memory is new

namespace {
using W = uint32_t __attribute__((may_alias));

// The game copies byte by byte, from the end when the target lies above the source
uint32_t copyOver(uint32_t to, uint32_t from, uint32_t n) { std::memmove(ram(to), ram(from), n); return to; }

// Fills memory. Whole lines of 128 bytes are made in the cache, without reading first what they held
uint32_t fillWith(uint32_t to, uint32_t with, uint32_t n) {
    uint8_t* d = ram(to); const uint32_t v = (with & 255) * 0x01010101u;
    if (n >= 16) {
        while (uintptr_t(d) & 3) { *d++ = uint8_t(v); n--; }
        while (uintptr_t(d) & 15 && n >= 4) { *reinterpret_cast<W*>(d) = v; d += 4; n -= 4; }
        if (n >= 128) {
            union { uint32_t w[4]; vector unsigned int v; } all = {{v, v, v, v}}; const vector unsigned int x = all.v;
            while (uintptr_t(d) & 127 && n >= 16) { vec_st(x, 0, reinterpret_cast<unsigned int*>(d)); d += 16; n -= 16; }
            for (; n >= 128; n -= 128, d += 128) {
                __asm__ volatile("dcbz 0,%0" : : "b"(d) : "memory");
                if (v) for (int i = 0; i < 128; i += 16) vec_st(x, i, reinterpret_cast<unsigned int*>(d));
            }
        }
        for (; n >= 4; n -= 4, d += 4) *reinterpret_cast<W*>(d) = v;
    }
    while (n--) *d++ = uint8_t(v);
    return to;
}

// Whole lines of 32 bytes to zero
uint32_t zero(uint32_t at, uint32_t n, uint32_t) { if (n) fillWith(at & ~31u, 0, ((at & 31) + n + 31) & ~31u); return 0; }

// Unpacks a file (PRS): one bit for a byte as it is, else a length and a distance back into what is there already
uint32_t unpack(uint32_t from, uint32_t to, uint32_t) {
    const uint8_t* s = ram(from); uint8_t* d = ram(to); uint32_t bits = *s++, left = 8;
    const auto bit = [&]() -> uint32_t { if (!left) { bits = *s++; left = 8; } const uint32_t b = bits & 1; bits >>= 1; left--; return b; };
    for (;;) {
        if (bit()) { *d++ = *s++; continue; }
        int32_t back; uint32_t n;
        if (bit()) {
            const uint32_t w = s[0] | uint32_t(s[1]) << 8; s += 2;
            if (!w) return uint32_t(d - ram(to));
            back = int32_t(w >> 3) - 8192; n = w & 7;
            if (n) n += 2; else n = *s++ + 1u;
        } else { n = bit() << 1; n = (n | bit()) + 2; back = int32_t(*s++) - 256; }
        const uint8_t* p = d + back;
        if (back <= -4) for (; n >= 4; n -= 4, d += 4, p += 4) *reinterpret_cast<W*>(d) = *reinterpret_cast<const W*>(p);
        while (n--) *d++ = *p++;
    }
}

// The game empties the processor's cache after it writes something the graphics chip will read. There is nothing to empty
// here, but it says which memory has changed.
uint32_t changed(uint32_t at, uint32_t n, uint32_t) { if (n) dirty_mark(at, n); return at; }

// The echo of the game's sound: 96 values for each of three sides, through two combs and two all-pass filters. The same sums
// in the same order; only the way from whole numbers to floats and back goes through the vector unit, 96 at a time.
struct Echo {
    uint32_t early[3], earlyAt, earlySize; float unknown0, earlyBy;             // 0
    uint32_t late[3], lateAt, lateSize, unknown1;                               // 28
    struct Two { uint32_t a, b; } comb[3]; uint32_t combAt[2], combSize[2], unknown2[2]; float combBy[2];   // 52
    Two pass[3]; uint32_t passAt[2], passSize[2], unknown3[2]; float passBy;    // 108
    float low[3], lowBy; uint32_t skip, unknown4[7];                            // 160
    float mixEarly, mixLate; uint32_t more, other; float gain, otherGain;       // 208
};
static_assert(sizeof(Echo) == 232 && __builtin_offsetof(Echo, comb) == 52 && __builtin_offsetof(Echo, combBy) == 100 && __builtin_offsetof(Echo, pass) == 108 &&
              __builtin_offsetof(Echo, passBy) == 156 && __builtin_offsetof(Echo, low) == 160 && __builtin_offsetof(Echo, skip) == 176 && __builtin_offsetof(Echo, mixEarly) == 208 && __builtin_offsetof(Echo, gain) == 224);
constexpr uint32_t N = 96;
inline uint32_t place(uint32_t at, uint32_t size) { return ++at >= size ? 0 : at; }

uint32_t echo(uint32_t sides, uint32_t state, uint32_t) {
    Echo& e = *reinterpret_cast<Echo*>(ram(state));
    if (e.skip) { e.skip &= ~2u; return 0; }
    static float in[3][N] __attribute__((aligned(16))), out[3][N] __attribute__((aligned(16)));
    const uint32_t* side = reinterpret_cast<const uint32_t*>(ram(sides));
    const uint32_t* more = e.more ? reinterpret_cast<const uint32_t*>(ram(e.more)) : nullptr;
    const uint32_t* other = e.other ? reinterpret_cast<const uint32_t*>(ram(e.other)) : nullptr;
    static int32_t whole[N] __attribute__((aligned(16)));
    for (int c = 0; c < 3; c++) {
        const int32_t* s = reinterpret_cast<const int32_t*>(ram(side[c]));
        if (more) { const int32_t* m = reinterpret_cast<const int32_t*>(ram(more[c])); for (uint32_t i = 0; i < N; i++) whole[i] = int32_t(uint32_t(s[i]) + uint32_t(m[i])); }
        else std::memcpy(whole, s, sizeof whole);
        for (uint32_t i = 0; i < N; i += 4) vec_st(vec_ctf(vec_ld(0, whole + i), 0), 0, in[c] + i);
    }
    const float early = 0.6f * e.mixEarly, late = 0.6f * e.mixLate, keep = 1.0f - e.lowBy, lowBy = e.lowBy, earlyBy = e.earlyBy, comb0 = e.combBy[0], comb1 = e.combBy[1], pass = e.passBy;
    uint32_t ia = e.earlyAt, ib = e.lateAt, i0 = e.combAt[0], i1 = e.combAt[1], p0 = e.passAt[0], p1 = e.passAt[1];
    const uint32_t na = e.earlySize, nb = e.lateSize, n0 = e.combSize[0], n1 = e.combSize[1], q0 = e.passSize[0], q1 = e.passSize[1];
    float *A[3], *B[3], *C[3], *D[3], *P[3], *Q[3];
    for (int c = 0; c < 3; c++) {
        A[c] = reinterpret_cast<float*>(ram(e.early[c])); B[c] = nb ? reinterpret_cast<float*>(ram(e.late[c])) : nullptr;
        C[c] = reinterpret_cast<float*>(ram(e.comb[c].a)); D[c] = reinterpret_cast<float*>(ram(e.comb[c].b));
        P[c] = reinterpret_cast<float*>(ram(e.pass[c].a)); Q[c] = reinterpret_cast<float*>(ram(e.pass[c].b));
    }
    float low0 = e.low[0], low1 = e.low[1], low2 = e.low[2];
    // the three sides next to each other: a float is only there ten steps after its sum began
#define EACH(X) X(0) X(1) X(2)
    for (uint32_t i = 0; i < N; i++) {
#define X(c) const float x##c = in[c][i], a##c = A[c][ia], u##c = C[c][i0], v##c = D[c][i1], r##c = P[c][p0], t##c = Q[c][p1]; float y##c = x##c;
        EACH(X)
#undef X
        if (nb) {
#define X(c) y##c = B[c][ib]; B[c][ib] = x##c;
            EACH(X)
#undef X
            ib = place(ib, nb);
        }
#define X(c) A[c][ia] = x##c + a##c * earlyBy; C[c][i0] = y##c + u##c * comb0; D[c][i1] = y##c + v##c * comb1;
        EACH(X)
#undef X
#define X(c) const float w##c = (u##c + v##c) + r##c * pass;
        EACH(X)
#undef X
#define X(c) P[c][p0] = w##c; const float g##c = r##c - w##c * pass;
        EACH(X)
#undef X
#define X(c) low##c = keep * g##c + lowBy * low##c;
        EACH(X)
#undef X
#define X(c) const float h##c = low##c + t##c * pass;
        EACH(X)
#undef X
#define X(c) Q[c][p1] = h##c; const float k##c = t##c - h##c * pass;
        EACH(X)
#undef X
#define X(c) out[c][i] = a##c * early + k##c * late;
        EACH(X)
#undef X
        ia = place(ia, na); i0 = place(i0, n0); i1 = place(i1, n1); p0 = place(p0, q0); p1 = place(p1, q1);
    }
    e.low[0] = low0; e.low[1] = low1; e.low[2] = low2;
    e.earlyAt = ia; if (nb) e.lateAt = ib; e.combAt[0] = i0; e.combAt[1] = i1; e.passAt[0] = p0; e.passAt[1] = p1;
    const auto back = [&](const float* f, float by, uint32_t to) {
        static float scaled[N] __attribute__((aligned(16)));
        for (uint32_t i = 0; i < N; i++) scaled[i] = f[i] * by;
        for (uint32_t i = 0; i < N; i += 4) vec_st(vec_cts(vec_ld(0, scaled + i), 0), 0, whole + i);
        std::memcpy(ram(to), whole, sizeof whole);
    };
    for (int c = 0; c < 3; c++) { back(out[c], e.gain, side[c]); if (other) back(out[c], e.otherGain, other[c]); }
    return 0;
}
}

uint32_t fast_concat(uint32_t, uint32_t, uint32_t), fast_inverse(uint32_t, uint32_t, uint32_t), fast_turn(uint32_t, uint32_t, uint32_t), fast_skin(uint32_t, uint32_t, uint32_t, uint32_t), fast_sway(uint32_t, uint32_t, uint32_t), fast_plants(uint32_t, uint32_t, uint32_t); float fast_path(uint32_t, uint32_t, uint32_t, uint32_t, float); void fast_reach(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t), fast_swing(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);   // fast_math.cpp
uint32_t movie_turn(uint32_t, uint32_t), movie_colours(uint32_t, uint32_t), movie_squares(uint32_t, uint32_t, uint32_t), movie_one(uint32_t, uint32_t, uint32_t), movie_two(uint32_t, uint32_t, uint32_t), movie_8(uint32_t), movie_8_down(uint32_t), movie_8_right(uint32_t), movie_8_both(uint32_t), movie_16(uint32_t), movie_16_down(uint32_t), movie_16_right(uint32_t), movie_16_both(uint32_t);   // movie.cpp
extern "C" void* const ps3_fast[] = {(void*)copyOver, (void*)fillWith, (void*)unpack, (void*)echo, (void*)zero, (void*)fast_concat, (void*)fast_inverse, (void*)fast_turn, (void*)fast_skin, (void*)changed, (void*)changed, (void*)changed, (void*)changed, (void*)fast_sway, (void*)fast_plants, (void*)fast_path,
    (void*)movie_turn, (void*)movie_colours, (void*)movie_squares, (void*)movie_one, (void*)movie_two, (void*)movie_8, (void*)movie_8_down, (void*)movie_8_right, (void*)movie_8_both, (void*)movie_16, (void*)movie_16_down, (void*)movie_16_right, (void*)movie_16_both,
    (void*)fast_reach, (void*)fast_swing};  // game::LOOPS
