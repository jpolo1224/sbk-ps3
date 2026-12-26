#include "game_image.h"
#include <cstring>

namespace game {
static bool inside(uint32_t a, uint32_t n) { return a >= MEM1 && a <= IMAGE_END && n <= IMAGE_END - a; }

bool load_dol(Image& im, const uint8_t* d, size_t n) {
    if (n < 0x100) { im.error = "main.dol is too short"; return false; }
    uint32_t bss = be32(d + 0xD8), len = be32(d + 0xDC);
    if (!inside(bss, len)) { im.error = "main.dol: bad bss"; return false; }
    memset(im.mem + (bss - MEM1), 0, len); im.bss[im.bsses++] = {bss, bss + len};
    for (int i = 0; i < 18; i++) {
        uint32_t o = be32(d + 4 * i), a = be32(d + 0x48 + 4 * i), s = be32(d + 0x90 + 4 * i);
        if (!s) continue;
        if (o > n || s > n - o || !inside(a, s)) { im.error = "main.dol: bad section"; return false; }
        memcpy(im.mem + (a - MEM1), d + o, s);
        if (i < 7) im.code[im.codes++] = {a, a + s};
    }
    return true;
}

// An RSO module's header: sections, then what it exports and needs, with the places to fill in
namespace { enum { SECTS = 8, SECT_AT = 12, BSS = 28, IREL = 48, IREL_N = 52, EREL = 56, EREL_N = 60, EXP = 64, EXP_N = 68, EXP_NAMES = 72, IMP = 76, IMP_N = 80, IMP_NAMES = 84 }; }
static uint32_t find(const uint8_t* d, const char* name, uint32_t* section) {
    const uint8_t* e = d + be32(d + EXP); const char* names = reinterpret_cast<const char*>(d + be32(d + EXP_NAMES));
    for (uint32_t i = 0; i < be32(d + EXP_N) / 16; i++, e += 16) if (!strcmp(names + be32(e), name)) { *section = be32(e + 8); return be32(e + 4); }
    *section = ~0u; return 0;
}
// where a section of the module lies: as in the file, and the empty one behind the last
static uint32_t place(const uint8_t* d, uint32_t section) {
    if (section >= be32(d + SECTS)) return 0;
    const uint8_t* s = d + be32(d + SECT_AT) + 8 * section; const uint32_t o = be32(s);
    if (o) return MODULE + o;
    if (!be32(s + 4)) return 0;
    uint32_t end = 0; for (uint32_t i = 0; i < be32(d + SECTS); i++) { const uint8_t* t = d + be32(d + SECT_AT) + 8 * i; if (be32(t) && be32(t) + be32(t + 4) > end) end = be32(t) + be32(t + 4); }
    return MODULE + ((end + 31) & ~31u);
}
uint32_t module_export(const uint8_t* d, const char* name) { uint32_t s, v = find(d, name, &s), p = place(d, s); return p ? p + v : 0; }

bool load_module(Image& im, const uint8_t* d, size_t n, const uint8_t* names, size_t m) {
    if (n < 0x100 || m < 0x100 || be32(d + EXP_N) + be32(d + EXP) > n || be32(d + IREL) + be32(d + IREL_N) > n || be32(d + EREL) + be32(d + EREL_N) > n || be32(d + IMP) + be32(d + IMP_N) > n) { im.error = "the module is too short"; return false; }
    const uint32_t text = MODULE + be32(d + be32(d + SECT_AT) + 8), text_end = text + be32(d + be32(d + SECT_AT) + 12);
    uint32_t end = 0;
    for (uint32_t i = 0; i < be32(d + SECTS); i++) {
        const uint8_t* s = d + be32(d + SECT_AT) + 8 * i; const uint32_t o = be32(s), len = be32(s + 4), to = place(d, i);
        if (!len) continue;
        if (!to || len > MODULE_END - to || (o && o + len > n)) { im.error = "the module does not fit"; return false; }
        if (o) memcpy(im.mem + (to - MEM1), d + o, len); else memset(im.mem + (to - MEM1), 0, len);
        if (to + len > end) end = to + len;
    }
    memcpy(im.mem + (MODULE - MEM1), d, text - MODULE);  // the header, up to the code
    auto put = [&](uint32_t to, unsigned type, uint32_t v) {
        uint8_t* p = im.mem + (to - MEM1);
        if (im.pointer && type != 10 && v >= text && v < text_end) im.pointer(im.user, to, v);
        switch (type) {
            case 1: put32(p, v); return true;
            case 4: put16(p, v); return true;
            case 6: put16(p, (v + 0x8000) >> 16); return true;
            case 10: put32(p, (be32(p) & ~0x03FFFFFCu) | ((v - to) & 0x03FFFFFCu)); return true;
        }
        return false;
    };
    for (uint32_t i = 0; i < be32(d + IREL_N) / 12; i++) {
        const uint8_t* r = d + be32(d + IREL) + 12 * i; const uint32_t p = place(d, be32(r + 4) >> 8);
        if (!p || be32(r) >= end - MODULE || !put(MODULE + be32(r), be32(r + 4) & 255, p + be32(r + 8))) { im.error = "the module: a place that cannot be filled in"; return false; }
    }
    uint32_t last = ~0u, value = 0; const char* needs = reinterpret_cast<const char*>(d + be32(d + IMP_NAMES));
    for (uint32_t i = 0; i < be32(d + EREL_N) / 12; i++) {
        const uint8_t* r = d + be32(d + EREL) + 12 * i; const uint32_t which = be32(r + 4) >> 8;
        if (which != last) { uint32_t s; value = find(names, needs + be32(d + be32(d + IMP) + 12 * which), &s); if (s >= 1 && s <= 2) value += SECTIONS[s]; else { im.error = "the module needs a function the game does not have"; return false; } last = which; }
        if (be32(r) >= end - MODULE || !put(MODULE + be32(r), be32(r + 4) & 255, value + be32(r + 8))) { im.error = "the module: a place that cannot be filled in"; return false; }
    }
    if (im.pointer) {
        const uint8_t* e = d + be32(d + EXP); for (uint32_t i = 0; i < be32(d + EXP_N) / 16; i++, e += 16) if (be32(e + 8) == 1) im.pointer(im.user, 0, text + be32(e + 4));
        im.pointer(im.user, 0, module_begin(d, 0)); im.pointer(im.user, 0, module_begin(d, 1));
    }
    im.code[im.codes++] = {text, text_end};
    return true;
}
}
