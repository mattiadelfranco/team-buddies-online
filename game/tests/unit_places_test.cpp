// unit_places_test.cpp - test harness: the cases on which unit_places.cpp and unit_types_ready.cpp are compared with the
// game's own routines (routine_test.h). The game's own of unit_types_make and unit_types_choose_models have branches for the
// story that ours do not have: whole battles prove those two.
#include "game/battle/buddies/unit_routines.h"
#include "game/battle/memory/places_routines.h"
#include "ai_test.h"
#include "routine_test.h"
#include "game/battle/memory/unit_places.h"

using ai_test::set;
using ai_test::units_in_battle;

namespace {

// So many of the places are in use, any of them in any order; the units there are whatever an earlier one left
std::vector<u32> put_in_use(RoutineCase& test, const UnitPlaces& units, u32 how_many) {
    std::vector<u32> free, used;
    for (u32 place = 0; place < units.count; place++) free.push_back(place);
    for (; how_many && !free.empty(); how_many--) {
        const u32 i = test.random((u32)free.size());
        used.push_back(free[i]);
        free.erase(free.begin() + i);
    }
    const auto end_after = [&](u32 i) { return i < used.size() ? used[i] : game_list::END; };
    set(test, game_list::used, units.list, (u32)used.size());
    set(test, game_list::first, units.list, end_after(0));
    for (u32 i = 0; i < used.size(); i++) {
        test.set16(game_list::next_row(units.list) + 2 * used[i], end_after(i + 1));
        test.set16(game_list::previous_row(units.list) + 2 * used[i], i ? used[i - 1] : game_list::END);
    }
    for (u32 i = 0; i < free.size(); i++) test.set16(game_list::free_row(units.list) + 2 * (used.size() + i), free[i]);
    std::vector<u32> records;
    for (u32 place : used) records.push_back(units.at(place));
    return records;
}

template <UnitPlaces (*units)()> void any_in_use(RoutineCase& test) {
    const std::vector<u32> used = put_in_use(test, units(), test.random(units().count + 1));
    if (used.empty() || test.chance(20)) return test.argument(0, 0);
    const u32 one = test.pick(used);
    set(test, unit::list_place, one, (one - units().first) / units().size);
    test.argument(0, one);
}

template <UnitPlaces (*units)()> void one_place_free_at_least(RoutineCase& test) {
    put_in_use(test, units(), test.random(units().count));
}

// Of those that wait to come back something is noted, and it must still be there after another joins them
void a_place_to_wait(RoutineCase& test) {
    constexpr u32 TYPES = 62;
    const UnitPlaces waiting = return_places();
    for (u32 one : put_in_use(test, waiting, test.random(waiting.count))) {
        set(test, unit_return::type, one, 1 + test.random(TYPES - 1));
        set(test, unit_return::when, one, test.random(1000));
        set(test, unit_return::team, one, test.random(TEAM_PLACES));
    }
}

// Its type may come back after some time, and there is a place to wait for that
template <UnitPlaces (*units)()> void one_that_is_gone(RoutineCase& test) {
    any_in_use<units>(test);
    const u32 one = g_cpu.r[4];
    if (!one) return test.skip();
    a_place_to_wait(test);
    const std::vector<u32> buddies = units_in_battle();
    if (buddies.empty()) return test.skip();
    const u32 like = test.pick(buddies), type = unit::type(like);
    set(test, unit::type, one, type);
    set(test, unit::team, one, unit::team(like));
    test.set32(one + unit::PLACED_AT, test.random(1u << 31));
    test.set32(one + unit::PLACED_AT + 4, test.random(1u << 31));
    set(test, unit_type::comes_back_after, type, test.pick({0u, 250u, 9000u, (u32)unit_type::NEVER_BACK}));
}

void one_that_came_back(RoutineCase& test) {
    const std::vector<u32> waiting = put_in_use(test, return_places(), 1 + test.random(return_places().count));
    const u32 one = test.pick(waiting);
    set(test, unit_return::place, one, (one - return_places().first) / unit_return::SIZE);
    test.argument(0, one);
}

void four_edges(RoutineCase& test) {
    for (u32 i = 0; i < 4; i++) test.argument(i, test.random(65536));
}

void place_among_buddies(RoutineCase& test) {
    const std::vector<u32> buddies = units_in_battle();
    if (buddies.empty()) return test.skip();
    const u32 PLACE = PORT_RAM + 0xFE000, ANSWER = PLACE + position::SIZE;   // nothing is kept there
    test.set32(PLACE, test.random(1u << 31));
    test.set32(PLACE + 4, test.random(1u << 31));
    for (const u32 one : buddies) {
        if (test.chance(30)) set(test, unit::state_flags, one, test.pick({0u, 1u, 2u, 3u, 0x80u}));
        if (test.chance(30)) set(test, thing::x, one, test.random(65536));
        if (test.chance(10)) set(test, unit_type::number, unit::type(one), unit_type::BUDDY_GHOST);
    }
    test.argument(0, test.chance(50) ? PLACE : test.pick(buddies) + thing::POSITION);
    test.argument(1, test.pick({0u, 0u, 1u, 2u, 0x81u}));
    test.argument(2, test.chance(50) ? test.pick(buddies) : 0);
    test.argument(3, test.chance(70) ? ANSWER : 0);
}

void type_to_measure(RoutineCase& test) {
    const std::vector<u32> buddies = units_in_battle();
    if (buddies.empty()) return test.skip();
    const u32 one = test.pick(buddies), its_body = one + unit::BODY;
    test.argument(0, unit::type(one));
    test.argument(1, one);
    set(test, unit_type::body_shape, unit::type(one), test.chance(80) ? body::NONE : body::PILLAR);
    set(test, body::shape, its_body, test.pick({body::BALL, body::PILLAR, body::PILLAR, body::LINE, body::BOX, body::BOX, body::NONE}));
    for (u32 side = 0; side < 4; side++) test.set16(body::box_sides.at(its_body, 0) + 2 * side, test.random(4000));
    test.set16(its_body + body::OFFSET + position::y.offset, test.random(65536));
}

void no_argument(RoutineCase&) {}

const RoutineTests tests("units", {
    {"units_begin_lists", ra(0x800E3400u), units_begin_lists, ANSWERS, no_argument},
    {"units_set_edges", ra(0x800E3EC0u), units_set_edges, NO_ANSWER, four_edges},
    {"units_place_for_buddy", ra(0x800E3650u), units_place_for_buddy, ANSWERS, one_place_free_at_least<buddy_places>},
    {"units_place_for_animal", ra(0x800E36A4u), units_place_for_animal, ANSWERS, one_place_free_at_least<animal_unit_places>},
    {"units_place_for_placed", ra(0x800E36E8u), units_place_for_placed, ANSWERS, one_place_free_at_least<placed_unit_places>},
    {"units_place_for_return", ra(0x800E3734u), units_place_for_return, ANSWERS, a_place_to_wait},
    {"units_buddy_is_gone", ra(0x800E3770u), units_buddy_is_gone, NO_ANSWER, one_that_is_gone<buddy_places>},
    {"units_animal_is_gone", ra(0x800E3798u), units_animal_is_gone, NO_ANSWER, one_that_is_gone<animal_unit_places>},
    {"units_placed_is_gone", ra(0x800E382Cu), units_placed_is_gone, NO_ANSWER, one_that_is_gone<placed_unit_places>},
    {"units_return_is_over", ra(0x800E38C0u), units_return_is_over, NO_ANSWER, one_that_came_back},
    {"units_first_buddy", ra(0x800E38E8u), units_first, ANSWERS, any_in_use<buddy_places>},
    {"units_first_animal", ra(0x800E392Cu), units_first_animal, ANSWERS, any_in_use<animal_unit_places>},
    {"units_first_placed", ra(0x800E3960u), units_first_placed, ANSWERS, any_in_use<placed_unit_places>},
    {"units_next_buddy", ra(0x800E3D7Cu), units_next, ANSWERS, any_in_use<buddy_places>},
    {"units_next_animal", ra(0x800E3DF0u), units_next_animal, ANSWERS, any_in_use<animal_unit_places>},
    {"units_next_placed", ra(0x800E3E54u), units_next_placed, ANSWERS, any_in_use<placed_unit_places>},
    {"units_nearest_buddy", ra(0x800E4060u), units_nearest_buddy, ANSWERS, place_among_buddies},
    {"unit_type_measure", ra(0x800E32D8u), unit_type_measure, NO_ANSWER, type_to_measure},
});

}  // namespace
