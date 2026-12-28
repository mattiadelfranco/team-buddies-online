// level_parts.h - shared by the files of the rules family that read what a level says (level_ways.cpp, timed_powerups.cpp ...).
#pragma once
#include "game/recompiled/region.h"
#include "game/battle/buddies/units.h"

// The parts of a level's file: how many records there are, then the records, one after the other. "Mission script" and
// "PLD sections" of the level editor's docs/FORMATS.md describe them
namespace level_part {
enum Part : u32 {
    PLACES = 0x4, LYING_TOYS = 0x8, PLACED_UNITS = 0x18, OUTLINES = 0x1C, TUNNELS = 0x28, TIMED_POWERUPS = 0x30, ROUNDS = 0x40
};
inline constexpr Field<u32> count{0};
inline constexpr u32 RECORDS = 4;
}
namespace lying_toy {                                // one of LYING_TOYS: a position, whose height does not count, then:
inline constexpr u32 SIZE = 8;
inline constexpr Field<s16> which{6};                // of the toys a level may name
}

const u32 ROUTINE_LEVEL_PART = ra(0x800ABD04u);      // (part) -> what the level says there; it stays in memory
inline u32 part_of_level(CPU* c, level_part::Part part) { return call_game(c, ROUTINE_LEVEL_PART, part); }

const u32 ROUTINE_TAKE_MEMORY = ra(0x8003D44Cu);     // (bytes, which end of it, a name) -> memory until the battle ends
inline u32 take_memory(CPU* c, u32 bytes, u32 name = 0) {
    c->r[6] = name;
    return call_game(c, ROUTINE_TAKE_MEMORY, bytes, 0);
}

const u32 ROUTINE_GROUND_HEIGHT = ra(0x800AB6B0u);   // (-> a place): the height of the ground there, up is negative
inline s32 ground_height(CPU* c, u32 place) { return (s32)call_game(c, ROUTINE_GROUND_HEIGHT, place); }
