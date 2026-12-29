// level_parts.h - shared by the files of the rules family that read what a level says (level_ways.cpp, timed_powerups.cpp ...).
#pragma once
#include "game/recompiled/game_call.h"
#include "game/recompiled/region.h"
#include "game/battle/buddies/units.h"
#include "ground.h"
#include "level_routines.h"
#include "ground.h"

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

// What the level says there; it stays in memory. Its file begins with how far each part is into it
inline u32 part_of_level(u32 part) {
    const u32 file = mem_read32(ra(0x800BE004u));
    return file + mem_read32(file + part);
}
inline u32 part_of_level(CPU*, level_part::Part part) { return part_of_level(part); }   // as the other families' files still ask for it

// The height of the ground there, up is negative. New code asks terrain::height_at
inline s32 ground_height(CPU*, u32 place) { return terrain::height_at(position::x(place), position::z(place)); }
