// The port's own settings and their menu, after the one of the author's 3D Land port. It lies over the finished picture and is
// drawn with the commands the game itself uses (as in nsmbw-ps3's overlay.cpp): the game's state is put back afterwards.
#include "menu.h"
#include "ps3_runtime.h"
#include "font.h"
#include "../gx/src/video/rsx/pad_pictures.h"
#include <sysutil/sysutil.h>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <cmath>
#include <initializer_list>

struct GxSink {  // ps3/gx/src/platform/ps3/renderer_glue.c
    void* ctx;
    void (*load_cp)(void*, uint8_t, uint32_t);
    void (*load_xf)(void*, uint16_t, const uint32_t*, unsigned);
    void (*load_bp)(void*, uint32_t);
    void (*load_index)(void*, uint8_t, uint16_t, uint16_t, uint8_t);
    void (*draw)(void*, uint8_t, unsigned, uint16_t, const uint8_t*, uint32_t);
};
extern "C" const GxSink* mkw_renderer_sink();
extern "C" void gx_overlay_begin(uint32_t* copyFrom, uint32_t* copySize);
extern "C" void gx_overlay_end(void);

// ---- the settings
#define FILE_AT PS3_USRDIR "/settings.txt"
namespace {
const char *const OFF_ON[] = {"Off", "On"}, *const PICTURES[] = {"Wii", "PlayStation"}, *const MOVES[] = {"Left stick", "D-pad", "D-pad, swapped"}, *const WAYS[] = {"Normal", "Inverted"},
    *const ACTS[] = {"Nothing", "A (jump, OK)", "B (Soul Surge, back)", "Z (guard, talk)", "C", "Swing the sword", "Shake the Nunchuk"};
struct Setting { const char *key, *name; int low, high, step, standard; const char* const* names; };
const Setting SETTINGS[S_COUNT] = {
    {"volume", "Volume", 0, 100, 5, 100, nullptr},
    {"cross", "Cross", 0, 6, 1, ACT_A, ACTS}, {"circle", "Circle", 0, 6, 1, ACT_B, ACTS}, {"square", "Square", 0, 6, 1, ACT_SWING, ACTS}, {"triangle", "Triangle", 0, 6, 1, ACT_C, ACTS},
    {"l1", "L1", 0, 6, 1, ACT_Z, ACTS}, {"r1", "R1", 0, 6, 1, ACT_B, ACTS}, {"l2", "L2", 0, 6, 1, ACT_SHAKE, ACTS}, {"r2", "R2", 0, 6, 1, ACT_B, ACTS},
    {"dead_zone", "Stick dead zone", 5, 50, 1, 11, nullptr}, {"vibration", "Vibration", 0, 1, 1, 1, OFF_ON}, {"vibration_strength", "Vibration strength", 10, 100, 10, 100, nullptr},
    {"button_pictures", "Button pictures", 0, 1, 1, 1, PICTURES}, {"light_beam", "Light beam up and down", 0, 1, 1, 0, WAYS}, {"move_with", "Move with", 0, 2, 1, 0, MOVES}};
// Without A and B nobody gets past the title: what the game cannot be played without always stays on a button
const int NEEDED[] = {ACT_A, ACT_B, ACT_Z, ACT_SWING};
int holders(int act) { int n = 0; for (int i = S_CROSS; i <= S_R2; i++) n += set[i] == act; return n; }
bool needed(int act) { for (int a : NEEDED) if (a == act) return true; return false; }
void giveOn(int id, int act) {  // button id lost act: if no other has it, the one with id's new action takes it, or one that can be spared
    if (!needed(act) || holders(act)) return;
    for (int i = S_CROSS; i <= S_R2; i++) if (i != id && set[i] == set[id]) { set[i] = act; return; }
    for (int i = S_CROSS; i <= S_R2; i++) if (i != id && (!needed(set[i]) || holders(set[i]) > 1)) { set[i] = act; return; }
}
void standard(int i) { set[i] = SETTINGS[i].standard; }
void apply() { const float v = set[S_VOLUME] / 100.0f; ps3_sound_volume(v * v); }
void redraw() { static int was[S_R2 + 2]; int now[S_R2 + 2]; std::memcpy(now, set, sizeof now); now[S_VOLUME] = set[S_PICTURES]; if (std::memcmp(was, now, sizeof now)) { std::memcpy(was, now, sizeof now); g_pad_pictures_asked++; } }
void save() {
    FILE* f = fopen(FILE_AT ".part", "wb"); if (!f) return;
    for (int i = 0; i < S_COUNT; i++) fprintf(f, "%s %d\n", SETTINGS[i].key, set[i]);
    if (!fclose(f)) { remove(FILE_AT); rename(FILE_AT ".part", FILE_AT); }
}
}
int set[S_COUNT];
void settings_load() {
    for (int i = 0; i < S_COUNT; i++) standard(i);
    if (FILE* f = fopen(FILE_AT, "rb")) {
        char line[128], key[64]; int v;
        while (fgets(line, sizeof line, f)) if (sscanf(line, "%63s %d", key, &v) == 2) for (int i = 0; i < S_COUNT; i++) if (!strcmp(key, SETTINGS[i].key) && v >= SETTINGS[i].low && v <= SETTINGS[i].high) set[i] = v;
        fclose(f);
    }
    for (int a : NEEDED) if (!holders(a)) { ps3_log("[menu] action %d was on no button: the buttons are reset\n", a); for (int i = S_CROSS; i <= S_R2; i++) standard(i); break; }
    apply();
}
// A new save takes this over; from then on the save has its own, changed in the game's Options. The PS3 counts Japanese, English,
// French, Spanish, German, Italian; the Wii Japanese, English, German, French, Spanish, Italian
int console_language() {
    static const uint8_t own[] = {0, 1, 3, 4, 2, 5};
    s32 v = 1; sysUtilGetSystemParamInt(0x0111, &v); ps3_log("[menu] the console's language is %d\n", int(v));
    return v >= 0 && v < 6 ? own[v] : 1;
}
// Which button the game's pictures show for one of the Wii's
extern "C" int pad_picture_for(int wii) {
    if (!set[S_PICTURES]) return PAD_NONE;
    static const int act[] = {ACT_A, ACT_B, ACT_Z, 0, 0, 0, ACT_SWING, ACT_SHAKE, 0, 0, 0}, own[] = {0, 0, 0, PAD_R3, PAD_START, PAD_SELECT, 0, 0, PAD_CROSSPAD, PAD_LSTICK, PAD_L3},
        pad[] = {PAD_CROSS, PAD_CIRCLE, PAD_SQUARE, PAD_TRIANGLE, PAD_L1, PAD_R1, PAD_L2, PAD_R2};
    if (wii < 0 || wii >= WII_KINDS) return PAD_NONE;
    if (wii == WII_STICK && set[S_MOVE] == 1) return PAD_CROSSPAD;
    if (!act[wii]) return own[wii];
    for (int i = S_CROSS; i <= S_R2; i++) if (set[i] == act[wii]) return pad[i - S_CROSS];
    return PAD_NONE;
}

