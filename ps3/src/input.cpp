// A PS3 controller as a Wii Remote with a Nunchuk: what the game's own pad library asks its driver for. The driver tells the
// library about controllers and new samples through functions of the library's, which run as interrupts do (kernel_call).
#include "ps3_runtime.h"
#include "game_image.h"
#include "menu.h"
#include <cmath>
#include <cstdio>
#include <io/pad.h>

namespace {
enum : uint16_t { LEFT = 1, RIGHT = 2, DOWN = 4, UP = 8, PLUS = 0x10, TWO = 0x100, ONE = 0x200, B = 0x400, A = 0x800, MINUS = 0x1000, Z = 0x2000, C = 0x4000, HOME = 0x8000 };
constexpr int G = 100;  // what one g reads as
constexpr uint32_t NUNCHUK = 1, NOTHING = 253;
constexpr int PLAYERS = 4;
struct Player {
    int from; bool here, told, motor, runs; padData real, pad; bool swung, shook; uint64_t swing, shake;     // from: which of the PS3's controllers, -1 for none
    uint32_t sampling, connect, extension, format, pointer;
} s_player[PLAYERS] = {{-1}, {-1}, {-1}, {-1}};
bool s_up, s_taken; int s_copies = -1;
int stick(unsigned v) { const int x = int(v & 255) - 128, dead = set[S_DEAD] * 128 / 100; return x > -dead && x < dead ? 0 : x * 3 / 4; }
uint16_t buttons(const padData& p);
bool does(const padData& p, int act) {
    if (p.len <= 0) return false;
    const unsigned on[] = {p.BTN_CROSS, p.BTN_CIRCLE, p.BTN_SQUARE, p.BTN_TRIANGLE, p.BTN_L1, p.BTN_R1, p.BTN_L2, p.BTN_R2};
    for (int i = 0; i < 8; i++) if (on[i] && set[S_CROSS + i] == act) return true;
    return false;
}
// Walking with the D-pad: it pushes the left stick all the way, and the stick is nothing (it may be broken) or the D-pad
void directions(padData& p) {
    if (!set[S_MOVE] || p.len <= 0) return;
    const int x = int(p.ANA_L_H & 255) - 128, y = int(p.ANA_L_V & 255) - 128, right = !!p.BTN_RIGHT - !!p.BTN_LEFT, down = !!p.BTN_DOWN - !!p.BTN_UP, far = right && down ? 90 : 127;
    p.ANA_L_H = unsigned(128 + right * far); p.ANA_L_V = unsigned(128 + down * far); const bool swapped = set[S_MOVE] == 2;
    p.BTN_LEFT = swapped && x < -70; p.BTN_RIGHT = swapped && x > 70; p.BTN_UP = swapped && y < -70; p.BTN_DOWN = swapped && y > 70;
}
// Select and Start together open the settings. The game is told of nothing while they are open, but is paused first when a
// level is being played.
bool inLevel() { return at(0x80803D90u) != 0; }
bool paused() { return at(0x80804390u) != 0; }     // the pause menu
constexpr int PAUSES = 8;
void settingsMenu() {
    static int since, up; static bool swallow, pause; const padData p = s_player[0].pad; const bool both = p.len > 0 && p.BTN_SELECT && p.BTN_START;
    unsigned m = both ? M_OPEN : 0;
    if (p.len > 0) {
        const int x = int(p.ANA_L_H & 255) - 128, y = int(p.ANA_L_V & 255) - 128;
        if (p.BTN_UP || y < -70) m |= M_UP; if (p.BTN_DOWN || y > 70) m |= M_DOWN; if (p.BTN_LEFT || x < -70) m |= M_LEFT; if (p.BTN_RIGHT || x > 70) m |= M_RIGHT;
        if (p.BTN_CROSS) m |= M_OK; if (p.BTN_CIRCLE) m |= M_BACK; if (p.BTN_L1) m |= M_PREV; if (p.BTN_R1) m |= M_NEXT;
    }
    const bool was = menu_open; menu_input(m); if (menu_open && !was) since = 0;
    // what closed it is not the game's: all buttons are up for a while before it gets any again
    if (menu_open || was) { swallow = true; up = 0; } else if (swallow) { up = buttons(p) || m ? 0 : up + 1; if (up > 10) swallow = false; }
    if (menu_open != was) ps3_log("[menu] %s, %s\n", menu_open ? "open" : "closed", !inLevel() ? "no level" : paused() ? "paused" : "playing");
    if (!swallow) return;
    std::memset(&s_player[0].pad, 0, sizeof p); s_player[0].pad.len = p.len; s_player[0].pad.ANA_L_H = s_player[0].pad.ANA_L_V = 128;
    if (!menu_open) return;
    if (since == 6) pause = inLevel() && !paused();
    if (pause && since >= 6 && since < 6 + PAUSES) s_player[0].pad.BTN_START = 1;
    if (since < 6 + PAUSES) since++;
}
void read() {
    static bool begun; if (!begun) { begun = true; ps3_log("[pad] controllers: %x\n", unsigned(ioPadInit(7))); }
    if (s_copies < 0) {     // debug/players.txt: so many players, those without a controller of their own do what the first one does
        s_copies = 0; if (FILE* f = fopen(PS3_USRDIR "/debug/players.txt", "r")) { if (fscanf(f, "%d", &s_copies) != 1 || s_copies < 0 || s_copies > PLAYERS) s_copies = 0; fclose(f); ps3_log("[pad] %d players for a test\n", s_copies); }
    }
    static padInfo info; static padData now; if (ioPadGetInfo(&info)) return;
    s_taken = info.info & 1;
    // a controller keeps its player for as long as it is there; a new one becomes the first player without one
    for (Player& p : s_player) if (p.from >= 0 && !(info.status[p.from] & 1)) p.from = -1;
    for (int i = 0; i < 7; i++) if (info.status[i] & 1) {
        Player* none = nullptr; bool has = false;
        for (Player& p : s_player) { if (p.from == i) has = true; else if (p.from < 0 && !none) none = &p; }
        if (!has && none) none->from = i;
    }
    for (int k = 0; k < PLAYERS; k++) {
        Player& p = s_player[k]; const bool copy = k && p.from < 0 && k < s_copies && s_player[0].here, here = p.from >= 0 || copy;
        if (here != p.here) { p.here = here; p.runs = false; std::memset(&p.pad, 0, sizeof p.pad); p.real = p.pad; ps3_log("[pad] player %d's controller %s\n", k + 1, here ? "here" : "gone"); }
        if (!here) continue;
        if (copy) p.pad = s_player[0].pad;
        else { if (ioPadGetData(p.from, &now) == 0 && now.len > 0) p.real = now; p.pad = p.real; directions(p.pad); }     // it only tells of changes
        if (s_taken) std::memset(&p.pad, 0, sizeof p.pad);
        if (!k) settingsMenu();
        else if (menu_open) { std::memset(&p.pad, 0, sizeof p.pad); }
        const bool swing = does(p.pad, ACT_SWING), shake = does(p.pad, ACT_SHAKE);
        if (swing && !p.swung) p.swing = ticks(); if (shake && !p.shook) p.shake = ticks(); p.swung = swing; p.shook = shake;
        if (!copy && p.runs != (p.motor && !s_taken && !menu_open && set[S_RUMBLE])) { p.runs = !p.runs; padActParam a; std::memset(&a, 0, sizeof a); a.small_motor = p.runs; a.large_motor = p.runs ? 160 * set[S_RUMBLE_SIZE] / 100 : 0; ioPadSetActDirect(p.from, &a); }
    }
}
uint16_t buttons(const padData& p) {
    uint16_t b = 0; if (p.len <= 0) return 0;
    if (does(p, ACT_A)) b |= A; if (does(p, ACT_B)) b |= B; if (does(p, ACT_Z)) b |= Z; if (does(p, ACT_C)) b |= C;
    if (p.BTN_START) b |= PLUS; if (p.BTN_SELECT) b |= MINUS; if (p.BTN_L3) b |= ONE; if (p.BTN_R3) b |= TWO;
    if (p.BTN_UP) b |= UP; if (p.BTN_DOWN) b |= DOWN; if (p.BTN_LEFT) b |= LEFT; if (p.BTN_RIGHT) b |= RIGHT;
    return b;
}
bool good(uint32_t channel) { return channel < uint32_t(PLAYERS) && s_player[channel].here; }
void answer(uint32_t function, uint32_t channel, int32_t result) { if (function) kernel_call(function, channel, uint32_t(result)); }
}
// Once for every refresh: what is new goes to the library
void input_field() {
    if (!s_up) return;
    read();
    for (int k = 0; k < PLAYERS; k++) {
        Player& p = s_player[k];
        if (p.here != p.told && p.connect) { p.told = p.here; answer(p.connect, k, p.here ? 0 : -1); if (p.here) answer(p.extension, k, NUNCHUK); }
        if (p.here && p.told && p.sampling) for (int i = 0; i < 3; i++) kernel_call(p.sampling, k, 0);
    }
}
#define SWAP(what) { const uint32_t k = c.gpr[3]; if (k >= uint32_t(PLAYERS)) { c.gpr[3] = 0; return false; } const uint32_t was = s_player[k].what; s_player[k].what = c.gpr[4]; c.gpr[3] = was; return false; }
#define GIVE(v) { c.gpr[3] = uint32_t(v); return false; }
GAME_FUNCTION(0x803D3750, WPADInit) { (void)c; s_up = true; return false; }
GAME_FUNCTION(0x803D37D0, WPADGetStatus) GIVE(3)
GAME_FUNCTION(0x803D37D4, WPADGetRadioSensitivity) GIVE(100)
GAME_FUNCTION(0x803D4910, WPADGetAccGravityUnit) { for (int i = 0; i < 3; i++) at<int16_t>(c.gpr[5] + 2 * i) = G; return false; }
GAME_FUNCTION(0x803D4A0C, WPADDisconnect) { (void)c; return false; }
GAME_FUNCTION(0x803D4B00, WPADResetAutoSleepTimeCount) { (void)c; return false; }
GAME_FUNCTION(0x803D4B58, WPADProbe) { const bool g = good(c.gpr[3]); if (c.gpr[4]) at(c.gpr[4]) = g ? NUNCHUK : NOTHING; GIVE(g ? 0 : -1) }
GAME_FUNCTION(0x803D4BE4, WPADSetSamplingCallback) SWAP(sampling)
GAME_FUNCTION(0x803D4C6C, WPADSetConnectCallback) SWAP(connect)
GAME_FUNCTION(0x803D4CF4, WPADSetExtensionCallback) SWAP(extension)
GAME_FUNCTION(0x803D4D50, WPADGetDataFormat) GIVE(good(c.gpr[3]) ? s_player[c.gpr[3]].format : 0)
GAME_FUNCTION(0x803D4D94, WPADSetDataFormat) { if (!good(c.gpr[3])) GIVE(-1) s_player[c.gpr[3]].format = c.gpr[4]; GIVE(0) }
GAME_FUNCTION(0x803D4EA0, WPADGetInfoAsync) {
    if (!good(c.gpr[3])) { answer(c.gpr[5], c.gpr[3], -1); GIVE(-1) }
    const uint32_t i = c.gpr[4]; at(i) = 1; at(i + 4) = 0; at(i + 8) = 1; at(i + 12) = 0; at(i + 16) = 0; at(i + 20) = 0x04010000u;
    answer(c.gpr[5], c.gpr[3], 0); GIVE(0)
}
GAME_FUNCTION(0x803D50C0, WPADControlMotor) { if (c.gpr[3] < uint32_t(PLAYERS)) s_player[c.gpr[3]].motor = c.gpr[4]; return false; }
GAME_FUNCTION(0x803D518C, WPADEnableMotor) { (void)c; return false; }
GAME_FUNCTION(0x803D51C0, WPADIsMotorEnabled) GIVE(1)
GAME_FUNCTION(0x803D58E0, WPADIsSpeakerEnabled) GIVE(0)
GAME_FUNCTION(0x803D5924, WPADControlSpeaker) { const bool g = good(c.gpr[3]); answer(c.gpr[5], c.gpr[3], g ? 0 : -1); GIVE(g ? 0 : -1) }
GAME_FUNCTION(0x803D70FC, WPADCanSendStreamData) GIVE(0)
GAME_FUNCTION(0x803D7180, WPADSendStreamData) GIVE(0)
GAME_FUNCTION(0x803D73C4, WPADIsDpdEnabled) GIVE(good(c.gpr[3]) ? s_player[c.gpr[3]].pointer != 0 : 0)
GAME_FUNCTION(0x803D7408, WPADGetDpdFormat) GIVE(good(c.gpr[3]) ? s_player[c.gpr[3]].pointer : 0)
GAME_FUNCTION(0x803D7498, WPADControlDpd) { if (!good(c.gpr[3])) GIVE(-1) s_player[c.gpr[3]].pointer = c.gpr[4]; answer(c.gpr[5], c.gpr[3], 0); GIVE(0) }
GAME_FUNCTION(0x803D8518, WPADControlExtension) GIVE(-1)
// In the caves Sonic turns a beam of light with his sword. On a Wii the Remote is leaned for that: to a side, or its tip up and
// down. The left stick leans it here, up for up unless the settings say otherwise, and it stays the way it was left. The game tells when that begins and ends.
constexpr uint32_t BEAM_KIND = 0x806C5718u;
static uint32_t s_beam;     // the beam, while he holds the sword into it
static bool beamSound(CpuContext& c, uint32_t next) {     // what the game's two functions do: a sound, if there is a player for it
    const uint32_t all = at(game::SDA - 10344), one = all ? at(all + 160) : 0;
    if (!one || !at(one)) return false;
    if (c.gpr[3]) c.gpr[3] += 48;
    c.gpr[4] = 0; c.pc = next; return true;
}
GAME_FUNCTION(0x80184648, BeamHeld) { s_beam = c.gpr[3]; ps3_log("[pad] a beam of light, at %d %d\n", int(at<int32_t>(s_beam + 504)), int(at<int32_t>(s_beam + 500))); return beamSound(c, 0x8010BD4Cu); }
GAME_FUNCTION(0x8018468C, BeamLeft) { ps3_log("[pad] the beam is left at %d %d\n", int(at<int32_t>(c.gpr[3] + 504)), int(at<int32_t>(c.gpr[3] + 500))); s_beam = 0; return beamSound(c, 0x8010BE0Cu); }
static void lean(uint32_t channel, const padData& p, int& x, int& y) {
    static float side, tip, much; static uint64_t last;     // much: so that it comes and goes softly
    const uint32_t b = s_beam; const bool held = b && inRam(b, 512) && at(b + 24) == BEAM_KIND && at<uint8_t>(b + 336) == 1;
    const int who = held ? at<int8_t>(b + 337) : 0; if (channel != uint32_t(who < 0 ? 0 : who)) return;
    const uint64_t now = ticks(); float gone = float(double(now - last) / double(TICKS)); last = now; if (gone > 0.1f) gone = 0.1f;
    if (held) {
        much = much + gone * 4 > 1 ? 1 : much + gone * 4;
        if (p.len > 0) { side += gone * float(stick(p.ANA_L_H)) / 95.0f; tip += (set[S_BEAM] ? -gone : gone) * float(stick(p.ANA_L_V)) / 95.0f; }
        side = side > 1 ? 1 : side < -1 ? -1 : side; tip = tip > 1 ? 1 : tip < -1 ? -1 : tip;
    } else if (much > 0) { much -= gone * 4; if (much <= 0) much = side = tip = 0; }
    if (much > 0) { x += int(much * side * G); y += int(much * tip * G); }
}
GAME_FUNCTION(0x803D5488, WPADRead) {
    const uint32_t s = c.gpr[4]; std::memset(ram(s), 0, 50);
    if (!good(c.gpr[3])) { at<uint8_t>(s + 0x28) = NOTHING; at<int8_t>(s + 0x29) = -1; return false; }
    const Player& p = s_player[c.gpr[3]]; at<uint16_t>(s) = buttons(p.pad);
    int x = 0, y = 0, z = G;
    // a swing of the sword: down and to the left, and one way only. There and back within a fifth of a second was two to the game.
    const double t = double(ticks() - p.swing) / double(TICKS);
    if (p.swing && t < 0.1) { const double k = std::sin(t / 0.1 * 3.14159265); x = int(-250 * k); y = int(150 * k); z = G + int(350 * k); }
    lean(c.gpr[3], p.pad, x, y);
    at<int16_t>(s + 2) = int16_t(x); at<int16_t>(s + 4) = int16_t(y); at<int16_t>(s + 6) = int16_t(z);
    at<uint8_t>(s + 0x28) = NUNCHUK; at<int8_t>(s + 0x29) = 0;
    // the Nunchuk: a short shake, forward and back
    const double n = double(ticks() - p.shake) / double(TICKS), j = p.shake && n < 0.2 ? std::sin(n / 0.2 * 2 * 3.14159265) : 0;
    at<int16_t>(s + 0x2A) = int16_t(300 * j); at<int16_t>(s + 0x2E) = int16_t(G + int(300 * j));
    if (p.pad.len > 0) { at<int8_t>(s + 0x30) = int8_t(stick(p.pad.ANA_L_H)); at<int8_t>(s + 0x31) = int8_t(-stick(p.pad.ANA_L_V)); }
    return false;
}
