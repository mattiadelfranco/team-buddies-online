// unit_life_test.cpp - test harness: the cases on which the routines of unit_orders.cpp, unit_route.cpp, unit_voice.cpp,
// unit_end.cpp and those of unit_birth.cpp and unit_harm.cpp that came with them are compared with the game's own
// (routine_test.h). units_test.cpp has the others of the family.
#include "game/battle/buddies/unit_routines.h"
#include "ai_test.h"
#include "game/battle/memory/unit_places.h"
#include "game/battle/buddies/units.h"

namespace {

using ai_test::set;

const u32 SPARE_MEMORY = PORT_RAM + 0xFE000;          // nothing is kept there
const u32 ROUNDS = ra(0x800BC130u);                   // the routes of the level's units
constexpr s32 MAP_HALF = 64 * 512 / 2;                // map units from the middle of the smallest map to its edge

u32 any_unit(RoutineCase& test) {
    const std::vector<u32> units = ai_test::units_in_battle();
    if (units.empty()) {
        test.skip();
        return 0;
    }
    const u32 buddy = test.pick(units);
    test.argument(0, buddy);
    return buddy;
}

u32 any_other(RoutineCase& test) { return test.pick(ai_test::units_in_battle()); }

void one_unit(RoutineCase& test) {
    if (const u32 buddy = any_unit(test)) set(test, unit::vehicle, buddy, test.chance(50) ? 0 : ai_test::one_or_none(test, ai_test::vehicles_in_battle()));
}

void unit_in_pain(RoutineCase& test) {
    const u32 buddy = any_unit(test);
    if (test.skipped()) return;
    set(test, unit::life, buddy, 100 + test.random(100));
    set(test, unit::hurt, buddy, 40 + test.random(160));
    set(test, unit::pain_steps, buddy, test.chance(50) ? 14 + test.random(4) : test.random(20));
    set(test, unit::hurt_shown, buddy, test.random(250));
    if (test.chance(10)) set(test, unit::state_flags, buddy, unit::state_flags(buddy) | unit::DYING);
    if (test.chance(10)) test.set32(ra(0x801197F8u), 1);
}

// ---------------------------------------------------------------- orders
void order_to(RoutineCase& test, u32 taker) {
    test.argument(2, test.chance(50) ? test.pick({157u, 159u, 161u, 163u, 178u, 567u, 616u}) : 100 + test.random(150));
    test.argument(3, test.random(1000));
    set(test, unit::control, taker, test.chance(20) ? unit::BY_PLAYER : unit::BY_COMPUTER);
    set(test, mind::attitude_given, taker + unit::MIND, test.chance(20) ? 6 : test.random(7));
}

void unit_that_orders(RoutineCase& test) {
    const u32 buddy = any_unit(test);
    if (test.skipped()) return;
    const u32 other = any_other(test);
    test.argument(1, other);
    if (test.chance(80)) set(test, unit::team, other, unit::team(buddy));
    order_to(test, other);
}

void unit_that_is_told(RoutineCase& test) {
    const u32 buddy = any_unit(test);
    if (test.skipped()) return;
    test.argument(1, any_other(test));
    order_to(test, buddy);
}

void unit_looked_at(RoutineCase& test) {
    const u32 buddy = any_unit(test);
    if (test.skipped()) return;
    const u32 other = any_other(test);
    test.argument(1, other);
    test.argument(2, test.random(2));
    set(test, unit::unseen_steps, buddy, test.random(240));
    set(test, unit::effect_flags, buddy, test.chance(80) ? unit::OUT_OF_SIGHT : 0);
    set(test, unit::carries, buddy, test.chance(30) ? crates_at() : 0);
    set(test, unit::powerup, other, test.chance(20) ? toy::SUPER_VISION : 0xFFFF);
}

// ---------------------------------------------------------------- what it says
void unit_that_speaks(RoutineCase& test) {
    constexpr u32 CHEER = 31, SOUNDS = 60;
    const u32 LAST_CHEER = ra(0x800B29E8u), CLOCK = ra(0x800BDF9Cu);
    const u32 buddy = any_unit(test);
    if (test.skipped()) return;
    const u32 its_team = unit::team(buddy), number = test.random(6);
    test.argument(1, test.chance(40) ? CHEER : test.random(SOUNDS));
    test.argument(2, test.random(4096) + test.pick({0u, 0x10000u}));
    test.argument(3, test.chance(50) ? 0 : any_other(test) + unit::POSITION);
    set(test, team::number, its_team, number);
    if (number < 4 && test.chance(50)) test.set32(LAST_CHEER + 4 * number, mem_read32(CLOCK));
    const u32 said = unit::said(any_other(test));
    set(test, unit::said, buddy, said);
    if (!said) return;
    set(test, unit::said_which, buddy, (u16)played_sound::serial(said) + test.random(2));
    if (test.chance(50)) set(test, played_sound::pitch, said, test.chance(30) ? 0xFFFF : 4096);
}

// ---------------------------------------------------------------- where it goes
void put_anywhere(RoutineCase& test, u32 buddy) {
    set(test, unit::x, buddy, (u32)test.random_between(-MAP_HALF, MAP_HALF - 1));
    set(test, unit::z, buddy, (u32)test.random_between(-MAP_HALF, MAP_HALF - 1));
}

// A round of a few points, some of them near it
void unit_on_round(RoutineCase& test) {
    constexpr s32 NEAR = 1400;
    const u32 buddy = any_unit(test), points = 1 + test.random(6);
    if (test.skipped()) return;
    put_anywhere(test, buddy);
    const s32 x = unit::x(buddy), z = unit::z(buddy);
    test.argument(1, SPARE_MEMORY + points * route_point::SIZE);
    set(test, unit::x, buddy, (u32)x);
    set(test, unit::z, buddy, (u32)z);
    set(test, unit::vehicle, buddy, test.chance(50) ? 0 : 1);
    set(test, unit::route, buddy, ROUNDS);
    set(test, unit::route_place, buddy, test.random(points));
    set(test, unit::route_way, buddy, test.random(2));
    set(test, route::count, ROUNDS, points);
    set(test, route::points, ROUNDS, SPARE_MEMORY);
    set(test, route::kind, ROUNDS, test.random(3));
    const bool all_near = test.chance(30);
    for (u32 i = 0; i < points; i++) {
        const u32 point = SPARE_MEMORY + i * route_point::SIZE;
        const bool is_near = all_near || test.chance(50);
        const s32 reach = all_near ? NEAR / 3 : NEAR;
        set(test, route_point::x, point, (u32)(is_near ? x + test.random_between(-reach, reach) : test.random_between(-MAP_HALF, MAP_HALF - 1)));
        set(test, route_point::z, point, (u32)(is_near ? z + test.random_between(-reach, reach) : test.random_between(-MAP_HALF, MAP_HALF - 1)));
    }
}

// With an open tunnel over a part of the map
void unit_before_tunnel(RoutineCase& test) {
    constexpr u32 HALF_SQUARES = 128, IS_OPEN = 0x0100;
    const u32 TUNNEL_COUNT = ra(0x800BFEECu), TUNNELS = ra(0x800BFEE8u);
    const u32 buddy = any_unit(test);
    if (test.skipped()) return;
    put_anywhere(test, buddy);
    set(test, unit::walk_angle, buddy, test.random(65536));
    test.argument(1, test.random(8000));
    test.set32(TUNNEL_COUNT, 1);
    test.set32(TUNNELS, SPARE_MEMORY);
    const u32 left = test.random(HALF_SQUARES), top = test.random(HALF_SQUARES);
    test.set16(tunnel::open.at(SPARE_MEMORY) - 1, IS_OPEN);
    set(test, tunnel::left, SPARE_MEMORY, left);
    set(test, tunnel::top, SPARE_MEMORY, top);
    set(test, tunnel::right, SPARE_MEMORY, left + test.random(HALF_SQUARES / 2));
    set(test, tunnel::bottom, SPARE_MEMORY, top + test.random(HALF_SQUARES / 2));
}

// ---------------------------------------------------------------- how it begins and ends
void unit_for_a_team(RoutineCase& test) {
    if (any_unit(test) == 0) return;
    const u32 its_team = unit::team(any_other(test));
    test.argument(1, its_team);
    if (test.chance(30)) set(test, team::pad, its_team, 0);
}

void unit_for_a_picture(RoutineCase& test) {
    const u32 buddy = any_unit(test);
    if (test.skipped()) return;
    if (test.chance(30)) set(test, unit::skeleton, buddy, 0);
    if (test.chance(50)) set(test, unit_type::model, unit::type(buddy), test.pick({0xFFFFu, (u32)unit_type::number(unit::type(buddy))}));
    if (test.chance(50)) set(test, unit_type::body_shape, unit::type(buddy), body::NONE);
}

void unit_and_flags(RoutineCase& test) {
    const u32 buddy = any_unit(test);
    if (test.skipped()) return;
    test.argument(1, test.random(4));
    const u32 sound = unit::said(any_other(test));
    if (test.chance(50)) set(test, unit::long_sound, buddy, sound);
    if (test.chance(50)) set(test, unit::shield_sound, buddy, sound);
    if (test.chance(20)) set(test, unit::skeleton, buddy, 0);
}

// Only one that no view follows: in the middle of a step the game may look for ever for the next one its view goes to
// (teams_test.cpp tries that by itself)
void unseen_unit_and_flags(RoutineCase& test) {
    unit_and_flags(test);
    if (!test.skipped() && unit::view(g_cpu.r[4])) test.skip();
}

void walker_and_flags(RoutineCase& test) {
    unit_and_flags(test);
    if (!test.skipped() && test.chance(30)) set(test, unit::team, g_cpu.r[4], 0);
}

// It points at that thing in some of the ways it can
void unit_and_thing_gone(RoutineCase& test) {
    const u32 buddy = any_unit(test), gone = any_other(test);
    if (test.skipped()) return;
    test.argument(1, gone);
    for (const Field<u32>& field : {unit::target, unit::carries, unit::stands_on, unit::grabbed, unit::held_by, unit::robbed_by, unit::last_attacker, unit::touched})
        if (test.chance(40)) set(test, field, buddy, gone);
    for (u32 hand = 0; hand < unit::lost_hands.count; hand++)
        if (test.chance(40)) test.set32(unit::lost_hands.at(buddy, hand), gone);
    set(test, unit::state_flags, buddy, unit::state_flags(buddy) | unit::CAUGHT);
    set(test, unit::gait_number, buddy, unit::HOLDING_GAIT);
    test.set32(buddy + unit::CARRIED_AT, test.random(65536));
    const std::vector<u32> vehicles = ai_test::vehicles_in_battle();
    if (vehicles.empty() || test.chance(70)) return;
    test.argument(1, test.pick(vehicles));
    set(test, unit::vehicle, buddy, test.pick(vehicles));
}

// One that was placed by the level is back: of any type that is in the battle. There has to be a place for it, as there is
// once it has died and given back its own; with none free the game writes its unit at address 0
void unit_that_returns(RoutineCase& test) {
    if (game_list::full(placed_unit_places().list)) return test.skip();
    const u32 buddy = any_unit(test);
    if (test.skipped()) return;
    const u32 waiting = unit_returns_at();
    test.argument(0, waiting);
    set(test, unit_return::place, waiting, 0);
    set(test, unit_return::type, waiting, unit_type::number(unit::type(buddy)));
    set(test, unit_return::team, waiting, test.random(4));
    const u32 place = waiting + unit_return::POSITION;
    set(test, position::x, place, (u32)test.random_between(-MAP_HALF, MAP_HALF - 1));
    set(test, position::y, place, (u32)test.random_between(-2000, 0));
    set(test, position::z, place, (u32)test.random_between(-MAP_HALF, MAP_HALF - 1));
}

const RoutineTests tests("units", {
    {"unit_is_on_foot", ra(0x80057CB4u), unit_is_on_foot, ANSWERS, one_unit},
    {"unit_kind", ra(0x8005F420u), unit_kind, ANSWERS, one_unit},
    {"unit_sort", ra(0x8005F428u), unit_sort, ANSWERS, one_unit},
    {"unit_pain_step", ra(0x80056978u), unit_pain_step, NO_ANSWER, unit_in_pain},
    {"unit_give_order", ra(0x800580E4u), unit_give_order, ANSWERS, unit_that_orders},
    {"unit_take_order", ra(0x80058170u), unit_take_order, ANSWERS, unit_that_is_told},
    {"unit_hidden_from", ra(0x8005CCFCu), unit_hidden_from, ANSWERS, unit_looked_at},
    {"unit_say", ra(0x8005D884u), unit_say, ANSWERS, unit_that_speaks},
    {"unit_nearest_stop", ra(0x8005DE30u), unit_nearest_stop, NO_ANSWER, unit_on_round},
    {"unit_next_stop", ra(0x8005DF68u), unit_next_stop, NO_ANSWER, unit_on_round},
    {"unit_any_stop", ra(0x8005E098u), unit_any_stop, NO_ANSWER, unit_on_round},
    {"unit_first_stop", ra(0x8005E128u), unit_first_stop, NO_ANSWER, unit_on_round},
    {"unit_tunnel_ahead", ra(0x8005D96Cu), unit_tunnel_ahead, ANSWERS, unit_before_tunnel},
    {"unit_set_team", ra(0x8005469Cu), unit_set_team, NO_ANSWER, unit_for_a_team},
    {"unit_new_picture", ra(0x8005AC4Cu), unit_new_picture, NO_ANSWER, unit_for_a_picture},
    {"unit_come_back", ra(0x8005EDA0u), unit_come_back, NO_ANSWER, unit_that_returns},
    {"unit_make_bare", ra(0x8005EF4Cu), unit_make_bare, ANSWERS, one_unit},
    {"unit_end_as_walker", ra(0x80054834u), unit_end_as_walker, NO_ANSWER, walker_and_flags},
    {"unit_end", ra(0x8005F368u), unit_end, NO_ANSWER, unseen_unit_and_flags},
    {"unit_end_common", ra(0x800651B0u), unit_end_common, NO_ANSWER, unseen_unit_and_flags},
    {"unit_leave", ra(0x8005F430u), unit_leave, NO_ANSWER, one_unit},
    {"unit_forget_as_walker", ra(0x80059818u), unit_forget_as_walker, NO_ANSWER, unit_and_thing_gone},
    {"unit_forget", ra(0x8005F450u), unit_forget, NO_ANSWER, unit_and_thing_gone},
});

}  // namespace
