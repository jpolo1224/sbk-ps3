// The sound chip's work: 3 ms of sound for each list of commands. The voices lie in the game's memory and are used there:
// a PS3 keeps numbers the way round a Wii does.
// The commands and the voices' layout are as in the NSMBW port's ax_mix.cpp (GPL-3.0), which follows Dolphin's AXWii.
#include "ps3_runtime.h"
#include "ax_fast.h"
#include <algorithm>
#include <cstddef>

namespace {
#include "ax_table.inc"
constexpr uint32_t N = 96, SMALL = 18;  // samples of a list; for a remote's speaker
struct Volume { uint16_t now, step; };
struct Voice {
    uint16_t next[2], self[2], source, bank, control[2], running, stream;
    Volume mix[12];                      // main, A, B, C left and right in turns, then the four middles
    uint16_t delay[7]; int16_t last[12];  // main, A, B, C left; right; middle
    int16_t volume, volumeStep;
    uint16_t looping, format, loop[2], end[2], at[2];
    int16_t coefs[16]; uint16_t gain, scale; int16_t y1, y2;
    uint16_t ratio[2], fraction; int16_t before[4];
    uint16_t loopScale; int16_t loopY1, loopY2;
    uint16_t low; int16_t lowY1; uint16_t lowA0; int16_t lowB0;
    uint16_t bi; int16_t x1, x2, by1, by2, b0, b1, b2, a1, a2;
    uint16_t remote, remoteControl;       // a remote's speaker: there is none
};
static_assert(sizeof(Volume) == 4 && offsetof(Voice, looping) == 0x6E, "a voice's layout");
alignas(16) int32_t s_bus[12][N];  // main, A, B, C, each left, right, middle
uint32_t s_squeeze; uint16_t s_volume = 0x8000, s_aux[3] = {0x8000, 0x8000, 0x8000};
uint32_t s_lists, s_voices; uint64_t s_time;

uint32_t both(const uint16_t* p) { return uint32_t(p[0]) << 16 | p[1]; }
const uint8_t* sound(uint32_t physical) { static const uint8_t none[16] = {}; const uint32_t a = cached(physical); return inRam(a, 8) ? ram(a) : none; }
int32_t* words(uint32_t a, uint32_t n) { a = cached(a); return a && inRam(a, n * 4) ? reinterpret_cast<int32_t*>(ram(a)) : nullptr; }

// Where a voice's samples come from
struct Source {
    Voice& v; uint32_t start, end, at; int32_t y1, y2; uint32_t scale; bool stopped = false;
    explicit Source(Voice& v) : v(v), start(both(v.loop) & 0x3FFFFFFF), end(both(v.end) & 0x3FFFFFFF), at(both(v.at) & 0xBFFFFFFF), y1(v.y1), y2(v.y2), scale(v.scale & 0x7F) {}
    ~Source() { v.at[0] = uint16_t(at >> 16); v.at[1] = uint16_t(at); v.y1 = int16_t(y1); v.y2 = int16_t(y2); v.scale = uint16_t(scale); }
    static int32_t limit(int32_t x) { return x < -0x7FFF ? -0x7FFF : x > 0x7FFF ? 0x7FFF : x; }
    int16_t one() {
        if (stopped) return 0;
        const int32_t c1 = v.coefs[(scale >> 4 & 7) * 2], c2 = v.coefs[(scale >> 4 & 7) * 2 + 1]; const unsigned decode = v.format >> 2 & 3, size = v.format & 3;
        uint32_t raw = size == 0 ? (at & 1 ? *sound(at >> 1) & 15 : *sound(at >> 1) >> 4) : size == 1 ? *sound(at) : size == 2 ? sound(at * 2)[0] << 8 | sound(at * 2)[1] : 0;
        int32_t x; uint32_t step = 2;
        if (decode == 0) {
            x = limit(int32_t(uint32_t(int32_t(raw & 15 ^ 8) - 8) << (scale & 15)) + ((0x400 + c1 * y1 + c2 * y2) >> 11)); y2 = y1; y1 = x; at++;
            if ((end & 15) == 0 && at == end) at = start + 1; else if ((end & 15) == 1 && at == end - 1) at = start;
            else if ((at & 15) == 0) { scale = *sound(at >> 1) & 0x7F; at += 2; step += 2; }
        } else {
            const unsigned g = v.format >> 4 & 3, by = g == 1 ? 0 : g == 2 ? 16 : 11;
            x = int16_t(((int32_t(int16_t(v.gain)) * int16_t(raw)) >> by) + ((c1 * y1) >> by) + ((c2 * y2) >> by)); y2 = y1; y1 = x; if (decode != 1) at++;
        }
        if (at == end + step - 1) {
            at = start; stopped = true;
            if (v.looping) { scale = v.loopScale & 0x7F; if (v.stream != 1) { y1 = v.loopY1; y2 = v.loopY2; } stopped = false; } else v.running = 0;
        }
        at &= 0xBFFFFFFF; return int16_t(x);
    }
    void run(int16_t* out, uint32_t want) {
        uint32_t have = 0;
        while (have < want) {
            if (stopped) { for (; have < want; have++) out[have] = 0; return; }
            uint32_t left = want - have, done = 0;
            if (v.format == 0 && end < 0x3FFFFFF0) {
                // sixteen nibbles belong together, the first two are their header. Up to two before the end nothing special happens
                while (left && (at & 15) >= 2 && at + 2 < end) {
                    uint32_t m = std::min({16 - (at & 15), left, end - 2 - at}); const uint8_t* p = sound(at >> 1 & ~7u);
                    const int32_t c1 = v.coefs[(scale >> 4 & 7) * 2], c2 = v.coefs[(scale >> 4 & 7) * 2 + 1]; const int by = scale & 15;
                    for (uint32_t k = at & 15, last = k + m; k < last; k++) {
                        const int32_t b = p[k >> 1], n = ((k & 1 ? b & 15 : b >> 4) ^ 8) - 8, x = limit(int32_t(uint32_t(n) << by) + ((0x400 + c1 * y1 + c2 * y2) >> 11));
                        y2 = y1; y1 = x; out[have + done++] = int16_t(x);
                    }
                    at += m; left -= m; if (!(at & 15)) { scale = *sound(at >> 1) & 0x7F; at += 2; }
                }
            } else if ((v.format == 0x0A || v.format == 0x19) && at < end && end < 0x1FFFFFF0) {
                const bool wide = v.format == 0x0A; const uint32_t m = std::min(end - at, left), a = cached(wide ? at * 2 : at);
                const int32_t c1 = v.coefs[(scale >> 4 & 7) * 2], c2 = v.coefs[(scale >> 4 & 7) * 2 + 1], gain = int16_t(v.gain); const int by = wide ? 11 : 0;
                if (inRam(a, wide ? m * 2 : m)) {
                    const int8_t* p8 = reinterpret_cast<const int8_t*>(ram(a)); const int16_t* p16 = reinterpret_cast<const int16_t*>(ram(a));
                    for (uint32_t k = 0; k < m; k++) { const int32_t x = int16_t(((gain * (wide ? p16[k] : uint8_t(p8[k]))) >> by) + ((c1 * y1) >> by) + ((c2 * y2) >> by)); y2 = y1; y1 = x; out[have + done++] = int16_t(x); }
                    at += m;
                }
            }
            if (!done) { out[have++] = one(); continue; }
            have += done;
        }
    }
};
void pitched(Voice& v, int16_t* out) {
    Source from(v); const uint32_t ratio = both(v.ratio), pos = v.fraction; const uint64_t total = pos + uint64_t(ratio) * N;
    if (v.source > 1 || total >= 1024u << 16) { from.run(out, N); std::memcpy(v.before, out + N - 4, 8); return; }
    alignas(16) int16_t in[1024 + 16]; const uint32_t want = uint32_t(total >> 16);
    std::memcpy(in, v.before, 8); from.run(in + 4, want);
    if (v.source == 0 && v.bank < 4) AxFast::Voice(in, pos + ratio, ratio, s_table + v.bank * 0x200, out, N); else AxFast::Linear(in, pos + ratio, ratio, out, N);
    std::memcpy(v.before, in + want, 8); v.fraction = uint16_t(total);
}
void add(int32_t* out, const int16_t* in, Volume& v, bool ramp, int16_t& last) {
    const uint16_t step = ramp ? v.step : 0;
    if (!AxFast::MixAdd(out, in, N, v.now, step, last)) { uint16_t now = v.now; for (uint32_t i = 0; i < N; i++, now += step) { last = int16_t(int32_t(in[i]) * int32_t(now) >> 15); out[i] += last; } }
    v.now = uint16_t(v.now + step * N);
}
void play(Voice& v) {
    alignas(16) int16_t s[N]; pitched(v, s); s_voices++;
    if (!AxFast::Scale(s, N, uint16_t(v.volume), uint16_t(v.volumeStep))) { uint16_t now = uint16_t(v.volume); for (uint32_t i = 0; i < N; i++, now += uint16_t(v.volumeStep)) s[i] = AxFast::Clamp(int32_t(s[i]) * int32_t(now) >> 15); }
    v.volume = int16_t(v.volume + v.volumeStep * int(N));
    if (v.low) for (uint32_t i = 0; i < N; i++) v.lowY1 = s[i] = AxFast::Clamp((int32_t(v.lowA0) * s[i] + int32_t(v.lowB0) * v.lowY1) >> 15);
    if (v.bi) for (uint32_t i = 0; i < N; i++) {
        const int16_t x = s[i]; int64_t t = (int64_t(v.b0) * x + int64_t(v.b1) * v.x1 + int64_t(v.b2) * v.x2 + int64_t(v.a1) * v.by1 + int64_t(v.a2) * v.by2) * 4;
        t += t & 0x10000 ? 0x8000 : 0x7FFF; const int16_t y = AxFast::Clamp(t >> 16); v.x2 = v.x1; v.by2 = v.by1; v.x1 = x; v.by1 = y; s[i] = y;
    }
    // five bits for each of the four: left, right, both with a ramp, middle, middle with a ramp
    const uint32_t c = both(v.control);
    static const uint8_t first[4] = {0, 16, 21, 26};
    for (int k = 0; k < 4; k++) {
        const uint32_t b = c >> first[k] & 31; if (!b) continue;
        if (b & 5) add(s_bus[k * 3], s, v.mix[k * 2], b & 4, v.last[k]);
        if (b & 6) add(s_bus[k * 3 + 1], s, v.mix[k * 2 + 1], b & 4, v.last[4 + k]);
        if (b & 24) add(s_bus[k * 3 + 2], s, v.mix[8 + k], b & 16, v.last[8 + k]);
    }
}
struct Ramp { float now, step; Ramp(uint16_t from, uint16_t to) : now(from), step((float(to) - float(from)) / N) {} int64_t next() { now += step; return uint16_t(now); } };
void join(int32_t* out, uint32_t from, uint16_t was, uint16_t volume) {
    const int32_t* in = words(from, N); if (!in) return;
    if (was == 0x8000 && volume == 0x8000) { for (uint32_t i = 0; i < N; i++) out[i] += in[i]; return; }
    Ramp r(was, volume); for (uint32_t i = 0; i < N; i++) out[i] += int32_t(in[i] * r.next() >> 15);
}
void give(uint32_t to, const int32_t* bus) { if (int32_t* p = words(to, N)) std::memcpy(p, bus, N * 4); }
}
void ax_run(uint32_t list, uint32_t bytes) {
    static bool begun;
    if (!begun) { begun = true; AxFast::Check(s_table, [](int32_t* o, const int16_t* in, uint32_t n, uint16_t v, uint16_t d, int16_t& l) { for (uint32_t i = 0; i < n; i++, v += d) { l = int16_t(int32_t(in[i]) * int32_t(v) >> 15); o[i] += l; } },
        [](int16_t* s, uint32_t n, uint16_t v, uint16_t d) { for (uint32_t i = 0; i < n; i++, v += d) s[i] = AxFast::Clamp(int32_t(s[i]) * int32_t(v) >> 15); }); }
    if (!inRam(list, bytes)) return;
    const uint64_t t0 = ticks(); s_lists++;
    const uint16_t *p = reinterpret_cast<const uint16_t*>(ram(list)), *const stop = p + bytes / 2;
    auto address = [&p] { const uint32_t a = both(p); p += 2; return a; };
    while (p < stop) {
        const uint16_t command = *p++;
        switch (command) {
            case 0: { const uint32_t a = cached(address()); if (!inRam(a, 120)) break;
                for (int b = 0; b < 12; b++) { int32_t v = int32_t(uint32_t(at<uint16_t>(a + b * 6)) << 16 | at<uint16_t>(a + b * 6 + 2)); const int16_t d = at<int16_t>(a + b * 6 + 4);
                    if (!v) std::memset(s_bus[b], 0, sizeof s_bus[b]); else for (uint32_t i = 0; i < N; i++, v += d) s_bus[b][i] = v; } break; }
            case 1: case 2: if (const int32_t* in = words(address(), N)) for (uint32_t i = 0; i < N; i++) { const int32_t x = command == 2 ? -in[i] : in[i]; s_bus[0][i] += x; s_bus[1][i] += x; } break;
            case 3: if (const int32_t* in = words(address(), N * 2)) for (uint32_t i = 0; i < N; i++) { s_bus[0][i] += in[i]; s_bus[1][i] -= in[N + i]; } break;
            case 4: for (uint32_t a = cached(address()), n = 0; a && inRam(a, sizeof(Voice)) && n < 256; n++) { Voice& v = at<Voice>(a); if (v.running == 1) play(v); const uint32_t next = both(v.next); a = next ? cached(next) : 0; } break;
            case 5: case 6: case 7: { const int k = command - 5; const uint16_t volume = *p++; const uint32_t to = address(), from = address();
                for (int j = 0; j < 3; j++) { if (to) give(to + j * N * 4, s_bus[3 + k * 3 + j]); }
                for (int j = 0; j < 3; j++) join(s_bus[j], from + j * N * 4, s_aux[k], volume);
                s_aux[k] = volume; break; }
            case 8: case 9: { const int k = command - 8; const uint16_t volume = *p++; uint32_t a[6]; for (auto& x : a) x = address();
                for (int j = 0; j < 3; j++) give(a[0] + j * N * 4, s_bus[3 + k * 3 + j]);
                give(a[1], s_bus[k ? 11 : 10]);
                for (int j = 0; j < 4; j++) join(s_bus[j < 3 ? j : 9], a[2 + j], s_aux[k], volume);
                s_aux[k] = volume; break; }
            case 10: { const int32_t threshold = *p++; const uint32_t release = *p++, table = cached(address()); bool loud = false;
                for (uint32_t i = 0; i < N && !loud; i++) loud = s_bus[0][i] > threshold || -int64_t(s_bus[0][i]) > threshold || s_bus[1][i] > threshold || -int64_t(s_bus[1][i]) > threshold;
                uint32_t row; if (loud) { row = s_squeeze; s_squeeze = release; } else if (s_squeeze) row = 11 + --s_squeeze; else break;
                if (!inRam(table + row * N * 2, N * 2)) break;
                const uint16_t* t = reinterpret_cast<const uint16_t*>(ram(table + row * N * 2));
                for (uint32_t i = 0; i < N; i++) { s_bus[0][i] = int32_t(int64_t(s_bus[0][i]) * t[i] >> 15); s_bus[1][i] = int32_t(int64_t(s_bus[1][i]) * t[i] >> 15); } break; }
            case 11: case 12: { const uint16_t volume = *p++; const uint32_t middle = address(), a = cached(address());
                give(middle, s_bus[2]); if (command == 12) give(middle + N * 4, s_bus[9]);
                if (inRam(a, N * 4)) { int16_t* o = reinterpret_cast<int16_t*>(ram(a)); Ramp r(s_volume, volume);
                    for (uint32_t i = 0; i < N; i++) { const int64_t v = r.next(); o[i * 2 + 1] = int16_t(s_bus[0][i] = AxFast::Clamp(s_bus[0][i] * v >> 15)); o[i * 2] = int16_t(s_bus[1][i] = AxFast::Clamp(s_bus[1][i] * v >> 15)); } }
                s_volume = volume; break; }
            case 13: for (int j = 0; j < 4; j++) if (const uint32_t a = cached(address()); inRam(a, SMALL * 2)) std::memset(ram(a), 0, SMALL * 2); break;
            case 14: p = stop; break;
            default: { static unsigned said; if (said++ < 4) ps3_log("[sound] a command nobody knows: %x\n", command); p = stop; }
        }
    }
    s_time += ticks() - t0;
}
void ax_status() { if (s_lists) ps3_log("[sound] %u lists, %u voices in each, %u us each\n", s_lists, s_voices / s_lists, unsigned(s_time * 1000000 / TICKS / s_lists)); s_lists = s_voices = 0; s_time = 0; }
