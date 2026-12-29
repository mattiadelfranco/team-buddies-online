// rec.h - interface between the recompiled game code and the native runtime.
#pragma once
#include <cstdint>
#include <cstring>

typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;
typedef int8_t s8;
typedef int16_t s16;
typedef int32_t s32;
typedef int64_t s64;

// What the recompiled code takes from the runtime. On Windows a library must say so (TB_MODULE: the game's code library,
// recomp/module/) and the program that it is loaded into must offer it (TB_ENGINE); elsewhere, and with both linked
// into one program, names are enough.
#if defined _WIN32 && defined TB_MODULE
#define REC_API __declspec(dllimport)
#elif defined _WIN32 && defined TB_ENGINE
#define REC_API __declspec(dllexport)
#else
#define REC_API
#endif

struct CPU {
    u32 r[32];
    u32 hi, lo;
    u32 pc;        // interpreter / diagnostics only
    u32 cop0[32];  // 12 = SR, 13 = CAUSE, 14 = EPC
    u32 escape;    // pending non-local return target (see recomp: "escapes"), 0 = none
};

REC_API extern CPU g_cpu;

// ------------------------------------------------------------------ timing
// g_cycles counts executed guest instructions; the scheduler converts to CPU cycles.
REC_API extern u64 g_cycles;
REC_API extern u64 g_next_event;
REC_API void rt_events(CPU* c);

#define CYCLES(n) (g_cycles += (n))
#define SAFEPOINT() do { if (g_cycles >= g_next_event) rt_events(c); } while (0)

// ------------------------------------------------------------------ memory
// Main RAM: 16 MB, eight times the PlayStation's 2 MB, for custom levels (maps/*.tbmap) bigger than the game's own.
// The game finds its size at start (bios.cpp: the SN startup's RAM size word) and gives what is above its 2 MB to its
// heap. 16 MB is the most the console's DMA can reach: its addresses, and the GPU's linked lists, are 24 bits.
constexpr u32 RAM_BYTES = 0x01000000, RAM_MASK = RAM_BYTES - 1;
// The top 2 MB are the port's: the game is told its RAM ends below them (bios.cpp), so its heap and stack never reach them.
constexpr u32 PORT_RAM = 0x80000000u + RAM_BYTES - 0x200000;
// ------------------------------------------------------------------ the rewrite
// Families of the game's routines the port has code of its own for (game/recompiled/ours.cpp). A routine of ours stands behind
// an entry hook in its family's recomp/*.inc, "if (ours(OURS_CRATES) && crate_fall(c)) return;": it takes its
// arguments from the registers and RAM as the game's does and leaves the same RAM, in the same layout; the game's own
// runs while its family is off. Such a routine is declared in its family's NAME_routines.h, in the family's folder, which
// routines.h names: the game's code library is compiled with those files and this one alone.
// A family that is finished and proven is on for everyone (OURS_FOR_ALL, below), and never off again. TB_OURS, a
// list of families or "all", turns more of them on (test harness).
// tools/same_run.py GAME GAME DISC --env-b TB_OURS=FAMILY is the proof that a family not yet on for everyone leaves
// the memory the game's own leaves; for a change to one that is on for everyone, the game built before it:
// tools/same_run.py BEFORE AFTER DISC. A game does not start with a word in TB_OURS that changes nothing (ours.cpp).
// tools/same_routines.py is the second, routine by routine on cases drawn at random: a family lists its routines and
// how to draw their cases in its *_test.cpp (routine_test.h).
// The game copies places and directions with two bytes nobody filled, so that what an earlier routine left on the stack
// ends up in its records, and ours leaves something else there. So every routine's place on the stack is zeros when it starts
// (recomp.cpp, clear_frame).
enum : u32 {
    OURS_RULES = 1 << 0, OURS_CRATES = 1 << 1, OURS_SHOTS = 1 << 2, OURS_WEAPONS = 1 << 3, OURS_VEHICLES = 1 << 4,
    OURS_UNITS = 1 << 5, OURS_TEAMS = 1 << 6, OURS_AI = 1 << 7, OURS_PHYSICS = 1 << 8, OURS_VIEW = 1 << 9,
    OURS_BATTLE = 1 << 10, OURS_LISTS = 1 << 12, OURS_EFFECTS = 1 << 13, OURS_START = 1 << 14,
    OURS_TYPES = 1 << 15, OURS_TURN = 1 << 16, OURS_GROUND = 1 << 17, OURS_SCENERY = 1 << 18,
    OURS_BODIES = 1 << 19, OURS_MODELS = 1 << 20,
    OURS_SPECIES = 1 << 21, OURS_SOUNDS = 1 << 22, OURS_DRAWN = 1 << 23
};
// The families that run as the port's own code for everyone. A family comes here when all its routines are written and
// whole battles and a snapshot carried on leave the same memory with it on as with it off (tools/same_run.py). OURS_TURN
// alone does not: it counts how long sounds last in steps of the battle, where the game asks the sound chip, so that online
// play can play steps again (battle_replay.h). Nor does OURS_DRAWN: the game's packets for a view are not built, and what only
// they were drawn by is not written.
constexpr u32 OURS_FOR_ALL =
    OURS_SHOTS | OURS_UNITS | OURS_WEAPONS | OURS_CRATES | OURS_TEAMS | OURS_LISTS | OURS_BATTLE | OURS_AI |
    OURS_VIEW | OURS_RULES | OURS_EFFECTS | OURS_PHYSICS | OURS_VEHICLES | OURS_TYPES |
    OURS_TURN | OURS_SCENERY | OURS_BODIES | OURS_MODELS | OURS_SPECIES | OURS_GROUND | OURS_START | OURS_SOUNDS |
    OURS_DRAWN;
