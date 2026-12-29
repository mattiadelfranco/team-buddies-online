// battle_sounds_test.cpp - test harness: the cases on which the routines of battle_sounds.cpp are compared with the game's own
// (routine_test.h). The sounds are those the battle loaded; who speaks is a unit of it.
#include "ai_test.h"
#include "game/battle/memory/game_records.h"
#include "game/recompiled/region.h"
#include "routine_test.h"

namespace {

const u32 BATTLE_END = ra(0x800C0468u);
const u32 SECONDS_NOW = ra(0x8004A65Cu), SAID_AT = ra(0x80047988u);
const u32 VERSUS = ra(0x8004D934u), VOICE_SET_OF = ra(0x8004880Cu);
constexpr u32 LOADED_MOST = 100;                     // sounds a battle can load

// Some place in the battle: that of one of its units
u32 any_position(RoutineCase& test) {
    const std::vector<u32> units = ai_test::units_in_battle();
    if (units.empty()) test.skip();
    return units.empty() ? 0 : test.pick(units) + unit::POSITION;
}

s32 any_loudness(RoutineCase& test) { return test.chance(30) ? 4095 : test.random_between(-100, 6000); }

void now_and_then_decided(RoutineCase& test) {
    if (test.chance(10)) test.set32(battle_end::state.at(BATTLE_END), battle_end::OVER);
}

void ask_for(RoutineCase& test, u32 number) {
    test.argument(0, number);
    test.argument(1, any_position(test));
    test.argument(2, (u32)any_loudness(test));
}

void sound_of_list(RoutineCase& test, u32 count) {
    ask_for(test, test.random(count));
    now_and_then_decided(test);
}
void battle_sound(RoutineCase& test) { sound_of_list(test, 42); }
void vehicle_sound(RoutineCase& test) { sound_of_list(test, 22); }
void menu_sound(RoutineCase& test) { sound_of_list(test, LOADED_MOST); }

void weapon_sound(RoutineCase& test) {
    constexpr u32 WEAPONS = 89, SOUNDS_OF_WEAPON = 5;
    sound_of_list(test, SOUNDS_OF_WEAPON);
    test.argument(3, test.random(WEAPONS));
}

// There each type of unit has its own voices; a battle of teams that players set up has loaded none, so it borrows some
void as_in_tutorial(RoutineCase& test) {
    constexpr u32 TYPES = 62, SETS_OF_VOICES = 10;
    test.set32(VERSUS, 0);
    for (u32 type = 0; type < TYPES; type++) test.set16(VOICE_SET_OF + 2 * type, test.random(SETS_OF_VOICES));
}

// The times the voices were last said are drawn round the pauses they have, so that both answers come
void voice(RoutineCase& test) {
    constexpr u32 LONGEST_PAUSE = 300;
    const std::vector<u32> units = ai_test::units_in_battle();
    if (units.empty()) return test.skip();
    sound_of_list(test, voice_of_set::COUNT);
    test.argument(3, test.pick(units));
    const u32 now = 1000 + test.random(1000);
    test.set16(SECONDS_NOW, now);
    for (u32 number = 0; number < LOADED_MOST; number++) test.set16(SAID_AT + 2 * number, now - test.random(LONGEST_PAUSE));
    if (test.chance(30)) as_in_tutorial(test);
}

void any_colour(RoutineCase& test) { test.argument(0, test.random(8)); }

void any_shot_type(RoutineCase& test) {
    const u32 type = PORT_RAM + 0xFE000;             // nothing is kept there
    test.set32(shot_type::seeks_aside.at(type), test.chance(20));
    test.set16(shot_type::temperature.at(type), (u32)test.pick({0, -1, 69, 70, 200, -300}));
    test.set32(shot_type::has_fuse.at(type), test.chance(30));
    test.set16(shot_type::reach.at(type), test.pick({0, 320, 321, 2000}));
    test.argument(0, type);
}

const RoutineTests tests(OURS_SOUNDS, {
    {"sound_of_battle", ra(0x800402E0u), ANSWERS, battle_sound},
    {"sound_of_vehicle", ra(0x800401ECu), ANSWERS, vehicle_sound},
    {"sound_of_weapon", ra(0x8004033Cu), ANSWERS, weapon_sound},
    {"sound_of_voice", ra(0x8003FEF4u), ANSWERS, voice},
    {"sound_of_menu", ra(0x80040278u), ANSWERS, menu_sound},
    {"sound_people", ra(0x8003EBF0u), ANSWERS, any_colour},
    {"sound_voice_of_shot", ra(0x8003F408u), ANSWERS, any_shot_type},
});

}  // namespace
