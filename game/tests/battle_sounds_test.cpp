// battle_sounds_test.cpp - test harness: the cases on which two routines of battle_sounds.cpp are compared with the game's own
// (routine_test.h). Which sounds are played, and how long, is the port's own.
#include "game/battle/sounds/sound_routines.h"
#include "game/battle/memory/game_records.h"
#include "game/recompiled/region.h"
#include "routine_test.h"

namespace {

void any_colour(RoutineCase& test) { test.argument(0, test.random(8)); }

void any_shot_type(RoutineCase& test) {
    const u32 type = PORT_RAM + 0xFE000;             // nothing is kept there
    test.set32(shot_type::seeks_aside.at(type), test.chance(20));
    test.set16(shot_type::temperature.at(type), (u32)test.pick({0, -1, 69, 70, 200, -300}));
    test.set32(shot_type::has_fuse.at(type), test.chance(30));
    test.set16(shot_type::reach.at(type), test.pick({0, 320, 321, 2000}));
    test.argument(0, type);
}

const RoutineTests tests("sounds", {
    {"sound_people", ra(0x8003EBF0u), sound_people, ANSWERS, any_colour},
    {"sound_voice_of_shot", ra(0x8003F408u), sound_voice_of_shot, ANSWERS, any_shot_type},
});

}  // namespace
