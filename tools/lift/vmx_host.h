// The few vector instructions that ps3/src/fast_math.cpp uses, for the test on this computer: bytes in a PS3's order
#pragma once
#include <cmath>
#include <cstdint>
#include <cstring>
template <class T> T big(const uint8_t* p) { uint8_t b[sizeof(T)]; for (size_t i = 0; i < sizeof(T); i++) b[i] = p[sizeof(T) - 1 - i]; T v; memcpy(&v, b, sizeof(T)); return v; }
template <class T> void big(uint8_t* p, T v) { uint8_t b[sizeof(T)]; memcpy(b, &v, sizeof(T)); for (size_t i = 0; i < sizeof(T); i++) p[i] = b[sizeof(T) - 1 - i]; }
template <class T> struct Vec { uint8_t b[16]; T get(int i) const { return big<T>(b + sizeof(T) * i); } void set(int i, T v) { big<T>(b + sizeof(T) * i, v); }
    template <class U> explicit operator Vec<U>() const { Vec<U> r; memcpy(r.b, b, 16); return r; } };
template <class T> struct Be { uint8_t b[sizeof(T)]; Be() = default; Be(T v) { big<T>(b, v); } operator T() const { return big<T>(b); } Be& operator=(T v) { big<T>(b, v); return *this; } Be& operator=(const Be& o) { return *this = T(o); } };
template <class T = uint32_t> Be<T>& at(uint32_t a) { return *reinterpret_cast<Be<T>*>(ram(a)); }
typedef Vec<uint8_t> Hb;
inline const uint8_t* line(const void* p) { return reinterpret_cast<const uint8_t*>(uintptr_t(p) & ~uintptr_t(15)); }
template <class P> auto vec_ld(int o, const P* p) { Vec<P> r; memcpy(r.b, line((const char*)p + o), 16); return r; }
template <class T, class P> void vec_st(Vec<T> v, int o, P* p) { memcpy(const_cast<uint8_t*>(line((char*)p + o)), v.b, 16); }
template <class P> auto vec_lde(int o, const P* p) { return vec_ld(o, p); }
template <class T, class P> void vec_ste(Vec<T> v, int o, P* p) { uint8_t* a = (uint8_t*)(uintptr_t((char*)p + o) & ~uintptr_t(3)); memcpy(a, v.b + (uintptr_t(a) & 15), 4); }
template <class P> Vec<P> vec_lvlx(int o, const P* p) { Vec<P> r{}; auto a = (const uint8_t*)p + o; int n = uintptr_t(a) & 15; memcpy(r.b, a, 16 - n); return r; }
template <class P> Vec<P> vec_lvrx(int o, const P* p) { Vec<P> r{}; auto a = (const uint8_t*)p + o; int n = uintptr_t(a) & 15; memcpy(r.b + 16 - n, a - n, n); return r; }
template <class T, class P> void vec_stvlx(Vec<T> v, int o, P* p) { auto a = (uint8_t*)p + o; int n = uintptr_t(a) & 15; memcpy(a, v.b, 16 - n); }
template <class T, class P> void vec_stvrx(Vec<T> v, int o, P* p) { auto a = (uint8_t*)p + o; int n = uintptr_t(a) & 15; memcpy(a - n, v.b + 16 - n, n); }
template <class T> Vec<T> vec_or(Vec<T> a, Vec<T> c) { for (int i = 0; i < 16; i++) a.b[i] |= c.b[i]; return a; }
template <class T> Vec<T> vec_and(Vec<T> a, Vec<T> c) { for (int i = 0; i < 16; i++) a.b[i] &= c.b[i]; return a; }
template <class P> Hb vec_lvsl(int o, const P* p) { Hb r; int n = (uintptr_t(p) + o) & 15; for (int i = 0; i < 16; i++) r.b[i] = uint8_t(n + i); return r; }
template <class P> Hb vec_lvsr(int o, const P* p) { Hb r; int n = (uintptr_t(p) + o) & 15; for (int i = 0; i < 16; i++) r.b[i] = uint8_t(16 - n + i); return r; }
template <class T> Vec<T> vec_perm(Vec<T> a, Vec<T> c, Hb m) { Vec<T> r; for (int i = 0; i < 16; i++) { int k = m.b[i] & 31; r.b[i] = k < 16 ? a.b[k] : c.b[k - 16]; } return r; }
template <class T> Vec<T> vec_sld(Vec<T> a, Vec<T> c, int n) { Vec<T> r; for (int i = 0; i < 16; i++) r.b[i] = i + n < 16 ? a.b[i + n] : c.b[i + n - 16]; return r; }
template <class T> Vec<T> vec_splat(Vec<T> a, int k) { Vec<T> r; for (int i = 0; i < int(16 / sizeof(T)); i++) r.set(i, a.get(k)); return r; }
template <class T> Vec<T> vec_mergeh(Vec<T> a, Vec<T> c) { Vec<T> r; int n = 16 / sizeof(T); for (int i = 0; i < n / 2; i++) { r.set(2 * i, a.get(i)); r.set(2 * i + 1, c.get(i)); } return r; }
template <class T> Vec<T> vec_mergel(Vec<T> a, Vec<T> c) { Vec<T> r; int n = 16 / sizeof(T); for (int i = 0; i < n / 2; i++) { r.set(2 * i, a.get(n / 2 + i)); r.set(2 * i + 1, c.get(n / 2 + i)); } return r; }
typedef Vec<float> Hf; typedef Vec<int32_t> Hi; typedef Vec<int16_t> Hs; typedef Vec<int8_t> Hc;
inline Hf vec_madd(Hf a, Hf b, Hf c) { Hf r; for (int i = 0; i < 4; i++) r.set(i, fmaf(a.get(i), b.get(i), c.get(i))); return r; }
inline Hf vec_add(Hf a, Hf b) { Hf r; for (int i = 0; i < 4; i++) r.set(i, a.get(i) + b.get(i)); return r; }
inline Hf vec_sub(Hf a, Hf b) { Hf r; for (int i = 0; i < 4; i++) r.set(i, a.get(i) - b.get(i)); return r; }
inline Hf vec_ctf(Hi a, int n) { Hf r; for (int i = 0; i < 4; i++) r.set(i, ldexpf(float(a.get(i)), -n)); return r; }
inline Hi vec_cts(Hf a, int n) { Hi r; for (int i = 0; i < 4; i++) { double v = ldexp(double(a.get(i)), n); r.set(i, v != v ? 0 : v >= 2147483647.0 ? 2147483647 : v <= -2147483648.0 ? int32_t(0x80000000) : int32_t(v)); } return r; }
inline Hi vec_unpackh(Hs a) { Hi r; for (int i = 0; i < 4; i++) r.set(i, a.get(i)); return r; }
inline Hi vec_unpackl(Hs a) { Hi r; for (int i = 0; i < 4; i++) r.set(i, a.get(4 + i)); return r; }
inline Hs vec_unpackh(Hc a) { Hs r; for (int i = 0; i < 8; i++) r.set(i, a.get(i)); return r; }
inline Hs vec_unpackl(Hc a) { Hs r; for (int i = 0; i < 8; i++) r.set(i, a.get(8 + i)); return r; }
template <class S> S clampTo(int v, int lo, int hi) { return S(v < lo ? lo : v > hi ? hi : v); }
inline Hs vec_packs(Hi a, Hi c) { Hs r; for (int i = 0; i < 4; i++) { r.set(i, clampTo<int16_t>(a.get(i), -32768, 32767)); r.set(4 + i, clampTo<int16_t>(c.get(i), -32768, 32767)); } return r; }
inline Hc vec_packs(Hs a, Hs c) { Hc r; for (int i = 0; i < 8; i++) { r.set(i, clampTo<int8_t>(a.get(i), -128, 127)); r.set(8 + i, clampTo<int8_t>(c.get(i), -128, 127)); } return r; }
template <class F> Hf each(Hf a, F f) { Hf r; for (int i = 0; i < 4; i++) r.set(i, f(a.get(i))); return r; }
inline Hf vec_trunc(Hf a) { return each(a, [](float x) { return truncf(x); }); } inline Hf vec_round(Hf a) { return each(a, [](float x) { return nearbyintf(x); }); } inline Hf vec_abs(Hf a) { return each(a, [](float x) { return fabsf(x); }); }
inline Hf vec_rsqrte(Hf a) { return each(a, [](float x) { return 1.0002f / sqrtf(x); }); }     // as rough as the real one
inline Hf vec_min(Hf a, Hf b) { Hf r; for (int i = 0; i < 4; i++) r.set(i, a.get(i) < b.get(i) ? a.get(i) : b.get(i)); return r; }
inline Hb vec_packsu(Hs a, Hs c) { Hb r; for (int i = 0; i < 8; i++) { r.set(i, clampTo<uint8_t>(a.get(i), 0, 255)); r.set(8 + i, clampTo<uint8_t>(c.get(i), 0, 255)); } return r; }
typedef Be<float> F32;
inline Hf vec_max(Hf a, Hf b) { Hf r; for (int i = 0; i < 4; i++) r.set(i, a.get(i) > b.get(i) ? a.get(i) : b.get(i)); return r; }
inline Hf vec_re(Hf a) { return each(a, [](float x) { return 1.0002f / x; }); }     // as rough as the real one
inline Hi vec_cmpgt(Hf a, Hf b) { Hi r; for (int i = 0; i < 4; i++) r.set(i, a.get(i) > b.get(i) ? -1 : 0); return r; }
inline Hf vec_sel(Hf a, Hf b, Vec<unsigned> m) { for (int i = 0; i < 16; i++) a.b[i] = a.b[i] & ~m.b[i] | b.b[i] & m.b[i]; return a; }
inline bool vec_any_le(Hf a, Hf b) { for (int i = 0; i < 4; i++) if (a.get(i) <= b.get(i)) return true; return false; }
// for ps3/src/movie.cpp
template <class T, class F> Vec<T> every(Vec<T> a, Vec<T> b, F f) { Vec<T> r; for (int i = 0; i < int(16 / sizeof(T)); i++) r.set(i, T(f(int64_t(a.get(i)), int64_t(b.get(i))))); return r; }
inline Hs vec_add(Hs a, Hs b) { return every(a, b, [](int64_t x, int64_t y) { return x + y; }); } inline Hs vec_sub(Hs a, Hs b) { return every(a, b, [](int64_t x, int64_t y) { return x - y; }); }
inline Hi vec_add(Hi a, Hi b) { return every(a, b, [](int64_t x, int64_t y) { return x + y; }); } inline Hi vec_sub(Hi a, Hi b) { return every(a, b, [](int64_t x, int64_t y) { return x - y; }); }
inline Hb vec_sub(Hb a, Hb b) { return every(a, b, [](int64_t x, int64_t y) { return x - y; }); } inline Hb vec_avg(Hb a, Hb b) { return every(a, b, [](int64_t x, int64_t y) { return (x + y + 1) >> 1; }); }
inline Hb vec_xor(Hb a, Hb b) { return every(a, b, [](int64_t x, int64_t y) { return x ^ y; }); }
inline Hs vec_sra(Hs a, Vec<uint16_t> n) { Hs r; for (int i = 0; i < 8; i++) r.set(i, int16_t(a.get(i) >> (n.get(i) & 15))); return r; } inline Hi vec_sra(Hi a, Vec<unsigned> n) { Hi r; for (int i = 0; i < 4; i++) r.set(i, a.get(i) >> (n.get(i) & 31)); return r; }
inline Hi vec_msum(Hs a, Hs b, Hi c) { Hi r; for (int i = 0; i < 4; i++) r.set(i, int32_t(uint32_t(int32_t(a.get(2 * i)) * b.get(2 * i)) + uint32_t(int32_t(a.get(2 * i + 1)) * b.get(2 * i + 1)) + uint32_t(c.get(i)))); return r; }