// The players' game (its program, TB_ENGINE, and its library of the game's code, TB_MODULE) has those families on from
// the moment it is compiled: of "if (ours(OURS_SHOTS)) { mine(c); return; }" and the game's own routine after it the
// compiler keeps the call of ours alone, so the routines of the game's that a family replaces are not in that game.
// A game built whole from the disc (build.sh, build_mac.sh, build.bat) keeps every one of them: TB_OURS_CHECK
// and the routine tests, which run the game's own beside ours, work there only (ours.cpp, ours_start).
#if defined TB_ENGINE || defined TB_MODULE
constexpr u32 OURS_WITHOUT_THE_GAMES_OWN = OURS_FOR_ALL;
#else
constexpr u32 OURS_WITHOUT_THE_GAMES_OWN = 0;
#endif
REC_API extern u32 g_ours;
static inline bool ours(u32 family) { return (OURS_WITHOUT_THE_GAMES_OWN & family) != 0 || (g_ours & family) != 0; }

// Another form of the hook: "if (ours_run(c, OURS_SHOTS, 0x8010A050u, mine)) return;". It runs `mine` in the place of the
// game's routine at that address when the family is on; `mine` gives back what the routine leaves in v0, or nothing.
// With it each call a battle makes can be compared with the game's own (ours_check.cpp, TB_OURS_CHECK).
REC_API void ours_run_checked(CPU* c, u32 family, u32 routine, u32 (*mine)(CPU*));
REC_API void ours_run_checked(CPU* c, u32 family, u32 routine, void (*mine)(CPU*));
template <class Result> static inline bool ours_run(CPU* c, u32 family, u32 routine, Result (*mine)(CPU*)) {
    if (!ours(family)) return false;
    ours_run_checked(c, family, routine, mine);
    return true;
}

REC_API extern u8* g_ram;
REC_API extern u8 g_scratch[1024]; // data cache used as scratchpad

REC_API u8 io_read8(u32 a);
REC_API u16 io_read16(u32 a);
REC_API u32 io_read32(u32 a);
REC_API void io_write8(u32 a, u8 v);
REC_API void io_write16(u32 a, u16 v);
REC_API void io_write32(u32 a, u32 v);

