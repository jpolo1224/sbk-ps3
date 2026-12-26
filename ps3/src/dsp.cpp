// The sound chip as the game's library sees it: a program is loaded into it by mail, says that it is ready, and works
// through a list of commands for every 3 ms of sound.
#include "ps3_runtime.h"
#include <deque>

void ax_run(uint32_t list, uint32_t bytes);  // ax.cpp
namespace {
constexpr uint32_t ROM = 0x8071FEEDu, INIT = 0xDCD10000u, RESUME = 0xDCD10001u, YIELD = 0xDCD10002u;
std::deque<uint32_t> s_out; bool s_loading = true, s_raise, s_program; uint32_t s_expect; uint64_t s_frames;
void say(uint32_t m, bool raise) { s_out.push_back(m); s_raise |= raise; at(PEND) = 1; }
}
void dsp_reset() { s_out.clear(); s_loading = true; s_program = false; s_expect = 0; s_raise = false; say(ROM, false); }
bool dsp_answer(uint32_t* mail, bool take) { if (s_out.empty()) return false; *mail = s_out.front(); if (take) s_out.pop_front(); return true; }
bool dsp_frame() { const bool r = s_raise; s_raise = false; return r; }
uint64_t dsp_frames() { return s_frames; }
void dsp_mail(uint32_t m) {
    if (s_loading) {  // pairs: what, then the value
        if (s_expect) { if (s_expect == 0x80F3D001u) { s_loading = false; s_program = true; ps3_log("[sound] the chip's program starts\n"); say(INIT, true); } s_expect = 0; return; }
        s_expect = m; return;
    }
    if (s_expect) { const uint32_t n = s_expect; s_expect = 0; s_frames++; ax_run(cached(m), n); say(YIELD, true); return; }
    switch (m >> 16) {
        case 0xBABE: s_expect = m & 0xFFFF; return;
        case 0xCDD1:
            if (m == 0xCDD10000u) say(RESUME, true);
            else if (m == 0xCDD10001u) { s_loading = true; s_expect = 0; }
            else if (m == 0xCDD10002u) dsp_reset();
            return;
    }
    ps3_log("[sound] a mail nobody knows: %08x\n", unsigned(m));
}
