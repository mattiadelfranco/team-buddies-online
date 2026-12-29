// battle_items_test.cpp - test harness: the cases on which battle_items.cpp and the hidden toys of battle_toy_out.cpp are
// compared with the game's own routines (routine_test.h). Seldom does much lie on the ground, so a case puts it there first.
#include "game/battle/items/item_routines.h"
#include "ai_test.h"
#include "routine_test.h"
#include "game/battle/teams/teams.h"

using ai_test::set;
using ai_test::units_in_battle;

namespace {

const u32 LIST = ra(0x800B5874u);
const u32 ALL_TOYS = ra(0x800BE820u);
const u32 TOYS_OF_PILES = ra(0x8011A328u);
const u32 LEVEL_FILE = ra(0x800C04F8u);              // -> where each part of the level begins, from the start of the file
const u32 GOALS = ra(0x80119AECu);                   // -> the memory for goals, whose last places no battle comes to
const u32 PUT = ra(0x800729E0u);
constexpr u32 BATTLE_TYPES_BY_GAME = 5, PILES = 18;

u32 spare_memory() {
    constexpr u32 PLACES = 60;
    return mem_read32(GOALS) + (mind_places() - PLACES) * goal::SIZE;
}

u32 toy_record(u32 row) { return mem_read32(ALL_TOYS) + row * toy::SIZE; }

u32 any_toy(RoutineCase& test) {
    if (test.chance(10)) return toy_record(toy::BELL);
    if (test.chance(50)) return toy_record(toy::FIRST_POWERUP + test.random(test.chance(50) ? 2 : 20));
    return mem_read32(TOYS_OF_PILES + 4 * test.random(PILES));
}

void any_battle(RoutineCase& test) {
    set(test, setup::battle_type, MATCH_SETUP, test.random(BATTLE_TYPES_BY_GAME));
    set(test, setup::players, MATCH_SETUP, test.random(2));
}

u32 any_unit(RoutineCase& test) {
    const std::vector<u32> buddies = units_in_battle();
    if (buddies.empty()) test.skip();
    return buddies.empty() ? 0 : test.pick(buddies);
}

const u16 STEPS_OF_NOTE[] = {0, 1, 2, 3, 24, 25, 26, 49, 50, 51, 74, 75, 76, 100, 101, 102, 350, 351, 400, item::FOR_EVER};

void any_state(RoutineCase& test, u32 one) {
    set(test, item::steps_left, one, STEPS_OF_NOTE[test.random((u32)std::size(STEPS_OF_NOTE))]);
    if (test.chance(80)) set(test, item::flags, one, test.random(32));
    if (test.chance(60)) set(test, item::state, one, (item::state(one) & ~(item::IN_AIR | item::LANDED)) | (test.random(2) * item::IN_AIR) | (test.random(2) * item::LANDED));
    if (test.chance(60)) set(test, item::speed_y, one, test.chance(40) ? 0 : (u32)test.random_between(-6000, 6000));
    if (test.chance(50)) set(test, item::push, one, test.random(60));
    if (test.chance(50)) set(test, item::y, one, (u32)(item::y(one) - (s32)test.random(300)));
}

std::vector<u32> items_that_lie() {
    std::vector<u32> items;
    for (u32 number = game_list::first(LIST); number != game_list::END; number = game_list::next(LIST, number))
        items.push_back(items_at() + number * item::SIZE);
    return items;
}

// Up to four more than there are, each by a unit or somewhere else
std::vector<u32> some_items(RoutineCase& test) {
    const u32 place = spare_memory();
    for (u32 i = 0, more = 1 + test.random(4); i < more; i++) {
        const u32 beside = any_unit(test), a_toy = any_toy(test);
        if (!beside || !a_toy || toy::kind(a_toy) == toy::VEHICLE || toy::kind(a_toy) == toy::BUDDY) continue;
        const u32 was[] = {position::first_half(place), position::second_half(place)};
        for (const Field<s16>& number : {position::x, position::y, position::z})
            number.set(place, (s16)(number(beside + thing::POSITION) + test.random_between(-1500, 1500)));
        happens_first(test, items::put, {a_toy, 0, place});
        position::first_half.set(place, was[0]);
        position::second_half.set(place, was[1]);
    }
    const std::vector<u32> items = items_that_lie();
    for (const u32 one : items) any_state(test, one);
    if (items.empty()) test.skip();
    return items;
}

// ---------------------------------------------------------------- the cases
void toy_to_put(RoutineCase& test) {
    any_battle(test);
    const u32 who = any_unit(test);
    if (!who) return;
    const u32 a_toy = test.chance(5) ? 0 : any_toy(test);
    // the game's own routine cannot make a Buddy any more: it looks for the team where the port no longer keeps it (team_table.h)
    if (a_toy && toy::kind(a_toy) == toy::BUDDY) return test.skip();
    test.argument(0, a_toy);
    test.argument(1, test.chance(40) ? 0 : who);
    test.argument(2, who + thing::POSITION);
    if (test.chance(10)) set(test, game_list::used, LIST, items_most());
}

void items_to_step(RoutineCase& test) { some_items(test); }

void item_to_end(RoutineCase& test) {
    const std::vector<u32> items = some_items(test);
    if (items.empty()) return;
    test.argument(0, test.pick(items));
    test.argument(1, test.random(4));
}

void place_to_look_from(RoutineCase& test) {
    const std::vector<u32> items = some_items(test);
    const u32 who = any_unit(test);
    if (items.empty() || !who) return;
    test.argument(0, spare_memory());
    test.argument(1, who + thing::POSITION);
    test.argument(2, test.chance(50) ? 0 : test.random(1000000));
    test.argument(3, test.chance(50) ? 0 : test.random(9000000));
}

void sorts_to_look_for(RoutineCase& test) {
    const std::vector<u32> items = some_items(test);
    const u32 who = any_unit(test);
    if (items.empty() || !who) return;
    if (test.chance(50)) test.set32(toy::number.at(item::type(test.pick(items))), toy::FIRST_POWERUP + test.random(3));
    test.argument(0, who + thing::POSITION);
    test.argument(1, test.random(16));
}

void crate_to_open(RoutineCase& test) {
    constexpr u32 FULL_LOAD = 500, MOST_TOYS = 6;
    const u32 who = any_unit(test);
    if (!who) return;
    const s32 life = test.pick({100, 300, 40, 7});
    set(test, unit::life, who, (u32)life);
    set(test, unit::hurt, who, test.random((u32)life + 1));
    set(test, unit::ammo, who, test.random(FULL_LOAD + 1));
    if (test.chance(30)) set(test, unit::in_hand, who, 0);
    test.argument(0, test.chance(10) ? 0 : who);
    test.argument(1, who + thing::POSITION);
    test.argument(2, test.random(MOST_TOYS));
}

void level_with_toys(RoutineCase& test) {
    constexpr u32 MOST_TOYS = 8, KINDS = 10, RECORD = 8;
    any_battle(test);
    const u32 who = any_unit(test), file = mem_read32(LEVEL_FILE), part = spare_memory(), count = test.random(MOST_TOYS);
    if (!who) return;
    test.set32(file + RECORD, part - file);
    test.set32(part, count);
    const u32 some_toy = mem_read32(TOYS_OF_PILES + 4 * test.random(PILES));
    if (some_toy && toy::kind(some_toy) != toy::VEHICLE) test.set32(toy::kind.at(some_toy), test.pick({toy::BUDDY, toy::POWERUP}));
    for (u32 i = 0; i < count; i++) {
        const u32 record = part + 4 + i * RECORD;
        for (const Field<s16>& number : {position::x, position::y, position::z})
            test.set16(number.at(record), (u32)(number(who + thing::POSITION) + test.random_between(-1500, 1500)));
        test.set16(position::half_6.at(record), test.random(KINDS));
    }
}

void nothing_to_draw(RoutineCase&) {}

const RoutineTests item_tests("battle", {
    {"items_lay_down_the_levels", ra(0x80071650u), items::lay_down_the_levels, NO_ANSWER, level_with_toys},
    {"items_lay_out_list", ra(0x800729B0u), items::lay_out_list, ANSWERS, nothing_to_draw},
    {"items_put", PUT, items::put, ANSWERS, toy_to_put},
    {"items_step_all", ra(0x80072AC4u), items::step_all, NO_ANSWER, items_to_step},
    {"items_nearest_between", ra(0x80072C18u), items::nearest_between, ANSWERS, place_to_look_from},
    {"items_nearest_of_sorts", ra(0x80072D5Cu), items::nearest_of_sorts, ANSWERS, sorts_to_look_for},
    {"items_hidden_toys", ra(0x800731E8u), battle_hidden_toys_out, NO_ANSWER, crate_to_open},
    {"items_prepare", ra(0x80073498u), items::prepare, NO_ANSWER, nothing_to_draw},
    {"items_end", ra(0x800735E4u), items::end, NO_ANSWER, item_to_end},
    {"items_tell_kind", ra(0x80073548u), items::tell_kind, ANSWERS, item_to_end},
    {"items_tell_sort", ra(0x80073550u), items::tell_sort, ANSWERS, item_to_end},
    {"items_tell_warmth_kept", ra(0x80073FDCu), items::tell_warmth_kept, ANSWERS, item_to_end},
    {"items_hit", ra(0x80073BDCu), items::hit, NO_ANSWER, item_to_end},
});

}  // namespace