// ---- what is drawn: rectangles out of one picture made here: letters, a white spot, round shapes. Places are of a screen of 1280 x 720
namespace {
constexpr uint32_t CORNERS = 0x9C280000u, LIST_BYTES = 192u << 10, OURS = 0x9C400000u;  // behind the ring of gx_front.cpp
enum { LISTS = 4, MOST = 4000, SIDE = 512, BATCHES = 256, ROUND_X = 4, RING_X = 80, ROUND_Y = 340, ROUND = 64 };
struct Corner { int16_t x, y; uint32_t color; uint16_t u, v; };
static_assert(sizeof(Corner) == 12 && MOST * 4 * sizeof(Corner) <= LIST_BYTES);
struct Picture { uint32_t at; uint16_t w, h; } s_picture[1] = {{OURS, SIDE, SIDE}};
struct Batch { uint32_t picture, first, count; };
struct List { Batch batch[BATCHES]; uint32_t batches; } s_list[LISTS];
Corner* s_to; List* s_now; uint32_t s_n;
std::atomic<int> s_newest{-1}, s_playing{-1}, s_before{-1};

// a place in a picture, drawn from color c above to d below
void put(uint32_t picture, float x, float y, float w, float h, float u, float v, float uw, float vh, uint32_t c, uint32_t d) {
    if (s_n + 4 > MOST * 4) return;
    if (!s_now->batches || s_now->batch[s_now->batches - 1].picture != picture) { if (s_now->batches == BATCHES) return; s_now->batch[s_now->batches++] = {picture, s_n, 0}; }
    const float ku = 32768.0f / s_picture[picture].w, kv = 32768.0f / s_picture[picture].h; const auto at = [](float a) { return int16_t(a * 8); };
    const int16_t l = at(x), r = at(x + w), t = at(y), b = at(y + h); const uint16_t ul = uint16_t(u * ku), ur = uint16_t((u + uw) * ku), vt = uint16_t(v * kv), vb = uint16_t((v + vh) * kv);
    Corner* const p = s_to + s_n; p[0] = {l, t, c, ul, vt}; p[1] = {r, t, c, ur, vt}; p[2] = {r, b, d, ur, vb}; p[3] = {l, b, d, ul, vb}; s_n += 4; s_now->batch[s_now->batches - 1].count += 4;
}
void box(float x, float y, float w, float h, uint32_t c, uint32_t d) { put(0, x, y, w, h, 84, FONT_RING + 4, 6, 6, c, d); }
void box(float x, float y, float w, float h, uint32_t c) { box(x, y, w, h, c, c); }
uint32_t mix(uint32_t a, uint32_t b, float t) { uint32_t o = 0; for (int s = 0; s < 32; s += 8) o |= uint32_t(float(a >> s & 255) * (1 - t) + float(b >> s & 255) * t) << s; return o; }
// a box with round corners of radius r
void round(float x, float y, float w, float h, float r, uint32_t c, uint32_t d) {
    constexpr float R = ROUND / 2; const uint32_t m = mix(c, d, r / h), n = mix(c, d, 1 - r / h);
    put(0, x, y, r, r, ROUND_X, ROUND_Y, R, R, c, m); put(0, x + w - r, y, r, r, ROUND_X + R, ROUND_Y, R, R, c, m);
    put(0, x, y + h - r, r, r, ROUND_X, ROUND_Y + R, R, R, n, d); put(0, x + w - r, y + h - r, r, r, ROUND_X + R, ROUND_Y + R, R, R, n, d);
    box(x + r, y, w - 2 * r, r, c, m); box(x + r, y + h - r, w - 2 * r, r, n, d); if (h > 2 * r) box(x, y + r, w, h - 2 * r, m, n);
}
void outline(float x, float y, float w, float h, float r, uint32_t c) {
    constexpr float R = ROUND / 2; const float t = r * 5 / R;
    put(0, x, y, r, r, RING_X, ROUND_Y, R, R, c, c); put(0, x + w - r, y, r, r, RING_X + R, ROUND_Y, R, R, c, c);
    put(0, x, y + h - r, r, r, RING_X, ROUND_Y + R, R, R, c, c); put(0, x + w - r, y + h - r, r, r, RING_X + R, ROUND_Y + R, R, R, c, c);
    box(x + r, y, w - 2 * r, t, c); box(x + r, y + h - t, w - 2 * r, t, c); box(x, y + r, t, h - 2 * r, c); box(x + w - t, y + r, t, h - 2 * r, c);
}

// ---- letters
struct Letter { float u, v, w, h, left, top, step; };  // in ems
Letter s_letters[95]; const uint32_t s_font = 0;
void ourLetters() { for (int i = 0; i < 95; i++) { const short* a = font_at[i]; constexpr float k = 1.0f / FONT_SIZE; s_letters[i] = {float(a[0]), float(a[1]), float(a[2]), FONT_HIGH, a[4] * k, 0, a[3] * k / 16}; } }
const Letter* letter(char c) { return c >= 32 && c < 127 ? &s_letters[c - 32] : nullptr; }
float scale() { return 1.0f / FONT_SIZE; }
float wide(const char* s, float size) { float w = 0; for (; *s; s++) if (const Letter* l = letter(*s)) w += l->step; return w * size; }
void text(float x, float y, float size, const char* s, uint32_t c, uint32_t d) {  // y: the top of the line
    const float k = scale() * size;
    for (; *s; s++) if (const Letter* l = letter(*s)) { if (*s != ' ') put(s_font, x + l->left * size, y, l->w * k, l->h * k, l->u, l->v, l->w, l->h, c, d); x += l->step * size; }
}
void text(float x, float y, float size, const char* s, uint32_t c) { text(x, y, size, s, c, c); }
void edged(float x, float y, float size, const char* s, uint32_t c, uint32_t d, uint32_t edge, float e) {  // with an edge all around
    static const float to[8][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}, {-.7f, -.7f}, {.7f, -.7f}, {-.7f, .7f}, {.7f, .7f}};
    for (auto& t : to) text(x + t[0] * e, y + t[1] * e, size, s, edge);
    text(x, y, size, s, c, d);
}
void pictures() {  // ours: four bits a dot, in tiles of 8 x 8
    uint8_t* const to = ram(OURS); std::memset(to, 0, SIDE * SIDE / 2);
    const auto dot = [&](uint32_t x, uint32_t y, uint32_t v) { to[(y / 8 * (SIDE / 8) + x / 8) * 32 + y % 8 * 4 + x % 8 / 2] |= uint8_t(v << (x & 1 ? 0 : 4)); };
    uint32_t n = 0; for (uint32_t i = 0; i < sizeof font_runs; i++) for (int k = font_runs[i] >> 4; k >= 0 && n < SIDE * SIDE; k--, n++) if (n / SIDE < FONT_ROWS) dot(n % SIDE, n / SIDE, font_runs[i] & 15);
    for (int y = 0; y < ROUND; y++) for (int x = 0; x < ROUND; x++) {
        const float a = float(x) + .5f - ROUND / 2, b = float(y) + .5f - ROUND / 2, in = ROUND / 2 - sqrtf(a * a + b * b), edge = 5.5f - in;
        const auto part = [](float v) { return uint32_t((v < 0 ? 0 : v > 1 ? 1 : v) * 15 + .5f); };
        dot(uint32_t(ROUND_X + x), uint32_t(ROUND_Y + y), part(in + .5f)); dot(uint32_t(RING_X + x), uint32_t(ROUND_Y + y), part((in + .5f < edge ? in + .5f : edge)));
    }
    ourLetters();
}

