// ai_orders_test.cpp - test harness: the cases on which the routines of ai_carry.cpp, ai_build.cpp and ai_step.cpp are
// compared with the game's own (routine_test.h).
#include "ai_test.h"

namespace {
using namespace ai_test;

constexpr s32 AT_HAND = 150, NEAR = 700, A_FEW_SQUARES = 3000;
constexpr u32 SQUARES_OF_PAD = 9, NO_SQUARE = ~0u;

// The numbers of the orders each does something of its own for, and one or two more
const std::vector<u32> k_carry = {45, 46, 47, 48, 49, 50, 51, 55, 56, 58, 60, 78, 627, 636, 57, 700};
const std::vector<u32> k_build = {71, 72, 73, 74, 82, 83, 89, 396, 397, 398, 414, 414, 414, 90};
const std::vector<u32> k_crate = {55, 55, 56, 77, 79, 170, 401, 401, 455, 631, 90, 40};
const std::vector<u32> k_step = {41, 41, 49, 50, 51, 53, 71, 72, 199, 200, 201, 202, 203, 204, 205, 216, 220, 220, 52, 230};

s16 random_direction(RoutineCase& test) { return (s16)test.random_between(-4096, 4096); }

void put_near(RoutineCase& test, u32 place, u32 other, s32 around) {
    set(test, position::x, place, (u32)(position::x(other) + test.random_between(-around, around)));
    set(test, position::y, place, (u32)(position::y(other) + test.random_between(-around, around)));
    set(test, position::z, place, (u32)(position::z(other) + test.random_between(-around, around)));
}

// Anywhere on a map of the usual size, in its walls too, or just off it
void put_anywhere(RoutineCase& test, u32 place) {
    const s32 A_LITTLE_OFF_THE_MAP = 16500;
    set(test, position::x, place, (u32)test.random_between(-A_LITTLE_OFF_THE_MAP, A_LITTLE_OFF_THE_MAP));
    set(test, position::z, place, (u32)test.random_between(-A_LITTLE_OFF_THE_MAP, A_LITTLE_OFF_THE_MAP));
}

// In a corner of a map of the usual size, a little inside it or a little off it
void put_in_corner(RoutineCase& test, u32 place) {
    const s32 EDGE = 16384, AROUND = 200;
    set(test, position::x, place, (u32)(test.pick({-EDGE, EDGE - AROUND}) + test.random_between(-AROUND, AROUND)));
    set(test, position::z, place, (u32)(test.pick({-EDGE, EDGE - AROUND}) + test.random_between(-AROUND, AROUND)));
}

void now_and_then_flip(RoutineCase& test, const Field<u32>& field, u32 record, std::initializer_list<u32> bits) {
    u32 value = field(record);
    for (const u32 bit : bits)
        if (test.chance(20)) value ^= bit;
    set(test, field, record, value);
}

// How the unit moves, and what it has and is near
void any_unit(RoutineCase& test, u32 of_mind) {
    const u32 buddy = mind::unit(of_mind);
    const std::vector<u32> units = units_in_battle(), vehicles = vehicles_in_battle(), crates = crates_in_battle();
    const u32 its_vehicle = one_or_none(test, vehicles);
    set(test, unit::vehicle, buddy, test.chance(30) ? its_vehicle : 0);
    set(test, unit::carries, buddy, test.chance(30) ? one_or_none(test, crates) : 0);
    set(test, unit::grabbed, buddy, test.chance(20) ? one_or_none(test, units) : 0);
    set(test, unit::stands_on, buddy, test.chance(20) ? one_or_none(test, crates) : 0);
    set(test, unit::speed_x, buddy, (u32)test.random_between(-A_FEW_SQUARES, A_FEW_SQUARES));
    set(test, unit::speed_y, buddy, (u32)test.random_between(-A_FEW_SQUARES, A_FEW_SQUARES));
    set(test, unit::speed_z, buddy, (u32)test.random_between(-A_FEW_SQUARES, A_FEW_SQUARES));
    set(test, unit::pace, buddy, (u32)test.random_between(-20, 200));
    set(test, unit::walk_x, buddy, (u32)test.pick({-127, 0, 127}));
    set(test, unit::walk_z, buddy, (u32)test.pick({-127, 0, 127}));
    set(test, unit::ground, buddy, test.random(9));
    if (test.chance(50)) put_near(test, buddy + unit::LAST_PLACE, buddy + unit::POSITION, 60);
    now_and_then_flip(test, unit::body_flags, buddy, {unit::IN_AIR, unit::JUMPED});
    now_and_then_flip(test, unit::effect_flags, buddy, {unit::IN_AREA, unit::TELEPORTS});
    if (test.chance(5)) set(test, unit::effect_flags, buddy, unit::effect_flags(buddy) | unit::JUST_SENT);
    if (its_vehicle) set(test, vehicle::crates, its_vehicle, test.random(3));
}

// Everything the orders may be about, each now and then not there; the game's memory has it only when the case runs
struct Aims {
    u32 enemy, friend_unit, crate;
    bool all_there() const { return enemy && friend_unit && crate; }
};
Aims any_aims(RoutineCase& test, u32 of_mind) {
    const std::vector<u32> units = units_in_battle(), vehicles = vehicles_in_battle(), crates = crates_in_battle();
    const Aims aims = {one_or_none(test, units), one_or_none(test, units), one_or_none(test, crates)};
    set(test, mind::enemy, of_mind, aims.enemy);
    set(test, mind::friend_unit, of_mind, aims.friend_unit);
    set(test, mind::vehicle, of_mind, one_or_none(test, vehicles));
    set(test, mind::crate, of_mind, aims.crate);
    set(test, mind::other_crate, of_mind, one_or_none(test, crates));
    set(test, mind::pad_square, of_mind, test.chance(20) ? NO_SQUARE : test.random(SQUARES_OF_PAD));
    set(test, mind::pad_place, of_mind, test.random(pad::SQUARES));
    return aims;
}

// The ground there is a wall, two cells of a quarter square of it, on a map of the usual size
void put_wall_at(RoutineCase& test, u32 place) {
    const u32 KINDS_OF_GROUND = ra(0x800BB3F8u), CELLS_IN_ROW = 128, CELL_SHIFT = 8, TWO_CELLS = ~1u;
    const s32 HALF_MAP = 16384;
    const u32 along_x = (u32)(position::x(place) + HALF_MAP) >> CELL_SHIFT, along_z = (u32)(position::z(place) + HALF_MAP) >> CELL_SHIFT;
    if (along_x >= CELLS_IN_ROW || along_z >= CELLS_IN_ROW) return;
    const u32 cell = mem_read32(KINDS_OF_GROUND) + along_z * CELLS_IN_ROW + along_x;
    test.set16(cell & TWO_CELLS, ai::GROUND_IS_A_WALL << 8 | ai::GROUND_IS_A_WALL);
}

void any_crate_state(RoutineCase& test, u32 what) {
    const u32 PADS = 4;
    now_and_then_flip(test, crate::state, what, {crate::CARRIED, crate::IN_VEHICLE});
    now_and_then_flip(test, crate::flags, what, {crate::BLUE, crate::BLACK, crate::PARACHUTE});
    if (test.chance(80)) set(test, crate::sides, what, crate::SINGLE);
    set(test, crate::on_pad, what, test.chance(80) ? crate::NO_PAD : test.random(PADS));
    if (test.chance(10)) put_anywhere(test, what + crate::POSITION);
    else if (test.chance(10)) put_wall_at(test, what + crate::POSITION);
}

void any_crates(RoutineCase& test) {
    for (const u32 what : crates_in_battle()) any_crate_state(test, what);
}

void set_number(RoutineCase& test, u32 one, const std::vector<u32>& numbers) {
    if (!goal::order_row(one)) return test.skip();
    set(test, order_row::number, goal::order_row(one), test.pick(numbers));
}

// ------------------------------------------------------------------ what it has in its hands
void prepare_to_carry(RoutineCase& test, bool at_work) {
    const u32 one = any_goal(test);
    if (test.skipped()) return;
    const u32 of_mind = goal::mind(one), buddy = mind::unit(of_mind);
    any_unit(test, of_mind);
    const u32 its_crate = any_aims(test, of_mind).crate;
    any_place(test, one, NEAR);
    set_number(test, one, k_carry);
    if (!its_crate && at_work) test.skip();
    if (!its_crate) return;
    any_crate_state(test, its_crate);
    if (test.chance(50)) put_near(test, buddy + unit::POSITION, its_crate + crate::POSITION, test.pick({AT_HAND, NEAR}));
}

void goal_to_carry(RoutineCase& test) { prepare_to_carry(test, false); }

// ... that begins or is at work: what is_possible makes sure of is there
void goal_to_carry_at_work(RoutineCase& test) { prepare_to_carry(test, true); }

void goal_order_and_mind(RoutineCase& test) {
    const u32 one = any_goal(test);
    if (test.skipped()) return;
    const u32 its_order = goal::order(one);
    set_number(test, one, k_carry);
    test.argument(1, its_order);
    test.argument(2, goal::mind(one));
}

void goal_and_how(RoutineCase& test) {
    any_goal(test);
    test.argument(1, test.random(4));
}

// ------------------------------------------------------------------ what to build, which crate
void goal_to_build(RoutineCase& test) {
    const u32 one = any_goal(test);
    if (test.skipped()) return;
    const u32 ITEMS = 15, ANYTHING = ~0u;
    const u32 of_team = unit::team(mind::unit(goal::mind(one)));
    set(test, team::build_item, of_team, test.chance(10) ? ANYTHING : test.random(ITEMS));
    set(test, team::free_build, of_team, test.random(2));
    set_number(test, one, k_build);
}

void prepare_to_choose(RoutineCase& test, bool at_work) {
    const u32 one = any_goal(test);
    if (test.skipped()) return;
    const u32 of_mind = goal::mind(one);
    if (!any_aims(test, of_mind).enemy && at_work) return test.skip();
    any_crates(test);
    if (test.chance(85)) set(test, unit::carries, mind::unit(of_mind), 0);
    for (const u32 buddy : units_in_battle())
        if (test.chance(50)) set(test, unit::goal_crate, buddy, one_or_none(test, crates_in_battle()));
    set_number(test, one, k_crate);
}

void goal_to_choose_a_crate(RoutineCase& test) { prepare_to_choose(test, false); }
void goal_that_chooses_a_crate(RoutineCase& test) { prepare_to_choose(test, true); }

void a_goal(RoutineCase& test) { any_goal(test); }

// ------------------------------------------------------------------ walking
// The mind's path leads near its unit or something else, or is the direction some sorts take it for
void any_path(RoutineCase& test, u32 of_goal) {
    const u32 of_mind = goal::mind(of_goal), buddy = mind::unit(of_mind);
    const s32 top = mind::path_top(of_mind) > 0 ? mind::path_top(of_mind) : 0;
    const u32 next = of_mind + mind::PATH + position::SIZE * (u32)top;
    const u32 touched = unit::touched(buddy);
    if (test.chance(40)) {
        set(test, position::x, next, (u32)random_direction(test));
        set(test, position::y, next, 0);
        set(test, position::z, next, (u32)random_direction(test));
        set(test, position::half_6, next, test.random(4096));
    } else {
        const u32 near = touched && test.chance(40) ? touched : test.chance(50) ? buddy : test.pick(things_in_battle());
        put_near(test, next, near + thing::POSITION, test.pick({AT_HAND, NEAR, A_FEW_SQUARES}));
        if (test.chance(10)) put_anywhere(test, next);
        else if (test.chance(10)) put_in_corner(test, next);
    }
}

// Of a drop zone only how far it reaches counts here: a crate's record will do for one
void any_zone(RoutineCase& test, u32 of_mind) {
    const u32 its_zone = one_or_none(test, crates_in_battle());
    set(test, mind::zone, of_mind, its_zone);
    if (its_zone) set(test, zone::reach, its_zone, test.random(A_FEW_SQUARES));
}

// The scenery of one part of the map, or of the next that has any
std::vector<u32> some_scenery(RoutineCase& test) {
    const u32 ALL_SECTORS = ra(0x800B2A00u), SECTORS = 64, SECTOR_BYTES = 108;   // of a map of the usual size
    std::vector<u32> things;
    for (u32 i = 0, from = test.random(SECTORS); i < SECTORS && things.empty(); i++)
        for (u32 one = sector::first(ALL_SECTORS + (from + i) % SECTORS * SECTOR_BYTES, KIND_SCENERY); one; one = thing::next_in_sector(one))
            things.push_back(one);
    return things;
}

// Beside something, against a tree or a house, at the end of the map, or anywhere
void put_unit_somewhere(RoutineCase& test, u32 buddy) {
    const u32 here = buddy + unit::POSITION;
    const std::vector<u32> scenery = some_scenery(test);
    switch (test.random(4)) {
    case 0: return put_near(test, here, test.pick(things_in_battle()) + thing::POSITION, AT_HAND);
    case 1: return scenery.empty() ? test.skip() : put_near(test, here, test.pick(scenery) + thing::POSITION, test.pick({AT_HAND, NEAR}));
    case 2: return put_in_corner(test, here);
    default: return put_anywhere(test, here);
    }
}

void prepare_to_walk(RoutineCase& test, bool at_work) {
    const u32 TOO_NEAR_TO_AIM = ra(0x8010E698u), LONGEST = 60;
    const u32 one = goal_behind_a_word(test);
    if (test.skipped()) return;
    const u32 of_mind = goal::mind(one), buddy = mind::unit(of_mind);
    if (!goal::order_row(one)) return test.skip();
    any_unit(test, of_mind);
    const Aims aims = any_aims(test, of_mind);
    if (at_work && !aims.all_there()) return test.skip();
    any_zone(test, of_mind);
    any_path(test, one);
    any_place(test, one, NEAR);
    set(test, order_row::sort, goal::order_row(one), test.pick(k_step));
    set(test, mind::stuck, of_mind, test.random(LONGEST));
    test.set32(TOO_NEAR_TO_AIM, test.random(2));
    if (aims.enemy && test.chance(40))
        put_near(test, buddy + unit::POSITION, aims.enemy + thing::POSITION, test.pick({AT_HAND, A_FEW_SQUARES}));
    if (test.chance(40)) put_unit_somewhere(test, buddy);
    if (test.chance(20)) set(test, unit::touched, buddy, test.chance(50) ? aims.crate : aims.enemy);
    std::vector<u32> friends = {buddy};
    for (const u32 who : units_in_battle())
        if (unit::team(who) == unit::team(buddy)) friends.push_back(who);
    const u32 a_friend = test.pick(friends);
    if (test.chance(30)) {
        const u32 its_point = a_friend + unit::MIND + mind::POINT, point = of_mind + mind::POINT;
        test.set32(its_point, position::first_half(point));
        test.set32(its_point + 4, position::second_half(point));
    }
    if (unit::in_hand(buddy)) any_distances_of_weapon(test, unit::in_hand(buddy));
    test.left_in_s3(test.pick({0u, 0x80000000u}));
}

void goal_to_walk(RoutineCase& test) { prepare_to_walk(test, false); }

// ... at work: what is_possible makes sure of is there
void goal_that_walks(RoutineCase& test) { prepare_to_walk(test, true); }

void goal_order_and_mind_to_walk(RoutineCase& test) {
    const u32 one = goal_behind_a_word(test);
    if (test.skipped() || !goal::order_row(one)) return test.skip();
    set(test, order_row::sort, goal::order_row(one), test.pick(k_step));
    test.argument(1, goal::order(one));
    test.argument(2, goal::mind(one));
}

void goal_to_walk_and_well(RoutineCase& test) {
    goal_to_walk(test);
    test.argument(1, test.random(2));
}

void goal_to_let_go(RoutineCase& test) {
    const u32 ALL_OF_IT = 2;
    goal_behind_a_word(test);
    test.argument(1, ALL_OF_IT | test.random(2));
}

// memory, that it is all of it, an order, a mind, a place
void memory_order_mind_and_place(RoutineCase& test) {
    const u32 IN_ONE_GO = 1, POINTER_BYTES = 4;
    const u32 one = goal_behind_a_word(test);
    if (test.skipped()) return;
    test.argument(0, one - POINTER_BYTES);
    test.argument(1, IN_ONE_GO);
    test.argument(2, goal::order(one));
    test.argument(3, goal::mind(one));
    test.argument(4, any_place(test, one, A_FEW_SQUARES));
}

const RoutineTests tests(OURS_AI, {
    {"carry_begin", ra(0x800D4A68u), NO_ANSWER, goal_order_and_mind},
    {"carry_begin_to_act", ra(0x800D4AFCu), ANSWERS, goal_to_carry_at_work},
    {"carry_act", ra(0x800D4E5Cu), ANSWERS, goal_to_carry_at_work},
    {"carry_is_done", ra(0x800D5134u), ANSWERS, goal_to_carry_at_work},
    {"carry_is_possible", ra(0x800D5408u), ANSWERS, goal_to_carry},
    {"carry_is_stuck", ra(0x800D5304u), ANSWERS, goal_to_carry_at_work},
    {"carry_get_free", ra(0x800D556Cu), ANSWERS, goal_to_carry_at_work},
    {"carry_destroy", ra(0x800D4A18u), NO_ANSWER, goal_and_how},
    {"build_destroy", ra(0x800D56FCu), NO_ANSWER, goal_and_how},
    {"build_act", ra(0x800D574Cu), ANSWERS, goal_to_build},
    {"crate_destroy", ra(0x800D58E4u), NO_ANSWER, goal_and_how},
    {"crate_begin_to_act", ra(0x800D5934u), ANSWERS, a_goal},
    {"crate_act", ra(0x800D5954u), ANSWERS, goal_that_chooses_a_crate},
    {"crate_is_done", ra(0x800D594Cu), ANSWERS, a_goal},
    {"crate_is_possible", ra(0x800D5B18u), ANSWERS, goal_to_choose_a_crate},
    {"step_begin", ra(0x800D6464u), NO_ANSWER, goal_order_and_mind_to_walk},
    {"step_make_to_place", ra(0x800D7750u), ANSWERS, memory_order_mind_and_place},
    {"step_destroy", ra(0x800D6158u), NO_ANSWER, goal_to_let_go},
    {"step_destroy_with_place", ra(0x800D7624u), NO_ANSWER, goal_to_let_go},
    {"step_begin_to_act", ra(0x800D64CCu), ANSWERS, goal_to_walk},
    {"step_act", ra(0x800D652Cu), ANSWERS, goal_that_walks},
    {"step_is_done", ra(0x800D6A44u), ANSWERS, goal_that_walks},
    {"step_is_possible", ra(0x800D6FF8u), ANSWERS, goal_to_walk},
    {"step_is_stuck", ra(0x800D6F00u), ANSWERS, goal_to_walk},
    {"step_finish", ra(0x800D7920u), ANSWERS, goal_to_walk_and_well},
});

}  // namespace
