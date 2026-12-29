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
// What is above the game's 2 MB goes to the storage of a battle (battle_program.cpp). 16 MB is the most the console's DMA can reach: its addresses, and the GPU's linked lists, are 24 bits.
constexpr u32 RAM_BYTES = 0x01000000, RAM_MASK = RAM_BYTES - 1;
// The top 2 MB are the port's: the game's stack begins below them (battle_program.cpp), so neither it nor the storage reaches them.
constexpr u32 PORT_RAM = 0x80000000u + RAM_BYTES - 0x200000;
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

int rt_language();   // the one the game runs in: 0 English, 1 Italian, 2 Spanish (platform_common.cpp)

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
// 3: only the console's libraries are in it, and nothing in it asks which routines are ours
const u32 MODULE_ABI = 3;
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
