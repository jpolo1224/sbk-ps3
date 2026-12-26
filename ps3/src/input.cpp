// A PS3 controller as a Wii Remote with a Nunchuk: what the game's own pad library asks its driver for. The driver tells the
// library about controllers and new samples through functions of the library's, which run as interrupts do (kernel_call).
#include "ps3_runtime.h"
#include <cmath>
#include <io/pad.h>

namespace {
enum : uint16_t { LEFT = 1, RIGHT = 2, DOWN = 4, UP = 8, PLUS = 0x10, TWO = 0x100, ONE = 0x200, B = 0x400, A = 0x800, MINUS = 0x1000, Z = 0x2000, C = 0x4000, HOME = 0x8000 };
constexpr int G = 100;  // what one g reads as
constexpr uint32_t NUNCHUK = 1, NOTHING = 253;
bool s_up, s_here, s_told, s_taken; padData s_pad; uint64_t s_swing;
uint32_t s_sampling, s_connect, s_extension, s_format = 0, s_pointer = 0; bool s_motor;
int stick(unsigned v) { const int x = int(v & 255) - 128; return x > -14 && x < 14 ? 0 : x * 3 / 4; }
void read() {
    static bool begun; if (!begun) { begun = true; ps3_log("[pad] controllers: %x\n", unsigned(ioPadInit(7))); }
    static padInfo info; static padData now; if (ioPadGetInfo(&info)) return;
    s_taken = info.info & 1; int n = -1; for (int i = 0; i < 7; i++) if (info.status[i] & 1) { n = i; break; }
    if ((n >= 0) != s_here) { s_here = n >= 0; std::memset(&s_pad, 0, sizeof s_pad); ps3_log("[pad] controller %s\n", s_here ? "here" : "gone"); }
    if (n < 0) return;
    const bool was = s_pad.BTN_SQUARE;
    if (ioPadGetData(n, &now) == 0 && now.len > 0) s_pad = now;
    if (s_taken) std::memset(&s_pad, 0, sizeof s_pad);
    if (s_pad.BTN_SQUARE && !was) s_swing = ticks();
    static bool motor; if (motor != (s_motor && !s_taken)) { motor = !motor; padActParam a; std::memset(&a, 0, sizeof a); a.small_motor = motor; a.large_motor = motor ? 160 : 0; ioPadSetActDirect(n, &a); }
}
uint16_t buttons() {
    const padData& p = s_pad; uint16_t b = 0; if (p.len <= 0) return 0;
    if (p.BTN_CROSS) b |= A; if (p.BTN_CIRCLE || p.BTN_R1 || p.BTN_R2) b |= B; if (p.BTN_L1 || p.BTN_L2) b |= Z; if (p.BTN_TRIANGLE) b |= C;
    if (p.BTN_START) b |= PLUS; if (p.BTN_SELECT) b |= MINUS; if (p.BTN_L3) b |= ONE; if (p.BTN_R3) b |= TWO;
    if (p.BTN_UP) b |= UP; if (p.BTN_DOWN) b |= DOWN; if (p.BTN_LEFT) b |= LEFT; if (p.BTN_RIGHT) b |= RIGHT;
    return b;
}
bool good(uint32_t channel) { return channel == 0 && s_here; }
void answer(uint32_t function, uint32_t channel, int32_t result) { if (function) kernel_call(function, channel, uint32_t(result)); }
}
// Once for every refresh: what is new goes to the library
void input_field() {
    if (!s_up) return;
    read();
    if (s_here != s_told && s_connect) { s_told = s_here; answer(s_connect, 0, s_here ? 0 : -1); if (s_here) answer(s_extension, 0, NUNCHUK); }
    if (s_here && s_told && s_sampling) for (int i = 0; i < 3; i++) kernel_call(s_sampling, 0, 0);
}
#define SWAP(var) { const uint32_t was = var; if (c.gpr[3] == 0) var = c.gpr[4]; c.gpr[3] = c.gpr[3] == 0 ? was : 0; return false; }
#define GIVE(v) { c.gpr[3] = uint32_t(v); return false; }
GAME_FUNCTION(0x803D3750, WPADInit) { (void)c; s_up = true; return false; }
GAME_FUNCTION(0x803D37D0, WPADGetStatus) GIVE(3)
GAME_FUNCTION(0x803D37D4, WPADGetRadioSensitivity) GIVE(100)
GAME_FUNCTION(0x803D4910, WPADGetAccGravityUnit) { for (int i = 0; i < 3; i++) at<int16_t>(c.gpr[5] + 2 * i) = G; return false; }
GAME_FUNCTION(0x803D4A0C, WPADDisconnect) { (void)c; return false; }
GAME_FUNCTION(0x803D4B00, WPADResetAutoSleepTimeCount) { (void)c; return false; }
GAME_FUNCTION(0x803D4B58, WPADProbe) { const bool g = good(c.gpr[3]); if (c.gpr[4]) at(c.gpr[4]) = g ? NUNCHUK : NOTHING; GIVE(g ? 0 : -1) }
GAME_FUNCTION(0x803D4BE4, WPADSetSamplingCallback) SWAP(s_sampling)
GAME_FUNCTION(0x803D4C6C, WPADSetConnectCallback) SWAP(s_connect)
GAME_FUNCTION(0x803D4CF4, WPADSetExtensionCallback) SWAP(s_extension)
GAME_FUNCTION(0x803D4D50, WPADGetDataFormat) GIVE(good(c.gpr[3]) ? s_format : 0)
GAME_FUNCTION(0x803D4D94, WPADSetDataFormat) { if (!good(c.gpr[3])) GIVE(-1) s_format = c.gpr[4]; answer(c.gpr[5], 0, 0); GIVE(0) }
GAME_FUNCTION(0x803D4EA0, WPADGetInfoAsync) {
    if (!good(c.gpr[3])) { answer(c.gpr[5], c.gpr[3], -1); GIVE(-1) }
    const uint32_t i = c.gpr[4]; at(i) = 1; at(i + 4) = 0; at(i + 8) = 1; at(i + 12) = 0; at(i + 16) = 0; at(i + 20) = 0x04010000u;
    answer(c.gpr[5], 0, 0); GIVE(0)
}
GAME_FUNCTION(0x803D50C0, WPADControlMotor) { if (c.gpr[3] == 0) s_motor = c.gpr[4]; return false; }
GAME_FUNCTION(0x803D518C, WPADEnableMotor) { (void)c; return false; }
GAME_FUNCTION(0x803D51C0, WPADIsMotorEnabled) GIVE(1)
GAME_FUNCTION(0x803D58E0, WPADIsSpeakerEnabled) GIVE(0)
GAME_FUNCTION(0x803D5924, WPADControlSpeaker) { const bool g = good(c.gpr[3]); answer(c.gpr[5], c.gpr[3], g ? 0 : -1); GIVE(g ? 0 : -1) }
GAME_FUNCTION(0x803D70FC, WPADCanSendStreamData) GIVE(0)
GAME_FUNCTION(0x803D7180, WPADSendStreamData) GIVE(0)
GAME_FUNCTION(0x803D73C4, WPADIsDpdEnabled) GIVE(good(c.gpr[3]) ? s_pointer != 0 : 0)
GAME_FUNCTION(0x803D7408, WPADGetDpdFormat) GIVE(good(c.gpr[3]) ? s_pointer : 0)
GAME_FUNCTION(0x803D7498, WPADControlDpd) { if (!good(c.gpr[3])) GIVE(-1) s_pointer = c.gpr[4]; answer(c.gpr[5], 0, 0); GIVE(0) }
GAME_FUNCTION(0x803D8518, WPADControlExtension) GIVE(-1)
GAME_FUNCTION(0x803D5488, WPADRead) {
    const uint32_t s = c.gpr[4]; std::memset(ram(s), 0, 50);
    if (!good(c.gpr[3])) { at<uint8_t>(s + 0x28) = NOTHING; at<int8_t>(s + 0x29) = -1; return false; }
    at<uint16_t>(s) = buttons();
    int x = 0, y = 0, z = G;
    // a swing of the sword: down and to the left, over within a fifth of a second
    const double t = double(ticks() - s_swing) / double(TICKS);
    if (s_swing && t < 0.2) { const double k = std::sin(t / 0.2 * 2 * 3.14159265); x = int(-250 * k); y = int(150 * k); z = G + int(350 * k); }
    at<int16_t>(s + 2) = int16_t(x); at<int16_t>(s + 4) = int16_t(y); at<int16_t>(s + 6) = int16_t(z);
    at<uint8_t>(s + 0x28) = NUNCHUK; at<int8_t>(s + 0x29) = 0;
    at<int16_t>(s + 0x2E) = G;
    if (s_pad.len > 0) { at<int8_t>(s + 0x30) = int8_t(stick(s_pad.ANA_L_H)); at<int8_t>(s + 0x31) = int8_t(-stick(s_pad.ANA_L_V)); }
    return false;
}
