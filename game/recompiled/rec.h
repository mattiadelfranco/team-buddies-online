// rec.h - the memory of a battle, laid out as the console's was, and what reads and writes it.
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

struct CPU { u32 r[32]; };   // the arguments and the answer of a routine as the game called it (game/tests), and the stack (stack_room.h)

extern CPU g_cpu;

// ------------------------------------------------------------------ memory
// Main RAM: 16 MB, eight times the PlayStation's 2 MB, for custom levels (maps/*.tbmap) bigger than the game's own.
// What is above the game's 2 MB goes to the storage of a battle (battle_program.cpp). 16 MB is the most a list of drawing commands can reach: its addresses are 24 bits.
constexpr u32 RAM_BYTES = 0x01000000, RAM_MASK = RAM_BYTES - 1;
// The top 2 MB are the port's: the game's stack begins below them (battle_program.cpp), so neither it nor the storage reaches them.
constexpr u32 PORT_RAM = 0x80000000u + RAM_BYTES - 0x200000;
extern u8* g_ram;
extern u8 g_scratch[1024]; // data cache used as scratchpad

u8 io_read8(u32 a);
u16 io_read16(u32 a);
u32 io_read32(u32 a);
void io_write8(u32 a, u8 v);
void io_write16(u32 a, u16 v);
void io_write32(u32 a, u32 v);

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
extern u32 g_watch_lo, g_watch_len;
void watch_hit(u32 a, u32 v, int size);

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

// stack_room.h: a routine has just taken its place on the stack. While the game draws, its stack is in the console's fast memory,
// 1 KB with nothing below it, and the C library's sprintf takes a place that begins before that memory does (the seconds over a
// lit ball in Bomb Ball). It only uses the upper part of it, so that is all there is to clear
static inline void clear_frame(CPU* c, u32 bytes) {
    constexpr u32 FAST_MEMORY = 0x1F800000;
    const u32 begins = c->r[29], ends = begins + bytes;
    const bool begins_before_it = begins < FAST_MEMORY && ends > FAST_MEMORY;
    for (u32 at = begins_before_it ? FAST_MEMORY : begins; at < ends; at += 4) mem_write32(at, 0);
}

int rt_language();   // the one the game runs in: 0 English, 1 Italian, 2 Spanish (platform_common.cpp)