static inline u8 mem_read8(u32 a) {
    u32 p = a & 0x1FFFFFFF;
    if (p < RAM_BYTES) return g_ram[p & RAM_MASK];
    if ((p & 0xFFFFFC00) == 0x1F800000) return g_scratch[p & 0x3FF];
    return io_read8(a);
}
static inline u16 mem_read16(u32 a) {
    u32 p = a & 0x1FFFFFFF;
    u16 v;
    if (p < RAM_BYTES) { memcpy(&v, g_ram + (p & (RAM_MASK & ~1u)), 2); return v; }
    if ((p & 0xFFFFFC00) == 0x1F800000) { memcpy(&v, g_scratch + (p & 0x3FE), 2); return v; }
    return io_read16(a);
}
static inline u32 mem_read32(u32 a) {
    u32 p = a & 0x1FFFFFFF;
    u32 v;
    if (p < RAM_BYTES) { memcpy(&v, g_ram + (p & (RAM_MASK & ~3u)), 4); return v; }
    if ((p & 0xFFFFFC00) == 0x1F800000) { memcpy(&v, g_scratch + (p & 0x3FC), 4); return v; }
    return io_read32(a);
}
// debugging aid: writes to [g_watch_lo, g_watch_lo + g_watch_len) are reported (TB_WATCH)
REC_API extern u32 g_watch_lo, g_watch_len;
REC_API void watch_hit(u32 a, u32 v, int size);

static inline void mem_write8(u32 a, u8 v) {
    u32 p = a & 0x1FFFFFFF;
    if (p < RAM_BYTES) {
        if ((p & RAM_MASK) - g_watch_lo < g_watch_len) watch_hit(a, v, 1);
        g_ram[p & RAM_MASK] = v;
        return;
    }
    if ((p & 0xFFFFFC00) == 0x1F800000) { g_scratch[p & 0x3FF] = v; return; }
    io_write8(a, v);
}
static inline void mem_write16(u32 a, u16 v) {
    u32 p = a & 0x1FFFFFFF;
    if (p < RAM_BYTES) {
        if ((p & (RAM_MASK & ~1u)) - g_watch_lo < g_watch_len) watch_hit(a, v, 2);
        memcpy(g_ram + (p & (RAM_MASK & ~1u)), &v, 2);
        return;
    }
    if ((p & 0xFFFFFC00) == 0x1F800000) { memcpy(g_scratch + (p & 0x3FE), &v, 2); return; }
    io_write16(a, v);
}
static inline void mem_write32(u32 a, u32 v) {
    u32 p = a & 0x1FFFFFFF;
    if (p < RAM_BYTES) {
        if ((p & (RAM_MASK & ~3u)) - g_watch_lo < g_watch_len) watch_hit(a, v, 4);
        memcpy(g_ram + (p & (RAM_MASK & ~3u)), &v, 4);
        return;
    }
    if ((p & 0xFFFFFC00) == 0x1F800000) { memcpy(g_scratch + (p & 0x3FC), &v, 4); return; }
    io_write32(a, v);
}

// recomp.cpp: a routine has just taken its place on the stack. While the game draws, its stack is in the console's fast memory,
// 1 KB with nothing below it, and the C library's sprintf takes a place that begins before that memory does (the seconds over a
// lit ball in Bomb Ball). It only uses the upper part of it, so that is all there is to clear
static inline void clear_frame(CPU* c, u32 bytes) {
    constexpr u32 FAST_MEMORY = 0x1F800000;
    const u32 begins = c->r[29], ends = begins + bytes;
    const bool begins_before_it = begins < FAST_MEMORY && ends > FAST_MEMORY;
    for (u32 at = begins_before_it ? FAST_MEMORY : begins; at < ends; at += 4) mem_write32(at, 0);
}