enum { DO_BACK = 100, DO_STANDARD };
struct Tab { const char* name; short rows[12]; const char* note; };
const Tab TABS[] = {
    {"Game", {S_VOLUME, S_PICTURES, S_RUMBLE, S_RUMBLE_SIZE, S_DEAD, S_MOVE, S_BEAM, DO_STANDARD, DO_BACK, -1}, "The buttons shown in the game follow the Buttons page."},
    {"Buttons", {S_CROSS, S_CIRCLE, S_SQUARE, S_TRIANGLE, S_L1, S_R1, S_L2, S_R2, DO_STANDARD, DO_BACK, -1}, "A, B, Z and the sword always stay on a button."}};
constexpr int TAB_COUNT = sizeof TABS / sizeof *TABS;
int s_tab, s_row;
int rows() { int n = 0; while (TABS[s_tab].rows[n] >= 0) n++; return n; }
void close() { menu_open = false; save(); redraw(); }

void paint() {
    int k = 0; while (k == s_newest.load() || k == s_playing.load() || k == s_before.load()) k++;  // three can be taken, there are four
    s_to = reinterpret_cast<Corner*>(ram(CORNERS + uint32_t(k) * LIST_BYTES)); s_n = 0; s_now = &s_list[k]; s_now->batches = 0;
    // old paper, ink and gold, as in the game's menus
    constexpr uint32_t WHITE = 0xF6F0DEFFu, TEAL = 0x23211AF4u, DARK = 0x2A241AFFu, BLUE = 0x9C2A1EFFu, YELLOW = 0xE6C877FFu, SHADE = 0x00000060u, GOLD = 0xB99B5CFFu;
    box(0, 0, 1280, 720, 0x00000048u);
    round(146, 92, 996, 576, 36, SHADE, SHADE); round(142, 84, 996, 576, 36, 0x34301FF4u, TEAL); outline(148, 90, 984, 564, 31, GOLD);
    edged(176, 32, 60, "Settings", WHITE, YELLOW, 0x1A1710FFu, 4);
    float x = 560; for (int i = 0; i < TAB_COUNT; i++) {
        const float w = wide(TABS[i].name, 27) + 44; if (i == s_tab) round(x, 108, w, 42, 21, WHITE, 0xD5C79FFFu);
        text(x + 22, 111, 27, TABS[i].name, i == s_tab ? DARK : WHITE); x += w + 12;
    }
    text(516, 111, 27, "L1", YELLOW); text(x + 6, 111, 27, "R1", YELLOW);
    const float h = 41, size = 26; float y = 164; const int n = rows();
    for (int i = 0; i < n; i++, y += h) {
        const int id = TABS[s_tab].rows[i]; const bool on = i == s_row;
        if (on) { round(168, y + 2, 944, h, 20, SHADE, SHADE); round(166, y - 1, 948, h, 20, GOLD, 0x7E6636FFu); round(169, y + 2, 942, h - 6, 17, WHITE, 0xD5C79FFFu); }
        const uint32_t c = on ? DARK : WHITE; const float ty = y + (h - 2 - size * FONT_HIGH / FONT_SIZE) / 2;
        text(196, ty, size, id == DO_BACK ? "Back" : id == DO_STANDARD ? "Reset this page" : SETTINGS[id].name, c);
        if (id >= S_COUNT) continue;
        const Setting& q = SETTINGS[id]; char v[48]; if (q.names) snprintf(v, sizeof v, "%s", q.names[set[id] - q.low]); else snprintf(v, sizeof v, "%d%%", set[id]);
        const float w = wide(v, size);
        if (q.names) { text(1070 - w, ty, size, v, c); if (on) { text(1070 - w - 26, ty, size, "<", BLUE); text(1078, ty, size, ">", BLUE); } }
        else {
            const float part = float(set[id] - q.low) / float(q.high - q.low), my = y + h / 2 - 2; text(1084 - w, ty, size, v, c);
            round(740, my - 5, 240, 10, 5, on ? 0xA99C78FFu : 0x5A5238FFu, on ? 0xA99C78FFu : 0x5A5238FFu); if (part > .05f) round(740, my - 5, 240 * part, 10, 5, BLUE, 0x7A1C12FFu);
            round(740 + 240 * part - 11, my - 11, 22, 22, 11, BLUE, BLUE); round(740 + 240 * part - 8, my - 8, 16, 16, 8, WHITE, 0xE4D8B4FFu);
        }
    }
    if (TABS[s_tab].note) text(196, y + 6, 23, TABS[s_tab].note, 0xD8CCA8FFu);
    const char* const keys = "Cross: choose    Circle: back    Left / Right: change"; text(640 - wide(keys, 22) / 2, 618, 22, keys, WHITE);
    s_newest.store(k, std::memory_order_release);
}
}
bool menu_open;
void menu_input(unsigned held) {
    static unsigned was; static int again; unsigned hit = held & ~was; was = held;
    if (hit & M_OPEN) { if (menu_open) close(); else { static bool made; if (!made) { made = true; pictures(); } menu_open = true; s_row = 0; } hit = 0; }
    if (!menu_open) { if (s_newest.load(std::memory_order_relaxed) >= 0) s_newest.store(-1, std::memory_order_release); return; }
    if (held & 15) { if (hit & 15) again = 24; else if (--again <= 0) { hit |= held & 15; again = 5; } }
    if (hit & (M_PREV | M_NEXT)) { s_tab = (s_tab + (hit & M_NEXT ? 1 : TAB_COUNT - 1)) % TAB_COUNT; s_row = 0; hit = 0; }
    const int n = rows(); if (hit & M_UP) s_row = (s_row + n - 1) % n; if (hit & M_DOWN) s_row = (s_row + 1) % n;
    const int id = TABS[s_tab].rows[s_row];
    if (id < S_COUNT) {
        const Setting& q = SETTINGS[id]; int v = set[id];
        if (hit & M_RIGHT || (hit & M_OK && q.names)) v += q.step; else if (hit & M_LEFT) v -= q.step;
        const int before = set[id]; set[id] = v < q.low ? q.names ? q.high : q.low : v > q.high ? q.names ? q.low : q.high : v;
        if (id >= S_CROSS && id <= S_R2 && set[id] != before) giveOn(id, before);
    } else if (hit & M_OK) { if (id == DO_BACK) close(); else for (int i = 0; TABS[s_tab].rows[i] >= 0; i++) if (TABS[s_tab].rows[i] < S_COUNT) standard(TABS[s_tab].rows[i]); }
    if (hit & M_BACK) close();
    if (hit) apply();
    if (menu_open) paint();
}

