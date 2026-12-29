// mem.cpp - the memory of the game, as its own code addresses it.
#include "psx.h"
#include "game/battle/memory/machine_memory.h"
#include "game/online/snapshot.h"
#include <cstdlib>

u8* g_ram;
u8 g_scratch[1024];

void mem_init() {
    g_ram = (u8*)calloc(1, RAM_BYTES);
    mem_reset();
}

// power-on state (also the soft reset that starts an online session)
void mem_reset() {
    memset(g_ram, 0, RAM_BYTES);
    memset(g_scratch, 0, sizeof g_scratch);
}

// ---------------------------------------------------------------- outside of the memory
// Nothing is there: the console had its chips and its own program at such addresses
u8 io_read8(u32 a) { log_once("r8", "read8 from unmapped %08X\n", a); return 0; }
u16 io_read16(u32 a) { log_once("r16", "read16 from unmapped %08X\n", a); return 0; }
u32 io_read32(u32 a) { log_once("r32", "read32 from unmapped %08X\n", a); return 0; }
void io_write8(u32 a, u8 v) { log_once("w8", "write8 to unmapped %08X = %02X\n", a, v); }
void io_write16(u32 a, u16 v) { log_once("w16", "write16 to unmapped %08X = %04X\n", a, v); }
void io_write32(u32 a, u32 v) { log_once("w32", "write32 to unmapped %08X = %08X\n", a, v); }

// snapshot.h: main RAM whole and the scratchpad; for the rules alone, the battle's part of RAM
// and the scratchpad
void mem_snap(Snap& s) {
    s.section("MEM ");
    if (s.what == SNAP_RULES) {
        for (const MemoryPart& part : battle_memory()) s.raw(g_ram + part.from, part.bytes);
        s.value(g_scratch);
        return;
    }
    s.raw(g_ram, RAM_BYTES);
    s.value(g_scratch);
}