// ------------------------------------------------------------------ instruction helpers
static inline void op_mult(CPU* c, u32 a, u32 b) {
    s64 r = (s64)(s32)a * (s64)(s32)b;
    c->lo = (u32)r;
    c->hi = (u32)((u64)r >> 32);
}
static inline void op_multu(CPU* c, u32 a, u32 b) {
    u64 r = (u64)a * b;
    c->lo = (u32)r;
    c->hi = (u32)(r >> 32);
}
static inline void op_div(CPU* c, u32 a, u32 b) {
    s32 n = (s32)a, d = (s32)b;
    if (d == 0) { c->hi = a; c->lo = n >= 0 ? 0xFFFFFFFFu : 1u; }
    else if (a == 0x80000000u && d == -1) { c->lo = 0x80000000u; c->hi = 0; }
    else { c->lo = (u32)(n / d); c->hi = (u32)(n % d); }
}
static inline void op_divu(CPU* c, u32 a, u32 b) {
    if (b == 0) { c->lo = 0xFFFFFFFFu; c->hi = a; }
    else { c->lo = a / b; c->hi = a % b; }
}
static inline u32 op_lwl(u32 r, u32 a) {
    u32 w = mem_read32(a & ~3u);
    switch (a & 3) {
    case 0: return (r & 0x00FFFFFF) | (w << 24);
    case 1: return (r & 0x0000FFFF) | (w << 16);
    case 2: return (r & 0x000000FF) | (w << 8);
    default: return w;
    }
}
static inline u32 op_lwr(u32 r, u32 a) {
    u32 w = mem_read32(a & ~3u);
    switch (a & 3) {
    case 0: return w;
    case 1: return (r & 0xFF000000) | (w >> 8);
    case 2: return (r & 0xFFFF0000) | (w >> 16);
    default: return (r & 0xFFFFFF00) | (w >> 24);
    }
}
static inline void op_swl(u32 a, u32 r) {
    u32 al = a & ~3u, m = mem_read32(al);
    switch (a & 3) {
    case 0: m = (m & 0xFFFFFF00) | (r >> 24); break;
    case 1: m = (m & 0xFFFF0000) | (r >> 16); break;
    case 2: m = (m & 0xFF000000) | (r >> 8); break;
    default: m = r; break;
    }
    mem_write32(al, m);
}
static inline void op_swr(u32 a, u32 r) {
    u32 al = a & ~3u, m = mem_read32(al);
    switch (a & 3) {
    case 0: m = r; break;
    case 1: m = (m & 0x000000FF) | (r << 8); break;
    case 2: m = (m & 0x0000FFFF) | (r << 16); break;
    default: m = (m & 0x00FFFFFF) | (r << 24); break;
    }
    mem_write32(al, m);
}

// ------------------------------------------------------------------ coprocessors
REC_API u32 cop0_read(CPU* c, u32 reg);
REC_API void cop0_write(CPU* c, u32 reg, u32 v);
REC_API void cop0_rfe(CPU* c);

REC_API u32 gte_read_data(u32 reg);
REC_API void gte_write_data(u32 reg, u32 v);
REC_API u32 gte_read_ctrl(u32 reg);
REC_API void gte_write_ctrl(u32 reg, u32 v);
REC_API void gte_command(u32 op);