void menu_play() {
    if (s_newest.load(std::memory_order_relaxed) < 0 && s_playing.load(std::memory_order_relaxed) < 0) return;
    s_before.store(s_playing.load()); int k;
    do s_playing.store(k = s_newest.load()); while (s_newest.load() != k);  // once it says so, nobody writes to that list
    if (k < 0) return;
    const GxSink& s = *mkw_renderer_sink();
    const auto bp = [&](uint32_t r, uint32_t v) { s.load_bp(s.ctx, r << 24 | (v & 0xFFFFFFu)); };
    const auto xf = [&](uint16_t a, uint32_t v) { s.load_xf(s.ctx, a, &v, 1); };
    const auto xff = [&](uint16_t a, std::initializer_list<float> v) { uint32_t w[16]; unsigned n = 0; for (float f : v) std::memcpy(&w[n++], &f, 4); s.load_xf(s.ctx, a, w, n); };
    uint32_t from, size; gx_overlay_begin(&from, &size);
    const uint32_t x = from & 1023, y = from >> 10 & 1023, w = (size & 1023) + 1, h = (size >> 10 & 1023) + 1;
    bp(0x20, (x + 342) << 12 | (y + 342)); bp(0x21, (x + w + 341) << 12 | (y + h + 341)); bp(0x59, 171 << 10 | 171);
    bp(0x00, 1 | 1 << 4 | 1 << 10);                                  // one texture coordinate, one color, two steps, both sides
    bp(0x10, 0); bp(0x11, 0);
    bp(0x40, 0); bp(0x41, 1 | 1 << 3 | 5 << 5 | 4 << 8); bp(0x42, 0);  // no depth; drawn over what is there by its alpha
    bp(0xF1, 0); bp(0xF3, 7 << 16 | 7 << 19); bp(0xF5, 0); bp(0xF6, 1 << 2); bp(0xF7, 2 | 3 << 2);
    bp(0x28, 1 << 6);
    bp(0xC0, 2 << 12 | 4 << 8 | 8 << 4 | 15 | 1 << 19);              // the texture chooses between two colors
    bp(0xC1, 1 << 13 | 2 << 10 | 4 << 7 | 7 << 4 | 1 << 19);
    bp(0xC2, 15 << 12 | 0 << 8 | 10 << 4 | 15 | 1 << 19);            // times the corners' color
    bp(0xC3, 7 << 13 | 0 << 10 | 5 << 7 | 7 << 4 | 1 << 19);
    s.load_cp(s.ctx, 0x50, 1 << 9 | 1 << 13); s.load_cp(s.ctx, 0x60, 1);
    s.load_cp(s.ctx, 0x77, 3 << 1 | 3 << 4 | 1 << 13 | 5 << 14 | 1 << 21 | 2 << 22 | 15u << 25 | 1 << 30);  // 16-bit places in eighths, 16-bit texture coordinates
    s.load_cp(s.ctx, 0x87, 0x80000000u); s.load_cp(s.ctx, 0x97, 0);
    const uint32_t index = 0x3C << 6;
    s.load_cp(s.ctx, 0x30, index); s.load_cp(s.ctx, 0x40, 0); xf(0x1018, index); xf(0x1019, 0);
    xff(0x0000, {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0}); xff(0x00F0, {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0});
    xf(0x1008, 0x11); xf(0x1009, 1); xf(0x100E, 1); xf(0x1010, 1); xf(0x1012, 0); xf(0x103F, 1); xf(0x1040, 5 << 7);
    xff(0x101A, {w / 2.0f, h / -2.0f, 16777215.0f, x + w / 2.0f + 342, y + h / 2.0f + 342, 16777215.0f});
    xff(0x1020, {2 / 1280.0f, -1, -2 / 720.0f, 1, -1, -0.5f}); xf(0x1026, 1);
    const auto color = [&](uint32_t r, uint32_t c) { bp(r, (c >> 24) | (c & 255) << 12); for (int n = 0; n < 3; n++) bp(r + 1, (c >> 8 & 255) | (c >> 16 & 255) << 12); };
    color(0xE2, 0xFFFFFF00u); color(0xE4, 0xFFFFFFFFu);
    const List& l = s_list[k];
    for (uint32_t i = 0; i < l.batches; i++) {
        const Batch& b = l.batch[i]; const Picture& t = s_picture[b.picture];
        bp(0x80, 1 << 4 | 4 << 5); bp(0x84, 0); bp(0x88, uint32_t(t.w - 1) | uint32_t(t.h - 1) << 10); bp(0x94, (t.at & 0x1FFFFFFFu) >> 5);
        bp(0x30, t.w - 1u); bp(0x31, t.h - 1u);
        for (uint32_t done = 0; done < b.count;) {
            const uint32_t n = b.count - done < 2048 ? b.count - done : 2048;
            s.draw(s.ctx, 0x80, 7, uint16_t(n), ram(CORNERS + uint32_t(k) * LIST_BYTES + (b.first + done) * uint32_t(sizeof(Corner))), sizeof(Corner)); done += n;
        }
    }
    gx_overlay_end();
}
