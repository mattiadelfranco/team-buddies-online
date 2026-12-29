// species_new_test.cpp - test harness: the cases on which the routines of species_new.cpp are compared with the game's own
// (routine_test.h). A type is made only when its model and its moves are in the battle.
#include "game/battle/buddies/species_routines.h"
#include "game/recompiled/region.h"
#include "routine_test.h"
#include "game/battle/buddies/species.h"

namespace {

const u32 UNIT_TYPES = ra(0x80119B00u), TYPES = 62;  // -> the numbers of each type (unit_type), 0 not in this battle
const u32 MATCH_SETUP = ra(0x8004B394u);
const u32 LIST_OF_BUDDIES = ra(0x8010C230u), LIST_OF_PLACED = ra(0x8010E6DCu), LIST_OF_ANIMALS = ra(0x8010E6F4u);

bool is_buddy(u32 type) { return type <= 5 || type == 31 || type == 33 || (type >= 36 && type <= 43); }

void any_type(RoutineCase& test, bool (*is_wanted)(u32)) {
    std::vector<u32> types;
    for (u32 type = 0; type < TYPES; type++) {
        const u32 numbers = mem_read32(UNIT_TYPES + type * 4);
        if (numbers && unit_type::moves(numbers) && is_wanted(type)) types.push_back(type);
    }
    if (types.empty()) return test.skip();
    test.argument(0, test.pick(types));
}

void type_of_buddy(RoutineCase& test) {
    if (game_list::full(LIST_OF_BUDDIES)) return test.skip();
    any_type(test, is_buddy);
    test.set16(setup::battle_type.at(MATCH_SETUP), test.random(setup::BOMB_BALL + 1));
}

void type_that_is_placed(RoutineCase& test) {
    if (game_list::full(LIST_OF_PLACED) || game_list::full(LIST_OF_ANIMALS)) return test.skip();
    any_type(test, can_be_placed);
}

const RoutineTests tests("species", {
    {"new_buddy", ra(0x80070E48u), species::new_buddy, ANSWERS, type_of_buddy},
    {"new_placed_unit", ra(0x80071440u), species::new_placed_unit, ANSWERS, type_that_is_placed},
});

}  // namespace
