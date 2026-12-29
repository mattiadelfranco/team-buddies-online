// ai_vehicle_test.cpp - test harness: the cases on which the routines of ai_vehicle.cpp, ai_drive.cpp, ai_fly.cpp and
// ai_vehicle_way.cpp, and of ai_plane.cpp, are compared with the game's own (routine_test.h). They need a map with vehicles, turrets will do: what
// sort of vehicle one is and how it moves is at random here.
#include "game/battle/ai/ai_routines.h"
#include "ai_test.h"
#include <cmath>

namespace {
using namespace ai_test;

constexpr s32 AT_HAND = 200, NEAR = 1200, A_FEW_SQUARES = 4000;
constexpr u32 ANGLES = 4096;

// The sorts and the orders each does something of its own for, and one or two more
const std::vector<u32> k_drives = {43, 44, 48, 52, 54, 109, 110, 111, 112, 113, 114, 115, 116, 117, 157, 206, 207, 208, 209, 222, 223, 224, 225, 182, 0};
const std::vector<u32> k_flights = {55, 181, 182, 210, 225, 0};
const std::vector<u32> k_plane_orders = {520, 521, 522, 523, 536, 536, 646, 659, 660, 668, 672, 673, 0};
const std::vector<u32> k_planes = {7, 9, vehicle_type::BOMBER, vehicle_type::BOMBER, 76, 80};
const std::vector<u32> k_looks = {433, 434, 438, 667, 667, 435};
const std::vector<u32> k_ways = {52, 114, 157, 206, 208, 223};
const std::vector<u32> k_species = {
    vehicle::TRACKS, vehicle::FOUR_WHEELS, vehicle::TWO_WHEELS, vehicle::WALKER, vehicle::HOVERCRAFT, vehicle::PLANE,
    vehicle::SAUCER, vehicle::TURRET, vehicle::HELICOPTER, vehicle::HELICOPTER_TOO, vehicle::BOSS, 12u};

struct Driver {
    u32 of_goal, of_mind, buddy, its_vehicle;
    u32 step;                                       // the next place of its path
};

void set_sort(RoutineCase& test, u32 one, const std::vector<u32>& sorts) { set(test, order_row::sort, goal::order_row(one), test.pick(sorts)); }

// ------------------------------------------------------------------ the vehicle
void any_type_of_vehicle(RoutineCase& test, u32 its_type, u32 its_species) {
    set(test, vehicle_type::species, its_type, its_species);
    set(test, vehicle_type::number, its_type, test.pick({vehicle_type::BOMBER, 7u}));
    set(test, vehicle_type::speed, its_type, test.random(120));
    set(test, vehicle_type::acceleration, its_type, test.random(1000));
    set(test, vehicle_type::steering, its_type, test.pick({0u, 20u, 60u, 200u}));
    set(test, vehicle_type::braking, its_type, test.pick({0u, 40u, 200u, 1000u}));
    set(test, vehicle_type::highest, its_type, test.random(3000));
    set(test, vehicle_type::hover_most_turn, its_type, test.random(200));
    set(test, vehicle_type::hover_turning, its_type, test.random(20));
    set(test, vehicle_type::seats, its_type, test.random(4));
    set(test, vehicle_type::most_crates, its_type, test.random(3));
    set(test, vehicle_type::gun_part, its_type, test.pick({(u32)-1, 1u}));
    set(test, vehicle_type::gunner_seat, its_type, test.random(3));
    set(test, vehicle_type::turn_step, its_type, test.random(300));
}

// How it goes, how it lies in the air and on the ground, and who is in it
void any_state_of_vehicle(RoutineCase& test, u32 its_vehicle, u32 buddy) {
    const u32 BATTLE_TIME = ra(0x800C0490u), A_SECOND = 1000;
    const s32 FASTEST = 150, MOST_TURNED = 600;
    const s32 fastest = test.pick({0, 5, FASTEST});
    set(test, vehicle::pace, its_vehicle, (u32)test.random_between(-fastest, fastest));
    set(test, vehicle::front_turned, its_vehicle, (u32)test.random_between(-MOST_TURNED, MOST_TURNED));
    set(test, vehicle::turning_radius, its_vehicle, test.random(3000));
    set(test, hovering::turns_by, its_vehicle, (u32)test.random_between(-200, 200));
    set(test, vehicle::last_on_slope, its_vehicle, mem_read32(BATTLE_TIME) - test.random(4 * A_SECOND));
    set(test, vehicle::crates, its_vehicle, test.random(3));
    set(test, vehicle::grounded_steps, its_vehicle, test.random(200));
    set(test, vehicle::wheels_down, its_vehicle, test.random(3));
    set(test, vehicle::lean_forwards, its_vehicle, (u32)test.random_between(-MOST_TURNED, MOST_TURNED));
    set(test, vehicle::facing, its_vehicle, test.random(ANGLES));
    set(test, vehicle::lean_aside, its_vehicle, (u32)test.random_between(-2 * MOST_TURNED, 2 * MOST_TURNED));
    set(test, flying::rolls_by, its_vehicle, (u32)test.random_between(-2 * MOST_TURNED, 2 * MOST_TURNED));
    set(test, vehicle::gunner_ready, its_vehicle, test.random(2));
    set(test, vehicle::riders, its_vehicle, 1 + test.random(2));
    set(test, vehicle::driver, its_vehicle, test.chance(70) ? buddy : 0);
    if (test.chance(50)) set(test, position::y, its_vehicle + thing::POSITION, (u32)-(s32)test.random(3000));
    test.set32(vehicle::seats.at(its_vehicle, test.random(3)), buddy);
}

// It looks straight along a way, or nearly
void look_along(RoutineCase& test, u32 its_vehicle, s32 x, s32 z) {
    const double PI = 3.14159265358979;
    const s32 straight = (s32)std::lround(std::atan2(x, z) * ANGLES / (2 * PI)), off = test.pick({0, 20, 60, 200});
    set(test, thing::facing, its_vehicle, (u32)(straight + test.random_between(-off, off)) % ANGLES);
    if (test.chance(60)) set(test, vehicle::front_turned, its_vehicle, (u32)test.random_between(-50, 50));
}

// Puts a place at any distance from a vehicle, which often looks there
void put_in_front(RoutineCase& test, u32 place, u32 its_vehicle) {
    const s32 around = test.pick({AT_HAND, NEAR, A_FEW_SQUARES});
    const s32 x = test.random_between(-around, around), z = test.random_between(-around, around);
    set(test, position::x, place, (u32)(thing::x(its_vehicle) + x));
    set(test, position::y, place, (u32)thing::y(its_vehicle));
    set(test, position::z, place, (u32)(thing::z(its_vehicle) + z));
    if (test.chance(60)) look_along(test, its_vehicle, x, z);
}

void any_vehicle(RoutineCase& test, u32 its_vehicle, u32 buddy) {
    const u32 its_species = test.pick(k_species);
    set(test, vehicle::species, its_vehicle, its_species);
    any_type_of_vehicle(test, vehicle::type(its_vehicle), its_species);
    any_state_of_vehicle(test, its_vehicle, buddy);
}

// ------------------------------------------------------------------ who drives it
// Some sorts are behind two pointers. For any goal here those are made in the last place of the memory for goals, which no
// battle comes to.
void put_behind_two_pointers(RoutineCase& test, u32 one) {
    const u32 PLACES = ra(0x80119AECu);
    const u32 first = mem_read32(PLACES) + (mind_places() - 1) * goal::SIZE, second = first + 4;
    test.set32(first, second);
    test.set32(second, one);
    test.argument(0, first);
}

// What it is after. `all_there`: what is_possible makes sure of is; else each is now and then not.
void any_things_in_mind(RoutineCase& test, u32 of_mind, bool all_there) {
    const std::vector<u32> units = units_in_battle(), vehicles = vehicles_in_battle(), crates = crates_in_battle();
    const auto one_of = [&](const std::vector<u32>& things) { return all_there ? test.pick(things) : one_or_none(test, things); };
    set(test, mind::enemy, of_mind, one_of(test.chance(80) ? units : vehicles));
    set(test, mind::friend_unit, of_mind, one_of(units));
    set(test, mind::thing_248, of_mind, one_of(units));
    set(test, mind::vehicle, of_mind, test.chance(50) ? unit::vehicle(mind::unit(of_mind)) : one_of(vehicles));
    if (!crates.empty()) set(test, mind::crate, of_mind, one_of(crates));
    set(test, mind::other_crate, of_mind, one_or_none(test, crates));
}

void any_pad(RoutineCase& test, u32 buddy) {
    const u32 BUTTONS = 0xFFFF;
    const auto stick = [&] { return (u32)test.pick({-127, 0, 127}); };
    set(test, unit::buttons_held, buddy, test.chance(50) ? 0 : test.random(BUTTONS));
    set(test, unit::pad_x, buddy, stick());
    set(test, unit::pad_z, buddy, stick());
}

// The next place of its path
u32 any_step(RoutineCase& test, u32 of_mind) {
    const u32 top = test.random(mind::PATH_PLACES - 1);
    set(test, mind::path_top, of_mind, top);
    return of_mind + mind::PATH + position::SIZE * top;
}

// A mind with one of these goals, in a vehicle, and everything around it at random
Driver any_driver(RoutineCase& test, bool all_there) {
    const std::vector<u32> vehicles = vehicles_in_battle();
    const u32 one = any_goal(test);
    if (test.skipped() || !goal::order_row(one) || vehicles.empty() || crates_in_battle().empty()) {
        test.skip();
        return {};
    }
    const u32 of_mind = goal::mind(one), buddy = mind::unit(of_mind), its_vehicle = test.pick(vehicles);
    const bool on_foot = !all_there && test.chance(10);
    set(test, unit::vehicle, buddy, on_foot ? 0 : its_vehicle);
    any_vehicle(test, its_vehicle, buddy);
    any_things_in_mind(test, of_mind, all_there);
    any_pad(test, buddy);
    now_and_then_flip(test, unit::state_flags, buddy, {unit::DRIVES});
    if (test.chance(50)) set(test, unit::state_flags, buddy, unit::state_flags(buddy) | unit::DRIVES);
    set(test, goal::time, one, test.random(400));
    put_behind_two_pointers(test, one);
    // the two are in the same place, as they are when it sits in it
    set(test, position::x, buddy + unit::POSITION, (u32)thing::x(its_vehicle));
    set(test, position::y, buddy + unit::POSITION, (u32)thing::y(its_vehicle));
    set(test, position::z, buddy + unit::POSITION, (u32)thing::z(its_vehicle));
    return {one, of_mind, buddy, its_vehicle, any_step(test, of_mind)};
}

// The two at any distance from what they are after: that is moved, not they
void something_near(RoutineCase& test, const Driver& who) {
    const std::vector<u32> units = units_in_battle();
    const u32 other = test.pick(units);
    if (other == who.buddy) return;
    set(test, mind::enemy, who.of_mind, other);
    set(test, mind::friend_unit, who.of_mind, other);
    set(test, mind::thing_248, who.of_mind, other);
    put_in_front(test, other + unit::POSITION, who.its_vehicle);
    set(test, unit::facing, who.buddy, test.random(ANGLES));
    if (test.chance(20)) at_the_two_ends(test, who.its_vehicle + thing::POSITION, other + unit::POSITION);
}

Driver driver_with(RoutineCase& test, const std::vector<u32>& sorts, bool all_there) {
    const Driver who = any_driver(test, all_there);
    if (test.skipped()) return who;
    set_sort(test, who.of_goal, sorts);
    put_in_front(test, who.step, who.its_vehicle);
    return who;
}

void any_rounds(RoutineCase& test, u32 buddy) {
    const std::vector<u32> routes = routes_in_battle();
    if (routes.empty()) return;
    const u32 its_round = test.pick(routes);
    set(test, unit::route, buddy, its_round);
    set(test, unit::route_place, buddy, test.random(route::count(its_round)));
    set(test, unit::route_way, buddy, test.chance(50) ? 1 : (u32)-1);
}

// ------------------------------------------------------------------ into it, somewhere, and out again
void goal_that_may_drive(RoutineCase& test) {
    const Driver who = driver_with(test, k_drives, false);
    if (!test.skipped() && test.chance(50)) something_near(test, who);
}

// With the crate it was after on board, or its team without a pad
void now_and_then_done(RoutineCase& test, const Driver& who) {
    const u32 FETCH_CRATE = 48, OFF_PAD = 116;
    const u32 some_crate = test.pick(crates_in_battle());
    if (test.chance(5)) {
        set(test, mind::crate, who.of_mind, some_crate);
        set(test, crate::vehicle, some_crate, who.its_vehicle);
        set_sort(test, who.of_goal, {FETCH_CRATE});
    } else if (test.chance(3)) {
        set(test, team::pad, unit::team(who.buddy), 0);
        set_sort(test, who.of_goal, {OFF_PAD});
    }
}

void goal_that_drives(RoutineCase& test) {
    const u32 MAKE_ROUNDS = 54;
    const Driver who = driver_with(test, k_drives, true);
    if (test.skipped()) return;
    if (test.chance(70)) something_near(test, who);
    any_rounds(test, who.buddy);
    now_and_then_done(test, who);
    if (!unit::route(who.buddy) && routes_in_battle().empty() && order_row::sort(goal::order_row(who.of_goal)) == MAKE_ROUNDS) test.skip();
}

// Something else beside what is in the way
void crowd_beside(RoutineCase& test, const std::vector<u32>& scenery, u32 between) {
    const s32 AROUND = 900;
    const u32 other = test.pick(scenery);
    if (other != between && test.chance(40)) put_near(test, other + thing::BODY + body::POSITION, between + thing::POSITION, AROUND);
}

// The way there may be past some of the scenery
void in_front_of_scenery(RoutineCase& test, const Driver& who) {
    const std::vector<u32> scenery = some_scenery(test);
    if (scenery.empty()) return;
    const u32 between = test.pick(scenery), here = who.buddy + unit::POSITION, middle = between + thing::POSITION;
    const s32 across = test.random_between(-A_FEW_SQUARES, A_FEW_SQUARES), along = test.random_between(-A_FEW_SQUARES, A_FEW_SQUARES);
    const s32 part = test.pick({1, 2, 20});
    const std::vector<u32> routes = routes_in_battle();
    if (test.chance(60)) set(test, thing::outline, between, routes.empty() ? 0 : test.pick(routes));
    if (test.chance(10)) test.set32(between + thing::BODY + body::shape.offset, body::NONE);
    crowd_beside(test, scenery, between);
    set(test, position::x, here, (u32)(position::x(middle) - across / part));
    set(test, position::y, here, (u32)position::y(middle));
    set(test, position::z, here, (u32)(position::z(middle) - along / part));
    for (const u32 to : {who.of_mind + mind::POINT, who.step}) {
        set(test, position::x, to, (u32)(position::x(middle) + across));
        set(test, position::y, to, (u32)position::y(middle));
        set(test, position::z, to, (u32)(position::z(middle) + along));
    }
}

void goal_that_sets_out(RoutineCase& test) {
    const Driver who = driver_with(test, test.chance(50) ? k_ways : k_drives, true);
    if (test.skipped()) return;
    any_place(test, who.of_goal, test.pick({NEAR, 3 * A_FEW_SQUARES}));
    if (test.chance(20)) make_ghost(test, who.buddy);
    if (test.chance(50)) in_front_of_scenery(test, who);
    const u32 its_pad = team::pad(unit::team(who.buddy));
    if (!its_pad || test.chance(80)) return;
    put_near(test, who.buddy + unit::POSITION, its_pad + thing::POSITION, NEAR);
}

void goal_that_is_stuck(RoutineCase& test) {
    const u32 LONGEST = 20;
    const Driver who = driver_with(test, k_drives, false);
    if (test.skipped()) return;
    const std::vector<u32> scenery = some_scenery(test);
    set(test, mind::stuck, who.of_mind, test.random(LONGEST));
    set(test, unit::touched, who.its_vehicle, one_or_none(test, scenery.empty() || test.chance(30) ? crates_in_battle() : scenery));
    if (scenery.empty() || test.chance(50)) return;
    const u32 touched = test.pick(scenery);
    set(test, unit::touched, who.its_vehicle, touched);
    put_near(test, who.step, touched + thing::POSITION, test.pick({AT_HAND, NEAR}));
}

// It gets free only in a vehicle: is_stuck has looked
void goal_that_gets_free(RoutineCase& test) {
    const u32 LONGEST = 20;
    const Driver who = driver_with(test, k_drives, true);
    if (!test.skipped()) set(test, mind::stuck, who.of_mind, test.random(LONGEST));
}

void order_and_mind_too(RoutineCase& test, const Driver& who) {
    if (test.skipped()) return;
    test.argument(1, goal::order(who.of_goal));
    test.argument(2, who.of_mind);
}

void goal_to_begin(RoutineCase& test) {
    std::vector<u32> sorts = k_drives;
    sorts.insert(sorts.end(), k_flights.begin(), k_flights.end());
    const Driver who = driver_with(test, sorts, false);
    if (!test.skipped() && test.chance(50)) something_near(test, who);
    order_and_mind_too(test, who);
}

void goal_and_well(RoutineCase& test) {
    driver_with(test, k_drives, false);
    test.argument(1, test.random(2));
}

void goal_to_let_go(RoutineCase& test) {
    const u32 ALL_OF_IT = 2;
    driver_with(test, k_drives, false);
    test.argument(1, ALL_OF_IT | test.random(2));
}

// memory, that it is all of it, an order, a mind, a place
void memory_order_mind_and_place(RoutineCase& test) {
    const u32 IN_ONE_GO = 1, ORDER_COUNT = 700;
    const Driver who = driver_with(test, k_drives, true);
    if (test.skipped()) return;
    test.argument(0, who.of_goal - 4);
    test.argument(1, IN_ONE_GO);
    test.argument(2, test.random(ORDER_COUNT));
    test.argument(3, who.of_mind);
    test.argument(4, any_place(test, who.of_goal, A_FEW_SQUARES));
}

// ------------------------------------------------------------------ it turns round
void any_gun(RoutineCase& test, const Driver& who) {
    const u32 some_weapon = unit::in_hand(test.pick(units_in_battle()));
    if (const u32 its_vehicle = unit::vehicle(who.buddy)) set(test, vehicle::third_weapon, its_vehicle, some_weapon);
    if (some_weapon) set(test, weapon::held_unit, some_weapon, test.random(2));
    if (test.chance(50)) set(test, unit::facing, who.buddy, test.random(ANGLES));
}

void goal_that_may_look(RoutineCase& test) {
    const Driver who = driver_with(test, k_drives, false);
    if (test.skipped()) return;
    set(test, mind::path_top, who.of_mind, (u32)test.random_between(-1, 2));
    any_gun(test, who);
    set_number(test, who.of_goal, k_looks);
}

void goal_that_looks(RoutineCase& test) {
    const Driver who = driver_with(test, k_drives, true);
    if (test.skipped()) return;
    if (test.chance(70)) something_near(test, who);
    if (test.chance(10)) set(test, mind::enemy, who.of_mind, who.its_vehicle);
    any_gun(test, who);
    set_number(test, who.of_goal, k_looks);
}

// The point of a mind stands for the way
void any_way(RoutineCase& test) {
    const u32 one = any_goal(test);
    if (test.skipped()) return;
    const s32 longest = test.pick({0, 5, 300, 32767});
    const u32 way = goal::mind(one) + mind::POINT;
    for (const Field<s16>& part : {position::x, position::y, position::z})
        set(test, part, way, (u32)test.random_between(-longest, longest));
    test.argument(0, way);
}

// ------------------------------------------------------------------ it flies
void goal_that_may_fly(RoutineCase& test) { driver_with(test, k_flights, false); }

Driver any_pilot(RoutineCase& test) {
    const Driver who = driver_with(test, k_flights, true);
    if (test.skipped()) return who;
    if (test.chance(70)) something_near(test, who);
    if (test.chance(50)) set(test, vehicle::species, who.its_vehicle, test.pick({vehicle::PLANE, vehicle::HELICOPTER}));
    if (test.chance(30)) set(test, mind::enemy, who.of_mind, 0);
    return who;
}

void goal_that_flies(RoutineCase& test) { any_pilot(test); }

void goal_and_thing(RoutineCase& test) {
    any_pilot(test);
    if (!test.skipped()) test.argument(1, something_there(test));
}

// a goal, a vehicle, the part of the unit its pad is in, an angle, a pitch
void goal_vehicle_pad_and_angles(RoutineCase& test) {
    const Driver who = any_pilot(test);
    if (test.skipped()) return;
    const s32 STEEPEST = 600;
    test.argument(1, who.its_vehicle);
    test.argument(2, who.buddy + unit::CONTROLS);
    test.argument(3, test.random(ANGLES));
    test.argument(4, test.chance(40) ? 0 : (u32)test.random_between(-STEEPEST, STEEPEST));
}

// ------------------------------------------------------------------ it fights from a plane
void any_plane(RoutineCase& test, const Driver& who) {
    const u32 WAIT_FOR_CRATE = ra(0x8011A374u), LOWEST_TO_SHOOT = ra(0x800C0514u), STEEPEST = 1000;
    const u32 its_type = vehicle::type(who.its_vehicle);
    set(test, vehicle::species, who.its_vehicle, test.pick({vehicle::PLANE, vehicle::PLANE, vehicle::HELICOPTER}));
    set(test, vehicle_type::number, its_type, test.pick(k_planes));
    set(test, vehicle_type::pitch, its_type, 1 + test.random(STEEPEST));
    set(test, vehicle::weapon_manned, who.its_vehicle, unit::in_hand(who.buddy));
    test.set32(WAIT_FOR_CRATE, test.random(3));
    if (test.chance(50)) test.set16(LOWEST_TO_SHOOT, (u32)-(s32)test.random(2000));
}

// The enemy a few squares away, as high as the plane, which points there or almost
void points_at_enemy(RoutineCase& test, const Driver& who) {
    const double PI = 3.14159265358979;
    const s32 LITTLE = 200, x = test.random_between(-A_FEW_SQUARES, A_FEW_SQUARES), z = test.random_between(-A_FEW_SQUARES, A_FEW_SQUARES);
    const u32 enemy = test.pick(units_in_battle());
    if (enemy == who.buddy) return;
    set(test, mind::enemy, who.of_mind, enemy);
    set(test, position::x, enemy + unit::POSITION, (u32)(thing::x(who.its_vehicle) + x));
    set(test, position::y, enemy + unit::POSITION, (u32)thing::y(who.its_vehicle));
    set(test, position::z, enemy + unit::POSITION, (u32)(thing::z(who.its_vehicle) + z));
    set(test, position::y, who.its_vehicle + thing::POSITION, (u32)thing::y(who.its_vehicle));
    const s32 straight = (s32)std::lround(std::atan2(x, z) * ANGLES / (2 * PI));
    set(test, vehicle::facing, who.its_vehicle, (u32)(straight + test.random_between(-LITTLE, LITTLE)) % ANGLES);
}

Driver pilot_with_orders(RoutineCase& test, bool all_there) {
    const Driver who = driver_with(test, k_flights, all_there);
    if (test.skipped()) return who;
    if (test.chance(80)) something_near(test, who);
    any_plane(test, who);
    if (test.chance(20)) points_at_enemy(test, who);
    if (test.chance(20)) set(test, unit_type::number, unit::type(test.pick(units_in_battle())), unit_type::BOSS);
    const std::vector<u32> routes = routes_in_battle();
    for (const u32 other : units_in_battle()) set(test, unit::route, other, one_or_none(test, routes));
    set_number(test, who.of_goal, k_plane_orders);
    return who;
}

void goal_that_may_fight_from_a_plane(RoutineCase& test) {
    const Driver who = pilot_with_orders(test, false);
    if (!test.skipped() && test.chance(20)) set(test, mind::path_top, who.of_mind, (u32)-1);
}

// A gun it has, an enemy it has, and a round for the boss: the orders before it saw to that
void goal_that_fights_from_a_plane(RoutineCase& test) {
    const Driver who = pilot_with_orders(test, true);
    if (test.skipped()) return;
    if (!unit::in_hand(who.buddy)) return test.skip();
    const std::vector<u32> routes = routes_in_battle();
    if (routes.empty()) return set(test, unit_type::number, unit::type(test.pick(units_in_battle())), 0);
    for (const u32 other : units_in_battle()) set(test, unit::route, other, test.pick(routes));
}

void goal_that_acts_from_a_plane(RoutineCase& test) {
    const u32 BATTLE_CLOCK = ra(0x800C048Cu);
    goal_that_fights_from_a_plane(test);
    test.set32(BATTLE_CLOCK, mem_read32(BATTLE_CLOCK) + test.random(2));
}

void goal_of_a_plane_to_begin(RoutineCase& test) { order_and_mind_too(test, pilot_with_orders(test, false)); }

// ------------------------------------------------------------------ what it shows, and what others take over
void goal_and_its_mind(RoutineCase& test) {
    const u32 one = any_goal(test);
    if (test.skipped() || !goal::order_row(one)) return test.skip();
    any_aims(test, goal::mind(one));
    set(test, order_row::time, goal::order_row(one), 1u << (16 + test.random(8)));
    now_and_then_flip(test, unit::state_flags, mind::unit(goal::mind(one)), {0x00010000u, 0x00040000u, 0x00080000u, 0x00400000u});
}

// An order to itself would let go of the goal that gives it
void goal_that_tells_its_friend(RoutineCase& test) {
    const u32 one = any_goal(test);
    if (test.skipped() || !goal::order_row(one)) return test.skip();
    const Aims aims = any_aims(test, goal::mind(one));
    if (!aims.friend_unit || aims.friend_unit == mind::unit(goal::mind(one))) return test.skip();
    set_number(test, one, {131, 156, 158, 160, 162, 176, 565, 566});
}

const RoutineTests tests("ai", {
    {"vehicle_begin", ra(0x800DA018u), ai_vehicle_begin, NO_ANSWER, goal_to_begin},
    {"vehicle_make_to_place", ra(0x800DD234u), ai_vehicle_make_to_place, ANSWERS, memory_order_mind_and_place},
    {"vehicle_destroy", ra(0x800D9ED4u), ai_vehicle_destroy, NO_ANSWER, goal_to_let_go},
    {"vehicle_destroy_leg", ra(0x800DD0D8u), ai_vehicle_destroy, NO_ANSWER, goal_to_let_go},
    {"vehicle_begin_to_act", ra(0x800DA14Cu), ai_vehicle_begin_to_act, ANSWERS, goal_that_sets_out},
    {"vehicle_act", ra(0x800DA79Cu), ai_vehicle_act, ANSWERS, goal_that_drives},
    {"vehicle_is_done", ra(0x800DAB5Cu), ai_vehicle_is_done, ANSWERS, goal_that_drives},
    {"vehicle_is_possible", ra(0x800DAEFCu), ai_vehicle_is_possible, ANSWERS, goal_that_may_drive},
    {"vehicle_is_stuck", ra(0x800DB250u), ai_vehicle_is_stuck, ANSWERS, goal_that_is_stuck},
    {"vehicle_get_free", ra(0x800DB3E0u), ai_vehicle_get_free, ANSWERS, goal_that_gets_free},
    {"vehicle_finish", ra(0x800DD588u), ai_vehicle_finish, ANSWERS, goal_and_well},
    {"vehicle_turn_destroy", ra(0x800DC738u), ai_vehicle_destroy, NO_ANSWER, goal_to_let_go},
    {"vehicle_turn_begin", ra(0x800DC888u), ai_vehicle_turn_begin, NO_ANSWER, goal_to_begin},
    {"vehicle_turn_act", ra(0x800DC8BCu), ai_vehicle_turn_act, ANSWERS, goal_that_looks},
    {"vehicle_turn_is_done", ra(0x800DCCE4u), ai_vehicle_turn_is_done, ANSWERS, goal_that_looks},
    {"vehicle_turn_is_possible", ra(0x800DCBF8u), ai_vehicle_turn_is_possible, ANSWERS, goal_that_may_look},
    {"make_whole", ra(0x8007B834u), ai_make_whole, NO_ANSWER, any_way},
    {"fly_begin", ra(0x800DD730u), ai_fly_begin, NO_ANSWER, goal_to_begin},
    {"fly_make_to_place", ra(0x800DE400u), ai_fly_make_to_place, ANSWERS, memory_order_mind_and_place},
    {"fly_destroy", ra(0x800DD5E0u), ai_vehicle_destroy, NO_ANSWER, goal_to_let_go},
    {"fly_destroy_leg", ra(0x800DE2A4u), ai_vehicle_destroy, NO_ANSWER, goal_to_let_go},
    {"fly_act", ra(0x800DD910u), ai_fly_act, ANSWERS, goal_that_flies},
    {"fly_to_step_act", ra(0x800DE800u), ai_fly_to_step_act, ANSWERS, goal_that_flies},
    {"fly_to_step", ra(0x800DDC28u), ai_fly_to_step_act, NO_ANSWER, goal_that_flies},
    {"fly_to_thing", ra(0x800DDBB8u), ai_fly_to_thing, NO_ANSWER, goal_and_thing},
    {"fly_turn_to_angle", ra(0x800DE1CCu), ai_fly_turn_to_angle, ANSWERS, goal_vehicle_pad_and_angles},
    {"fly_is_done", ra(0x800DD9E0u), ai_fly_is_done, ANSWERS, goal_that_flies},
    {"fly_is_possible", ra(0x800DD86Cu), ai_fly_is_possible, ANSWERS, goal_that_may_fly},
    {"fly_get_free", ra(0x800DDAB4u), ai_goal_says_yes, ANSWERS, goal_that_may_fly},
    {"fly_finish", ra(0x800DE820u), ai_vehicle_finish, ANSWERS, goal_and_well},
    {"plane_begin", ra(0x800E1D18u), ai_plane_begin, NO_ANSWER, goal_of_a_plane_to_begin},
    {"plane_destroy", ra(0x800E1494u), ai_vehicle_destroy, NO_ANSWER, goal_to_let_go},
    {"plane_begin_to_act", ra(0x800E1E78u), ai_plane_begin_to_act, ANSWERS, goal_that_may_fight_from_a_plane},
    {"plane_act", ra(0x800E221Cu), ai_plane_act, ANSWERS, goal_that_acts_from_a_plane},
    {"plane_is_done", ra(0x800E27A0u), ai_plane_is_done, ANSWERS, goal_that_fights_from_a_plane},
    {"plane_is_possible", ra(0x800E26D4u), ai_plane_is_possible, ANSWERS, goal_that_may_fight_from_a_plane},
    {"sign_act", ra(0x800DE8C8u), ai_sign_act, ANSWERS, goal_and_its_mind},
    {"look_act", ra(0x800DE994u), ai_look_act, ANSWERS, goal_and_its_mind},
    {"tell_friend_is_possible", ra(0x800DEA60u), ai_take_over_is_possible, ANSWERS, goal_and_its_mind},
    {"tell_friend_act", ra(0x800DEA74u), ai_tell_friend_act, ANSWERS, goal_that_tells_its_friend},
});

}  // namespace
