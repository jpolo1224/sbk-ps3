// The game's code files as the Wii has them in memory: main.dol from the player's disc.
// The same code runs on the PS3 and in the tools on a computer.
#pragma once
#include <cstdint>
#include <cstddef>

namespace game {
constexpr uint32_t MEM1 = 0x80000000u, IMAGE_END = 0x80830000u;  // main.dol lies in this range

struct Range { uint32_t from, to; };
// USA, revision 0
constexpr uint32_t ENTRY = 0x80006124u, SDA = 0x808066C0u, SDA2 = 0x8080DA60u;
// What r13 holds on the PS3. The game's own value leaves no free place in its reach for what our code and the game's share
// (tools/lift/lift.h), so ours is this much further on, and every use of r13 is moved back by as much.
constexpr uint32_t R13 = 0x80809400u;
// what the start code copies and clears: a table that lies among the code, and has to stay as it is
constexpr Range START_TABLE = {0x80006420u, 0x800064E0u};
// The Wii's processor can turn part of its cache into 16 KB of memory at 0xE0000000. This game only turns it off.
constexpr uint32_t LOCKED_CACHE = 0x93FF0000u, WII_LOCKED_CACHE = 0xE0000000u;
constexpr Range LOCKED_CACHE_USERS[] = {{0, 0}};
// The game wipes the unused part of its main stack when it sets up threads. The shared block lies at the bottom of that
// stack, so the stack ends above it: the place that makes the address, and the new end.
constexpr uint32_t STACK_END_AT = 0x8054445Cu, STACK_END = 0x80811400u, WII_STACK_END = 0x80810628u;
// Runs a function with the processor's address translation off, only to set that translation up: it returns at once.
constexpr uint32_t REAL_MODE = 0x805426D0u;

// Functions of the game's that run as they are unless something waits for the game (the shared block's PEND): then ours is
// called instead (kernel.cpp).
constexpr uint32_t SOFT[] = {0x80541740u, 0x80541754u};
// Places that our code enters: the idle loop, and the handlers for interrupts and the clock
constexpr uint32_t INSIDE[] = {0x80544B08u, 0x80544B14u, 0x80541BBCu, 0x8053C7B0u, 0x80544BE4u};

constexpr uint32_t MISSIONS = 0x80674F30u, MISSION_COUNT = 116;   // ten bytes each: its number, its level, which of the level's, a limit, its movies
// Small functions that ours in fast.cpp stand in for, in their order: a copy, a fill, the unpacking of a file, the sound's echo,
// lines of zeros, the product of two matrices, the matrix that turns back, a turn as a matrix, skinning on two bones
constexpr uint32_t FAST[] = {0x80004000u, 0x80004050u, 0x8009BFBCu, 0x80560070u, 0x8053D4C8u, 0x80548D8Cu, 0x80548EA8u, 0x80549174u, 0x803E0B34u,
                             0x8053D410u, 0x8053D440u, 0x8053D470u, 0x8053D49Cu,      // what says that memory has changed
                             0x801DD254u, 0x801DD650u,     // plants in the wind, and their matrices and colours
                             0x800843A8u,    // how far a point is from a path; it takes a float too and gives one back
                             // the movie player (movie.cpp), in the module: 64 numbers turned back, a picture's colours, squares alone,
                             // on one other picture or on the mean of two, and how those are fetched: 8 or 16 wide, between lines or columns
                             0x81820A48u, 0x8180048Cu, 0x81812C7Cu, 0x81813298u, 0x81813458u, 0x8180EFE8u, 0x8180F4C8u, 0x8180F95Cu, 0x8180FBA4u,
                             0x81814438u, 0x81814A58u, 0x81814F18u, 0x81815378u};
// Loops inside functions that ours stand in for: ours is called at `from` with these registers of the game's (31 at most, 0: no
// more), and the game goes on at `to`, which counts on no register a call may change. They follow FAST in fast.cpp's list
struct Loop { uint32_t from, to; uint8_t reg[6]; };
constexpr Loop LOOPS[] = {{0x800860F4u, 0x800861C0u, {29, 4, 5, 30, 31, 0}},      // the least and the most of the last hundred movements of a controller
                          {0x80086234u, 0x800865E0u, {29, 18, 16, 31, 30, 14}}};  // where they went up and down hard
constexpr uint32_t CACHE[] = {0x8053D3E4u};   // throws lines of the cache away: the PS3's caches agree with memory by themselves
constexpr uint32_t ROOT = 0x80376BB4u;  // a square root bit by bit, rounded as the PS3's own instruction does it
// Loops that wait for an interrupt to change something, without a call to the system: each turn passes through our code
// first (kernel.cpp: Waiting), where interrupts are taken.
constexpr uint32_t WAITS[] = {0x803D04D0u, 0x80547164u, 0x805C7708u, 0x80089490u, 0x800895DCu, 0x8053EE1Cu, 0x8053EE70u, 0x8053EEC4u, 0x8053F000u, 0x8053F048u, 0x8053F254u, 0x8053F2E8u, 0x8053F510u, 0x805402C0u, 0x80540808u, 0x80540A1Cu, 0x80542F80u, 0x8054ED98u, 0x8054EE64u, 0x8054F0B4u, 0x8055004Cu, 0x80550088u, 0x805500F4u, 0x80550130u, 0x8055AAC0u, 0x805C769Cu};
constexpr uint32_t WAIT_SKIP = 16;  // bytes of ours in front of the loop's own first instruction

// Where the game walks along a list, the next things in it are asked for ahead of time: a PS3 waits some 450 steps for a line
// of 128 bytes that is in none of its caches (tools/cache.cpp says where it waits). Before the instruction at `at`: the word at
// reg + index + offset is an address (when `follow`), and the lines at that + near and that + far are asked for (far 0: only the
// one). It may be any number: asking for a line that does not exist does nothing. The word itself has to lie in memory.
struct Ahead { uint32_t at; uint8_t reg, index; int16_t offset; bool follow; int16_t near, far; };
constexpr Ahead AHEAD[] = {
    {0x803770B0u, 28, 0, 0, false, 1168, 0},    // things of 116 bytes, the tenth from here,
    {0x803770BCu, 29, 0, 0, false, 3272, 0},    // and their second halves of 324
    {0x800901A8u, 29, 0, 0, false, 264, 0}, {0x800901B8u, 30, 0, 0, false, 548, 0},     // things that may touch
    {0x80084460u, 3, 0, 0, false, 192, 0},      // the keys of what is animated
    {0x8055BAB8u, 25, 0, 0, false, -3568, 0},   // a list that lies backwards in memory
    {0x80564818u, 5, 0, 0, false, 1792, 0},     // voices
    {0x8059E898u, 29, 0, 0, false, 424, 460}, {0x8059E89Cu, 3, 0, 0, false, 1516, 0},   // what makes sparks and smoke
    {0x8005EE78u, 3, 0, 0, false, 667, 0},
    {0x800A9318u, 22, 0, 0, false, 1632, 0},
    {0x80579CD4u, 4, 0, 0, false, 812, 0},      // boxes that are compared
    {0x8008A0F8u, 5, 0, 0, false, -512, 0},
    {0x8040D3E0u, 10, 0, 0, false, 128, 0}, {0x80409814u, 25, 0, 0, false, 516, 0}, {0x8040962Cu, 26, 0, 0, false, 256, 0},     // bones
    {0x801DDDF8u, 3, 0, 0, false, -512, 0},
    {0x801345B8u, 3, 0, 0, false, 6168, 0}, {0x80131DA8u, 3, 0, 0, false, 412, 464},
    {0x80389040u, 3, 0, 0, false, 224, 0},
    {0x80522278u, 5, 0, 0, false, 384, 0},
    {0x80071A28u, 30, 0, 12, true, 88, 0},      // the next object that is drawn
    {0x8056BDF4u, 3, 0, 0, false, 76, 0},
    {0x803F45D4u, 24, 0, 0, false, 52, 0},
    {0x80404488u, 30, 0, 0, false, 244, 0}, {0x8040CA04u, 29, 0, 0, false, 128, 0},
    {0x80381834u, 3, 0, 0, false, 1472, 1580},
};

// The game's one module: the HOME menu and the movie player. The game puts it in a free piece of memory; here it has a place of
// its own, right above the Wii's first memory, so that it can be converted like the rest.
constexpr uint32_t MODULE = 0x81800000u, MODULE_END = 0x81890000u;
constexpr uint32_t MODULE_LOAD = 0x800C905Cu, MODULE_UNLOAD = 0x800C920Cu;   // the game's functions for it
constexpr uint32_t MODULE_LINKS = 0x806BCC50u, MODULE_LINK_COUNT = 31;        // names, and the variables that get their addresses
constexpr uint32_t MODULE_NAMES = 0x8066A98Cu;                                // the text with the name of the file that lists the game's functions
constexpr uint32_t MODULE_NONE = 0x800C8DC4u, MODULE_VARIABLE = 0x80803F54u;  // what the variables hold without it; the game's pointer to it
constexpr uint32_t SECTIONS[] = {0, 0x80004000u, 0x80026C00u};                // of main.dol, as the game's list of names counts them

struct Image {
    uint8_t* mem;          // stands for MEM1
    Range code[8]; int codes = 0;
    Range bss[8]; int bsses = 0;
    // called for every word a module's relocations fill with an address
    void (*pointer)(void* user, uint32_t at, uint32_t value) = nullptr; void* user = nullptr;
    const char* error = nullptr;
};
inline uint32_t be32(const uint8_t* p) { return uint32_t(p[0]) << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
inline uint32_t be16(const uint8_t* p) { return uint32_t(p[0]) << 8 | p[1]; }
inline void put32(uint8_t* p, uint32_t v) { p[0] = v >> 24; p[1] = v >> 16; p[2] = v >> 8; p[3] = v; }
inline void put16(uint8_t* p, uint32_t v) { p[0] = v >> 8; p[1] = v; }

bool load_dol(Image& im, const uint8_t* dol, size_t n);
// names: the game's list of its own functions (.sel)
bool load_module(Image& im, const uint8_t* module, size_t n, const uint8_t* names, size_t m);
uint32_t module_export(const uint8_t* module, const char* name);  // its address, or 0
inline uint32_t module_begin(const uint8_t* d, int which) { return MODULE + be32(d + be32(d + 12) + 8 * d[32 + which]) + be32(d + 36 + 4 * which); }  // what runs when it is loaded (0) and unloaded (1)
}