// ------------------------------------------------------------------ fine screen positions (PGXP)
// RTPS / RTPT round a vertex's place on the screen to whole pixels; gte.cpp also works out where it really is. That
// travels with the rounded word: every 32-bit word of RAM and the scratchpad may have a note (PgxpFine) saying where
// the screen position kept there really is, and a register remembers the address its value was loaded from. A store
// copies the note when the value is still the one noted, and drops the note otherwise. The notes are never read by
// the game: nothing emulated changes.
// value: the word noted; gen: the frame, 0 = none. A screen position: dx, dy what x and y lost, w the depth. Any other
// number the GTE made or takes (a model's place before the camera): dx what it lost, dy the same of its upper half
struct PgxpFine { u32 value, gen; float dx, dy, w; };
// FINE_GTE + 4n: the GTE's data register n, as an address; FINE_GTE + 128 + 4n: its control register n
constexpr u32 FINE_WORDS = (RAM_BYTES >> 2) + 1024, FINE_GTE = 0x1F800800;
REC_API extern PgxpFine* g_fine_page[FINE_WORDS >> 10];
REC_API extern u32 g_fine_src[32];
REC_API void fine_put(u32 slot, const PgxpFine& f);
static inline u32 fine_slot(u32 a) {
    const u32 p = a & 0x1FFFFFFF;
    if (p < RAM_BYTES) return p >> 2;
    if ((p & 0xFFFFF000) == 0x1F800000) return (RAM_BYTES >> 2) + ((p & 0xFFF) >> 2);
    return FINE_WORDS;
}
static inline const PgxpFine* fine_at(u32 a, u32 v) {
    const u32 s = fine_slot(a);
    if (s >= FINE_WORDS) return nullptr;
    const PgxpFine* pg = g_fine_page[s >> 10];
    return pg && pg[s & 1023].gen && pg[s & 1023].value == v ? pg + (s & 1023) : nullptr;
}
// The note of a screen position, whatever is in the bits of its word that the console's GPU does not read: the routine that draws
// a crate (ENG 8009B988) keeps there which sides of the picture a corner is beyond
constexpr u32 FINE_SCREEN_BITS = 0x07FF07FF; // y, x
static inline const PgxpFine* fine_screen_at(u32 a, u32 v) {
    const u32 s = fine_slot(a);
    if (s >= FINE_WORDS) return nullptr;
    const PgxpFine* pg = g_fine_page[s >> 10];
    return pg && pg[s & 1023].gen && !((pg[s & 1023].value ^ v) & FINE_SCREEN_BITS) ? pg + (s & 1023) : nullptr;
}
// the value v, which came from the address src, was stored at a
static inline void fine_copy(u32 a, u32 src, u32 v) {
    const u32 d = fine_slot(a);
    if (d >= FINE_WORDS) return;
    if (const PgxpFine* f = fine_screen_at(src, v)) { fine_put(d, *f); return; }
    if (PgxpFine* pg = g_fine_page[d >> 10]) pg[d & 1023].gen = 0;
}
REC_API void rt_hook_frustum_planes(CPU* c); // after ENG 800AAA14 (the recompiler's return hooks): widescreen side planes

// the language set for the European disc, from the recompiler's hooks (recomp/region_pal.inc: SYS): 0 English, 1 Italian, 2 Spanish,
// whatever a story's save says; -1: the save's, or else the game's language screen (platform_common.cpp)
REC_API int rt_language();

// ------------------------------------------------------------------ control flow
REC_API void rt_call(CPU* c, u32 addr);                 // indirect / cross-overlay call
REC_API void rt_jump(CPU* c, u32 target, u32 ra_entry); // indirect jump that left the function
REC_API void rt_bios(CPU* c, u32 vector);               // A0/B0/C0 kernel call (function number in t1)
REC_API void rt_syscall(CPU* c, u32 pc);
REC_API void rt_break(CPU* c, u32 pc);
REC_API void rt_invalid(CPU* c, u32 pc);

// ------------------------------------------------------------------ tables emitted by recomp
typedef void (*RecFn)(CPU*);
struct RecFunc {
    u32 addr;
    int img;
    RecFn fn;
    u32 sig0, sig1;
};
struct RecCheck { u32 a, w; };
struct RecImage {
    const char* name;
    u32 base, end;
    int nchk;
    RecCheck chk[8];
};
#ifdef TB_ENGINE
// the game's program without the recompiled code (build_mac.sh engine, build.sh engine): that code is a library next
// to it, made from the player's disc (tools/build_module.sh) and loaded at start (game_module.cpp)
extern const RecFunc* g_rec_funcs;
extern int g_rec_func_count;
extern const RecImage* g_rec_images;
extern int g_rec_image_count;
void module_load();
#else
extern const RecFunc g_rec_funcs[];
extern const int g_rec_func_count;
extern const RecImage g_rec_images[];
extern const int g_rec_image_count;
#endif
// what the library gives the program (recomp/module/module.cpp). abi: MODULE_ABI, raised when this header changes in a
// way that code recompiled before cannot follow; region: MODULE_REGION, which both must share
// 2: the code carries the notes on fine screen positions (fine_copy, g_fine_src); without them nothing is the 3D world's
const u32 MODULE_ABI = 2;
#define MODULE_REGION "region_pal.inc"
struct RecModule {
    u32 abi;
    const char* region;
    const RecFunc* funcs;
    const int* func_count;
    const RecImage* images;
    const int* image_count;
};

// The game this build was recompiled from (g_rec_images[0] is the boot executable): its file on the disc
// ("SCES_029.86") and its code ("SCES-02986": the save folder).
const char* game_exe();
const char* game_code();
