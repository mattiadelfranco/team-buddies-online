// vehicles_test.cpp - test harness: the cases on which the routines of vehicles_*.cpp are compared with the game's own
// (routine_test.h). They take the vehicles and turrets of the battle, or make one in the last place of the list, which a
// battle does not come to.
#include "game/battle/vehicles/vehicle_routines.h"
#include "ai_test.h"
#include "game/recompiled/region.h"
#include "routine_test.h"
#include "game/battle/vehicles/vehicles.h"
#include <algorithm>

namespace {
using ai_test::set;

u32 last_place() { return vehicles_ours::record_of(vehicles_most() - 1); }

u32 any_vehicle(RoutineCase& test) {
    const std::vector<u32> all = ai_test::vehicles_in_battle();
    if (all.empty()) {
        test.skip();
        return 0;
    }
    return test.pick(all);
}
u32 any_unit(RoutineCase& test) {
    const std::vector<u32> units = ai_test::units_in_battle();
    return units.empty() ? 0 : test.pick(units);
}
u32 any_crate(RoutineCase& test) {
    const std::vector<u32> crates = ai_test::crates_in_battle();
    return crates.empty() ? 0 : test.pick(crates);
}

// in: the vehicle
u32 a_vehicle_of_battle(RoutineCase& test) {
    const u32 one = any_vehicle(test);
    test.argument(0, one);
    return one;
}
void a_vehicle(RoutineCase& test) { a_vehicle_of_battle(test); }

// a place somewhere on the map, written where nothing of the battle is
u32 somewhere(RoutineCase& test) {
    const u32 at = last_place() + vehicle_size() - 8;
    test.set16(at, (u32)test.random_between(-(s32)MAP_HX, (s32)MAP_HX - 1));
    test.set16(at + 2, (u32)test.random_between(-2000, 500));
    test.set16(at + 4, (u32)test.random_between(-(s32)MAP_HZ, (s32)MAP_HZ - 1));
    test.set16(at + 6, 0);
    return at;
}

// A number with something of its own gets the type of a vehicle that the battle has
u32 any_number(RoutineCase& test) {
    const u32 TYPES = ra(0x8011A3C0u);
    const u32 like = any_vehicle(test);
    if (!like) return 0;
    if (test.chance(40)) return vehicle::number(like);
    const u32 number = test.pick({13u, 14u, 16u, 22u});
    test.set32(TYPES + 4 * number, vehicle::type(like));
    return number;
}
void any_weapons_of_type(RoutineCase& test, u32 type) {
    const std::vector<u32> units = ai_test::units_in_battle();
    std::vector<u32> known;                            // the weapons whose types this battle has
    for (const u32 one : units)
        if (unit::in_hand(one)) known.push_back(weapon::number(weapon::type(unit::in_hand(one))));
    const u32 own = (u16)vehicle_type::weapon(type);
    if (own < 0x8000) known.push_back(own);
    const auto some = [&] { return known.empty() || test.chance(30) ? 0xFFFFu : test.pick(known); };
    set(test, vehicle_type::weapon, type, some());
    set(test, vehicle_type::second_weapon, type, some());
}
void no_room_for_weapons(RoutineCase& test) {
    const u32 WEAPONS = ra(0x801198D8u);
    test.set32(game_list::used.at(WEAPONS), game_list::places(WEAPONS));
}

// ---- how a vehicle begins
// A turret's type, for a species that moves
void give_wheels(RoutineCase& test, u32 type) {
    if (!vehicle_type::wheels(type)) set(test, vehicle_type::wheels, type, 4);
}
void vehicle_to_make(RoutineCase& test) {
    const u32 number = any_number(test);
    if (!number) return;
    const u32 type = mem_read32(ra(0x8011A3C0u) + 4 * number), like = any_vehicle(test);
    for (u32 at = last_place() + vehicle::POSITION; at < last_place() + 600; at += 4) test.set32(at, test.random(65536));
    any_weapons_of_type(test, number == vehicle::number(like) ? vehicle::type(like) : type ? type : vehicle::type(like));
    if (test.chance(30)) set(test, vehicle_type::engine_sound, vehicle::type(like), 0xFFFF);
    if (test.chance(10)) no_room_for_weapons(test);
    test.argument(0, last_place());
    test.argument(1, number);
    test.argument(2, somewhere(test));
}
void vehicle_to_create(RoutineCase& test) {
    const u32 like = any_vehicle(test);
    if (!like) return;
    if (test.chance(50)) {
        set(test, vehicle_type::species, vehicle::type(like), 1 + test.random(13));
        give_wheels(test, vehicle::type(like));
    }
    test.argument(0, test.chance(80) ? vehicle::number(like) : test.random(84));
    test.argument(1, somewhere(test));
}
void any_count(RoutineCase& test) {
    if (test.chance(30)) test.set32(game_list::used.at(vehicles_ours::LIST), vehicles_most() - test.random(2));
}

// ---- how it ends
void vehicle_to_end(RoutineCase& test) {
    const u32 one = a_vehicle_of_battle(test);
    if (!one) return;
    test.argument(1, test.random(4));
    if (test.chance(20)) set(test, vehicle::model, one, 0);
    if (test.chance(30)) set(test, vehicle::engine_sound, one, 0);
    const u32 walker = any_unit(test);
    if (test.chance(30)) set(test, vehicle::number, one, test.pick({vehicles_ours::BOMBER, vehicles_ours::BOSS}));
    if (walker && test.chance(30)) test.set32(vehicles_ours::BOSS_WEAPON_AT, unit::in_hand(walker));
    if (walker && test.chance(20)) {
        set(test, vehicle::second_weapon, one, unit::in_hand(walker));
        if (vehicle::model(one)) set(test, drawn_thing::figure, vehicle::model(one), drawn_thing::figure(unit::skeleton(walker)));
    }
    if (vehicle::engine_sound(one) && test.chance(20)) set(test, vehicle::turning_sound, one, vehicle::engine_sound(one));
}
// some of its seats taken
void any_riders(RoutineCase& test, u32 one) {
    for (u32 seat = 0; seat < vehicle::MOST_SEATS; seat++) {
        const u32 rider = any_unit(test);
        if (rider && test.chance(40)) test.set32(vehicle::seats.at(one, seat), rider);
    }
    if (test.chance(50)) set(test, vehicle_type::seats, vehicle::type(one), test.random(10));
}
void vehicle_and_unit(RoutineCase& test) {
    const u32 one = a_vehicle_of_battle(test), who = any_unit(test);
    if (!one) return;
    any_riders(test, one);
    if (test.chance(50)) set(test, vehicle::driver, one, who);
    if (test.chance(50)) set(test, vehicle::gunner, one, who);
    if (test.chance(30)) test.set32(unit::touched.at(one), who);
    test.argument(1, test.chance(90) ? who : any_crate(test));
}

// ---- what the game asks
void place_and_vehicle(RoutineCase& test) {
    const u32 one = any_vehicle(test);
    for (const u32 other : ai_test::vehicles_in_battle()) {
        test.set16(thing::x.at(other), (u32)test.random_between(-(s32)MAP_HX, (s32)MAP_HX - 1));
        test.set16(thing::z.at(other), (u32)test.random_between(-(s32)MAP_HZ, (s32)MAP_HZ - 1));
        if (test.chance(20)) set(test, vehicle::riders, other, 1);
        if (test.chance(50)) set(test, vehicle::species, other, 1 + test.random(12));
        if (test.chance(30)) set(test, vehicle::unmanned, other, 1);
    }
    test.argument(0, somewhere(test));
    test.argument(1, test.chance(50) ? one : 0);
}
void place_and_species(RoutineCase& test) {
    place_and_vehicle(test);
    test.argument(1, test.chance(50) ? 0x1FFE : test.random(0x2000));
    test.argument(2, test.chance(50) ? any_vehicle(test) : 0);
    test.argument(3, test.random(2));
}
void a_number(RoutineCase& test) {
    const u32 one = any_vehicle(test);
    test.argument(0, one && test.chance(50) ? vehicle::number(one) : test.random(84));
}
void vehicle_and_crate(RoutineCase& test) {
    const u32 one = a_vehicle_of_battle(test);
    if (!one) return;
    const u32 crates = test.random(6);
    set(test, vehicle::crates, one, crates);
    for (u32 i = 0; i < crates; i++) test.set32(vehicle::crate_at.at(one, i), any_crate(test));
    test.argument(1, any_crate(test));
}
void vehicle_with_seats(RoutineCase& test) {
    if (const u32 one = a_vehicle_of_battle(test)) any_riders(test, one);
}
void vehicle_and_who_looks(RoutineCase& test) {
    const u32 one = a_vehicle_of_battle(test), who = any_unit(test);
    if (!one || !who) return;
    if (test.chance(20)) set(test, unit::vehicle, who, one);
    if (test.chance(50)) set(test, vehicle::driver, one, any_unit(test));
    if (test.chance(30)) set(test, vehicle::crates, one, 1);
    if (test.chance(80)) set(test, vehicle::effect_flags, one, unit::OUT_OF_SIGHT);
    set(test, vehicle::unseen_steps, one, test.random(200));
    test.argument(1, test.chance(90) ? who : 0);
    test.argument(2, test.random(2));
}

// ---- who is on board
u32 any_angle(RoutineCase& test) { return test.random(4096); }

// a vehicle whose seats, guns and crew are any
u32 crewed_vehicle(RoutineCase& test) {
    const u32 one = any_vehicle(test);
    if (!one) return 0;
    const u32 type = vehicle::type(one);
    test.argument(0, one);
    any_riders(test, one);
    set(test, vehicle_type::gun_part, type, test.chance(80) ? 1 : 0xFFFF);
    set(test, vehicle_type::gunner_seat, type, test.random(3));
    if (test.chance(30)) set(test, vehicle_type::species, type, vehicle::TURRET);
    if (test.chance(40)) set(test, vehicle::species, one, test.pick({vehicle::TWO_WHEELS, 4u}));
    set(test, vehicle::driver, one, test.chance(80) ? any_unit(test) : 0);
    set(test, vehicle::gunner, one, test.chance(80) ? any_unit(test) : 0);
    if (test.chance(20)) set(test, vehicle::weapon, one, 0);
    for (u32 seat = 0; seat < vehicle::MOST_SEATS; seat++) {
        const u32 look = type + 200 + 6 * seat;          // vehicle_type::seat_look
        test.set16(vehicle::seat_facing.at(one, seat), test.chance(80) ? any_angle(test) : 0u - test.random(4096));
        const u32 from = test.chance(20) ? 0 : any_angle(test);
        test.set16(look, from);
        test.set16(look + 2, test.chance(30) ? from : any_angle(test));
        test.set16(look + 4, test.pick({0u, 2048u, any_angle(test)}));
    }
    for (u32 i = 0; i < 3; i++) test.set16(vehicle::recoil.at(one, i), (u32)test.random_between(-300, 300));
    return one;
}

void any_crew(RoutineCase& test) {
    const u32 one = crewed_vehicle(test), clock = mem_read32(vehicles_ours::BATTLE_CLOCK);
    if (!one) return;
    set(test, vehicle::last_centred, one, clock - test.random(12));
    for (const u32 rider : ai_test::units_in_battle()) {
        set(test, unit::control, rider, test.chance(50) ? unit::BY_PLAYER : unit::BY_COMPUTER);
        set(test, unit::goal_unit, rider, test.chance(80) ? any_unit(test) : 0);
        set(test, unit::buttons_pressed, rider, test.chance(20) ? unit::KEEP_FACING : 0);
        set(test, unit::buttons_held, rider, test.pick({0u, 0u, (u32)unit::KEEP_FACING, (u32)unit::LOOK_ABOUT}));
        set(test, unit::pad_x, rider, test.pick({(u32)-128, (u32)-127, (u32)-126, 0u, 126u, 127u}));
        if (test.chance(30)) set(test, unit::in_hand, rider, 0);
    }
}
void unit_that_gets_in(RoutineCase& test) {
    const u32 SETUP = ra(0x8004B394u), one = crewed_vehicle(test), rider = any_unit(test);
    if (!one || !rider) return;
    test.argument(1, rider);
    test.argument(2, test.random(3));
    if (test.chance(80)) set(test, setup::players, SETUP, 1);
    if (test.chance(80)) set(test, unit::control, rider, unit::BY_PLAYER);
    struct Mission { u32 map, number; };
    const Mission mission = test.pick({Mission{24, 78}, Mission{20, 14}, Mission{24, 14}, Mission{1, 78}});
    set(test, setup::map, SETUP, mission.map);
    set(test, vehicle::number, one, mission.number);
}
void unit_that_gets_out(RoutineCase& test) {
    const u32 one = crewed_vehicle(test), rider = any_unit(test);
    if (!one || !rider) return;
    test.argument(1, rider);
    if (test.chance(50)) set(test, vehicle::driver, one, rider);
    if (test.chance(50)) set(test, vehicle::gunner, one, rider);
    if (test.chance(50)) set(test, vehicle::flags, one, test.random(8));
    if (test.chance(30)) set(test, vehicle::effect_flags, one, unit::OUT_OF_SIGHT);
}
void vehicle_with_places(RoutineCase& test) {
    const u32 one = crewed_vehicle(test);
    if (!one) return;
    for (u32 part = 0; part < 8; part++) {
        const u32 frame = vehicle::leg_frame(one, part);
        for (u32 i = 0; i < 9; i++) test.set16(frame + 2 * i, (u32)test.random_between(-4096, 4096));
        for (u32 i = 0; i < 3; i++) test.set32(frame + 20 + 4 * i, (u32)test.random_between(-600, 600));
    }
    if (test.chance(30)) set(test, vehicle::number, one, vehicles_ours::BOMBER);
}
void angle_to_halve(RoutineCase& test) {
    test.argument(0, any_vehicle(test));
    test.argument(1, (u32)test.random_between(-7000, 9000));
}
void vehicle_and_angle(RoutineCase& test) {
    crewed_vehicle(test);
    test.argument(1, (u32)test.random_between(-4096, 8191));
    test.argument(2, test.random(vehicle::MOST_SEATS));
}

// ---- crates
void crate_to_pick_up(RoutineCase& test) {
    const u32 one = any_vehicle(test), crate = any_crate(test), other = any_unit(test);
    if (!one || !crate) { test.skip(); return; }
    test.argument(0, one);
    test.argument(1, test.chance(90) ? crate : 0);
    set(test, vehicle::driver, one, test.chance(90) ? other : 0);
    set(test, vehicle_type::most_crates, vehicle::type(one), test.random(5));
    set(test, vehicle::crates, one, test.random(3));
    if (test.chance(85)) set(test, crate::on_pad, crate, crate::NO_PAD);
    if (test.chance(85)) set(test, crate::state, crate, crate::state(crate) & ~crate::LOOSE);
    set(test, crate::holder, crate, test.chance(90) ? 0 : other);
    set(test, crate::flags, crate, test.pick({0u, 0u, 0u, crate::BLUE, crate::OVER, crate::STAYS, crate::PARACHUTE}));
}
void crates_to_drop(RoutineCase& test) {
    const u32 one = any_vehicle(test);
    std::vector<u32> crates = ai_test::crates_in_battle();
    if (!one) return;
    test.argument(0, one);
    const u32 count = std::min<u32>(test.random(4), (u32)crates.size());
    set(test, vehicle::crates, one, count);
    for (u32 i = 0; i < count; i++) {
        test.set32(vehicle::crate_at.at(one, i), crates[i]);
        set(test, crate::vehicle, crates[i], one);
    }
}

// ---- its guns
void gun_to_step(RoutineCase& test) {
    const u32 one = crewed_vehicle(test);
    if (!one) return;
    const u32 type = vehicle::type(one), seat = test.random(3);
    set(test, vehicle_type::gunner_seat, type, seat);
    set(test, vehicle::gun_returns, one, test.random(2));
    set(test, vehicle::recoil_steps, one, (u32)test.random_between(-1, 14));
    if (test.chance(30)) test.set16(vehicle::seat_facing.at(one, seat), (u32)vehicle_type::seat_look(type, seat).rest + (u32)test.random_between(-100, 100));
    if (vehicle::weapon(one) && test.chance(20)) set(test, weapon_type::aim_step, weapon::type(vehicle::weapon(one)), 0);
}
void gunner_and_vehicle(RoutineCase& test) {
    const u32 one = a_vehicle_of_battle(test), who = any_unit(test);
    if (!one) return;
    set(test, vehicle::gunner, one, test.chance(80) ? who : 0);
    set(test, vehicle::flags, one, test.random(8));
    if (test.chance(20)) set(test, vehicle::weapon, one, 0);
    const u32 its_weapon = vehicle::weapon(one);
    set(test, vehicle::weapon_manned, one, test.chance(80) ? its_weapon : 0);
    if (its_weapon) set(test, weapon::long_sound, its_weapon, test.random(2));
    test.argument(1, who);
}
void vehicle_to_shoot(RoutineCase& test) {
    const u32 one = a_vehicle_of_battle(test), who = any_unit(test), goal = any_unit(test);
    if (!one || !who || !goal) return;
    const std::vector<u32> units = ai_test::units_in_battle();
    std::vector<u32> weapons;
    for (const u32 each : units)
        if (unit::in_hand(each)) weapons.push_back(unit::in_hand(each));
    for (const u32 each : ai_test::vehicles_in_battle())
        if (vehicle::weapon(each)) weapons.push_back(vehicle::weapon(each));
    if (weapons.empty()) return;
    set(test, vehicle::gunner, one, test.chance(90) ? who : 0);
    set(test, vehicle::driver, one, test.chance(90) ? who : 0);
    set(test, unit::goal_unit, who, test.chance(80) ? goal : any_vehicle(test));
    set(test, vehicle::flags, one, test.chance(90) ? vehicle::SHOOTS : test.random(8));
    if (test.chance(80)) set(test, vehicle::number, one, test.pick({9u, 10u, 26u, 83u, 80u, 80u, 81u, 81u, 81u, 1u}));
    if (test.chance(50)) test.set16(thing::y.at(one), (u32)test.random_between(-2000, 0));
    if (test.chance(50)) set(test, unit_type::number, unit::type(goal), 32);      // a sheep
    if (test.chance(20)) set(test, unit::body_flags, goal, unit::PLANTED);
    const u32 third = test.pick(weapons);
    test.set32(vehicles_ours::BOSS_WEAPON_AT, third);
    set(test, weapon::held_unit, third, test.chance(30) ? who : 0);
    if (test.chance(50)) set(test, weapon::waits, third, 0);
    set(test, boss::caught, one, test.chance(15));
    set(test, vehicle::weapon, one, test.chance(80) ? test.pick(weapons) : 0);
    set(test, vehicle::second_weapon, one, test.chance(60) ? test.pick(weapons) : 0);
    set(test, vehicle::which_weapon, one, test.chance(60) ? 0 : 1 + test.random(2));
    set(test, vehicle::second_waits, one, (u32)test.random_between(-2, 5));
}
void vehicle_that_sounds(RoutineCase& test) {
    const u32 one = a_vehicle_of_battle(test);
    if (!one) return;
    const u32 sound = vehicle::engine_sound(one);        // any that is being played will do
    set(test, vehicle::turning_sound, one, test.chance(70) ? sound : 0);
    if (sound) set(test, played_sound::loudness, sound, test.random(700));
    if (test.chance(30)) set(test, vehicle::engine_sound, one, 0);
}

// ---- what is the same in every step, hits, and its end
void any_life(RoutineCase& test, u32 one) {
    constexpr u32 LIFE = 100;
    set(test, vehicle::life, one, LIFE);
    test.set16(thing::hurt.at(one), test.pick({LIFE, LIFE - 5, LIFE - 20, LIFE - 40, 0u}));
}
void any_driver(RoutineCase& test, u32 one) {
    const u32 driver = test.chance(80) ? any_unit(test) : 0;
    set(test, vehicle::driver, one, driver);
    if (test.chance(40)) set(test, vehicle_type::sneaks, vehicle::type(one), 1);
    if (test.chance(30)) set(test, vehicle::effect_flags, one, unit::OUT_OF_SIGHT);
    set(test, vehicle::unseen_steps, one, test.pick({0u, 118u, 119u, 120u, 200u}));
    if (!driver) return;
    set(test, unit_type::sneaks, unit::type(driver), test.random(2));
    if (test.chance(50)) set(test, unit::effect_flags, driver, unit::OUT_OF_SIGHT);
}
// One zone of the match's rules, over the whole map
void a_zone_everywhere(RoutineCase& test) {
    const u32 SENSORS = mem_read32(ra(0x8011A37Cu)), COUNT = ra(0x801197BCu);
    constexpr u32 KIND = 84, AREAS = 10, FIRST_AREA = 24, STATE = 20;
    if (!SENSORS || !(u16)mem_read32(COUNT)) return;
    test.set32(SENSORS + KIND, 1 + test.random(9));
    test.set16(SENSORS + AREAS, 1);
    test.set16(SENSORS + STATE, 1);
    for (u32 i = 0; i < 4; i++) test.set16(SENSORS + FIRST_AREA + 2 * i, i < 2 ? (u32)-1000 : 1000);
}
void vehicle_in_its_step(RoutineCase& test) {
    const u32 one = a_vehicle_of_battle(test);
    if (!one) return;
    if (test.chance(40)) a_zone_everywhere(test);
    any_life(test, one);
    any_driver(test, one);
    test.set32(vehicle::warmth.at(one), (u32)test.random_between(-5000, 9000));
    if (test.chance(30)) set(test, vehicle_type::burns_from, vehicle::type(one), test.random(100));
    set(test, vehicle::flags, one, test.pick({0u, 0u, (u32)vehicle::SHOOTS, (u32)vehicle::TIMED}));
    set(test, vehicle::time_left, one, 1 + test.random(3));
    if (test.chance(15)) set(test, vehicle::effect_flags, one, unit::TELEPORTS);
    if (test.chance(20)) set(test, vehicle::number, one, vehicles_ours::BOSS);
}
void vehicle_to_blow_up(RoutineCase& test) {
    const u32 SETUP = ra(0x8004B394u), one = a_vehicle_of_battle(test);
    if (!one) return;
    for (u32 seat = 0; seat < vehicle::MOST_SEATS; seat++) test.set32(vehicle::seats.at(one, seat), 0);   // nobody has two seats
    for (const u32 rider : ai_test::units_in_battle())
        if (test.chance(30)) {
            const u32 seat = test.random(vehicle::MOST_SEATS);
            test.set32(vehicle::seats.at(one, seat), rider);
            set(test, unit::vehicle, rider, one);
        }
    if (test.chance(70)) set(test, vehicle::number, one, test.pick({74u, 79u, 81u, 82u}));
    if (test.chance(50)) set(test, setup::map, SETUP, 28);
    test.set32(ra(0x800BCAD0u), any_crate(test));          // anything with room for what is written there
    if (test.chance(20)) set(test, vehicle::off_map, one, 1);
    if (test.chance(50)) set(test, vehicle_type::blast_radius, vehicle::type(one), test.random(3000));
}
void direction_of_words(RoutineCase& test) {
    const u32 at = last_place() + vehicle_size() - 12;
    const s32 most = test.pick({3, 5000, 40000});
    for (u32 i = 0; i < 3; i++) test.set32(at + 4 * i, test.chance(20) ? 0 : (u32)test.random_between(-most, most));
    test.argument(0, any_vehicle(test));
    test.argument(1, at);
}
void vehicle_that_smokes(RoutineCase& test) {
    const u32 one = a_vehicle_of_battle(test);
    if (!one) return;
    any_life(test, one);
    if (test.chance(20)) test.set16(vehicle_type::box.at(vehicle::type(one), 0), 0);
    if (test.chance(20)) set(test, vehicle_type::length, vehicle::type(one), 0);
}
// A shot that nobody fired in this battle, in the last place of the list of shots
u32 made_up_shot(RoutineCase& test, u32 who_fired) {
    const u32 RECORDS = mem_read32(ra(0x8011A690u)), SHOTS_ROUTINES = ra(0x800C7F44u), TEMPERATURE = ra(0x800B57C8u);
    const u32 the_shot = RECORDS + (shots_most() - 1) * shot::SIZE, type = the_shot - shot::SIZE;
    for (u32 at = type; at < the_shot + shot::SIZE; at += 4) test.set32(at, 0);
    set(test, shot::routines, the_shot, SHOTS_ROUTINES);
    set(test, shot::owner, the_shot, who_fired);
    set(test, shot::type, the_shot, type);
    set(test, shot_type::number, type, test.pick({1u, 71u, 72u, 75u, 76u}));
    test.set16(type + shot_type::damage.offset, test.pick({0u, 20u, 49u, 50u, 120u}));
    set(test, shot_type::temperature, type, test.chance(40) ? mem_read32(TEMPERATURE) : (u32)test.random_between(-200, 300));
    return the_shot;
}
u32 any_ball(RoutineCase& test) {
    const u32 crate = any_crate(test);
    if (crate && test.chance(70)) set(test, crate::flags, crate, crate::BALL);
    return crate;
}
void vehicle_and_what_hits(RoutineCase& test) {
    const u32 SETUP = ra(0x8004B394u), one = a_vehicle_of_battle(test);
    if (!one) return;
    const u32 other = any_vehicle(test), walker = any_unit(test);
    any_driver(test, one);
    any_riders(test, one);
    set(test, vehicle::ramming, other, test.pick({vehicle::RAMS, vehicle::RAMS_HARD}));
    if (walker) set(test, mind::hurt_at, walker + unit::MIND, mem_read32(ra(0x800C0490u)) - test.random(2000));
    if (test.chance(60)) set(test, vehicle::number, one, test.pick({8u, 74u, 80u, 81u, 81u, 81u}));
    if (test.chance(40)) set(test, setup::map, SETUP, 4);
    set(test, boss::has_crew, one, test.chance(70));
    set(test, boss::is_mended, one, test.chance(30));
    if (walker) test.set32(vehicles_ours::BOSS_WEAPON_AT, unit::in_hand(walker));
    const u32 shot = made_up_shot(test, test.chance(90) ? walker : one), ball = any_ball(test);
    test.argument(1, test.pick({shot, shot, shot, other, ball ? ball : other, walker ? walker : other}));
}
void vehicle_with_engine(RoutineCase& test) {
    const u32 one = a_vehicle_of_battle(test);
    if (!one) return;
    set(test, vehicle::engine_effort, one, (u32)test.random_between(-4096, 4096));
    if (test.chance(20)) set(test, vehicle::engine_sound, one, 0);
}

// ---- turrets
constexpr u32 GOAL_OF_MISSION = 82, GUARD = 79;          // two of the missions' turrets, by number

// One of the battle, or else another vehicle with a gun that is taken for one
u32 any_turret(RoutineCase& test) {
    const u32 TURRET_ROUTINES = ra(0x800C7274u);
    std::vector<u32> turrets, with_gun;
    for (const u32 one : ai_test::vehicles_in_battle()) {
        if (vehicle::weapon(one)) with_gun.push_back(one);
        if (vehicle::species(one) == vehicle::TURRET) turrets.push_back(one);
    }
    if (with_gun.empty()) {
        test.skip();
        return 0;
    }
    const u32 one = turrets.empty() ? test.pick(with_gun) : test.pick(turrets);
    const u32 gun = vehicle::weapon(one) ? weapon::type(vehicle::weapon(one)) : 0;
    if (gun && !weapon_type::shot_speed(gun)) set(test, weapon_type::shot_speed, gun, 300);     // a walker's, on a map with no turret
    test.argument(0, one);
    set(test, vehicle::routines, one, TURRET_ROUTINES);
    set(test, vehicle_type::base_turn_step, vehicle::type(one), test.pick({5u, 40u, 200u}));
    set(test, vehicle::unmanned, one, test.chance(65));
    test.set16(turret::team.at(one), test.pick({0xFFFFu, 0u, 1u, 2u}));
    set(test, turret::waits, one, test.pick({0u, 1u, 2u, 30u, test.random(65536)}));
    set(test, turret::target, one, test.chance(70) ? any_unit(test) : 0);
    set(test, vehicle::tilt, one, test.pick({0u, 500u, 512u, 3584u, 3600u, test.random(4096)}));
    set(test, thing::heading, one, test.random(4096));
    return one;
}
void turret_to_make(RoutineCase& test) {
    vehicle_to_make(test);
    const u32 like = any_vehicle(test);
    if (like && test.chance(50)) set(test, vehicle_type::seats, vehicle::type(like), test.random(2));
}
void turret_to_end(RoutineCase& test) {
    if (any_turret(test)) test.argument(1, test.random(4));
}
void turret_and_thing(RoutineCase& test) {
    const u32 one = any_turret(test);
    if (one) test.argument(1, test.chance(50) ? turret::target(one) : any_unit(test));
}
void turret_and_what_hits(RoutineCase& test) {
    const u32 one = any_turret(test);
    if (!one) return;
    if (test.chance(60)) set(test, vehicle_type::number, vehicle::type(one), GOAL_OF_MISSION);
    set(test, body::shape, one + vehicle::BODY, test.chance(50) ? body::PILLAR : body::BOX);
    test.argument(1, made_up_shot(test, any_unit(test)));
}
// All about the units that decides whether a turret sees them
void any_units_to_see(RoutineCase& test) {
    const u32 MATCH_IS_OVER = ra(0x80117364u);
    if (test.chance(5)) test.set32(MATCH_IS_OVER, 1);
    for (const u32 one : ai_test::units_in_battle()) {
        const u32 its_vehicle = test.chance(20) ? any_vehicle(test) : 0;
        test.set16(thing::x.at(one), (u32)test.random_between(-(s32)MAP_HX, (s32)MAP_HX - 1));
        test.set16(thing::z.at(one), (u32)test.random_between(-(s32)MAP_HZ, (s32)MAP_HZ - 1));
        set(test, unit::vehicle, one, its_vehicle);
        if (its_vehicle && test.chance(30)) set(test, vehicle::number, its_vehicle, vehicles_ours::BOSS);
        if (test.chance(15)) set(test, unit_type::number, unit::type(one), test.pick({46u, 48u, 52u}));
        if (test.chance(20)) set(test, unit::state_flags, one, unit::DYING);
        if (test.chance(20)) set(test, unit::effect_flags, one, unit::OUT_OF_SIGHT);
    }
}
void turret_and_team(RoutineCase& test) {
    if (!any_turret(test)) return;
    any_units_to_see(test);
    test.argument(1, test.chance(75) ? team_at(test.random(4)) : 0);
}
void turret_that_steers(RoutineCase& test) {
    const u32 one = any_turret(test), driver = any_unit(test);
    if (!one || !driver) return;
    set(test, vehicle::driver, one, test.chance(85) ? driver : 0);
    set(test, unit::control, driver, test.chance(60) ? unit::BY_PLAYER : unit::BY_COMPUTER);
    set(test, unit::goal_unit, driver, test.chance(85) ? any_unit(test) : 0);
    set(test, unit::state_flags, driver, test.chance(15) ? unit::LOOKS_ABOUT : 0);
    set(test, unit::pad_x, driver, test.pick({(u32)-128, (u32)-127, (u32)-126, 0u, 126u, 127u}));
    set(test, unit::pad_z, driver, test.pick({(u32)-128, (u32)-127, (u32)-126, 0u, 126u, 127u}));
    if (test.chance(30)) any_units_to_see(test);
    if (test.chance(40)) set(test, vehicle::number, one, GUARD);
    test.set32(ra(0x800BCAD0u), test.chance(80) ? any_vehicle(test) : 0);
    const u32 its_type = weapon::type(vehicle::weapon(one));
    if (test.chance(30)) set(test, weapon_type::reach, its_type, test.random(3000));
    if (test.chance(40)) set(test, shot_type::beam, weapon_type::shot(its_type), test.random(2));
    for (const u32 goal : ai_test::units_in_battle()) {
        for (const Field<s16>& speed : {unit::speed_x, unit::speed_y, unit::speed_z}) set(test, speed, goal, (u32)test.random_between(-9000, 9000));
        set(test, unit::body_flags, goal, test.pick({0u, unit::IN_AIR, unit::JUMPED}));
        if (test.chance(30)) test.set16(thing::y.at(goal), (u32)test.random_between(-6000, 600));
        if (test.chance(8)) {                               // just over the turret
            test.set16(thing::x.at(goal), (u32)(s32)thing::x(one));
            test.set16(thing::z.at(goal), (u32)(s32)thing::z(one));
            set(test, unit::speed_x, goal, 0);
            set(test, unit::speed_z, goal, 0);
        }
    }
}
void turret_in_its_step(RoutineCase& test) {
    const u32 one = any_turret(test);
    if (!one) return;
    set(test, vehicle::driver, one, test.chance(70) ? any_unit(test) : 0);
    if (test.chance(40)) set(test, vehicle_type::number, vehicle::type(one), GOAL_OF_MISSION);
    set(test, vehicle::flags, one, test.pick({0u, 0u, (u32)vehicle::WRECKED, (u32)vehicle::TIMED}));
    set(test, vehicle::time_left, one, 1 + test.random(2));
    if (test.chance(50))                                    // the scenery that powers the shield stands
        for (const u32 thing_of_map : ai_test::some_scenery(test)) test.set32(thing_of_map + 184, 0x8000);
}

// ---------------------------------------------------------------- those that move
u32 any_speed(RoutineCase& test, s32 most) { return (u32)test.random_between(-most, most); }

// in: a vehicle that moves, its wheels anywhere near where they were, on the ground, under it or over it
u32 any_moving(RoutineCase& test) {
    const u32 one = any_vehicle(test);
    if (!one || vehicle::species(one) == vehicle::TURRET) {
        test.skip();
        return 0;
    }
    test.argument(0, one);
    const u32 type = vehicle::type(one);
    if (test.chance(50)) set(test, vehicle::species, one, 1 + test.random(12));
    set(test, vehicle::controls, one, test.random(256));
    set(test, vehicle::wheels_down, one, test.random(3));
    set(test, vehicle::off_map, one, test.chance(20));
    test.set16(vehicle::driving_speed.at(one), any_speed(test, 9000));
    for (const Field<s16>& lean : {vehicle::lean_forwards, vehicle::lean_aside}) set(test, lean, one, any_speed(test, 1000));
    set(test, vehicle::tipping_force, one, test.chance(40) ? any_speed(test, 800) : 0);
    const bool turns = test.chance(60);
    for (u32 i = 0; i < 3; i++) {
        test.set16(vehicle::turning_force.at(one, i), turns ? any_speed(test, 800) : 0);
        test.set16(vehicle::force.at(one, i), any_speed(test, 1500));
    }
    if (test.chance(30)) set(test, vehicle_type::wheels, type, 1 + test.random(vehicle::MOST_WHEELS));
    const s32 fastest = test.chance(80) ? 6000 : 32000;   // flung about, two wheels part faster than 16 bits hold
    for (u32 wheel = 0; wheel < vehicle::MOST_WHEELS; wheel++) {
        const u32 place = vehicle::wheel_place(one, wheel), speed = vehicle::wheel_speed(one, wheel);
        test.set16(place + 2, mem_read16(place + 2) + any_speed(test, 60));
        for (u32 i = 0; i < 3; i++) test.set16(speed + 2 * i, any_speed(test, test.chance(50) ? 300 : fastest));
        test.set16(vehicle::wheel_drive.at(one, wheel), any_speed(test, 900));
        test.set16(vehicle::wheel_angle.at(one, wheel), test.random(4096));
        test.set16(vehicle::wheel_flags.at(one, wheel), test.random(8));
    }
    if (test.chance(30)) {                                  // somewhere else on the map, where the ground may be steep
        const u32 x = any_speed(test, MAP_HX - 2000), z = any_speed(test, MAP_HZ - 2000);
        for (u32 wheel = 0; wheel < vehicle::MOST_WHEELS; wheel++) {
            const u32 place = vehicle::wheel_place(one, wheel);
            test.set16(place, mem_read16(place) - (u32)(s32)vehicle::middle(one, 0) + x);
            test.set16(place + 2, (u32)test.random_between(-1500, 500));
            test.set16(place + 4, mem_read16(place + 4) - (u32)(s32)vehicle::middle(one, 2) + z);
        }
        test.set16(vehicle::middle.at(one, 0), x);
        test.set16(vehicle::middle.at(one, 2), z);
    }
    return one;
}
void moving(RoutineCase& test) { any_moving(test); }

void moving_to_make(RoutineCase& test) {
    vehicle_to_make(test);
    for (const u32 one : ai_test::vehicles_in_battle()) give_wheels(test, vehicle::type(one));
    const u32 like = any_vehicle(test);
    if (like && vehicle::weapon(like)) set(test, weapon_type::burst, weapon::type(vehicle::weapon(like)), test.pick({1u, 4u, 2u}));
}
void moving_to_end(RoutineCase& test) {
    if (any_moving(test)) test.argument(1, test.random(4));
}
void moving_with_gun(RoutineCase& test) {
    const u32 one = any_moving(test);
    if (!one) return;
    const u32 type = vehicle::type(one), first = vehicle::weapon(one), second = test.chance(50) ? vehicle::second_weapon(one) : 1;
    set(test, vehicle::second_weapon, one, second);
    set(test, vehicle::weapon_manned, one, test.pick({first, second, 2u}));
    set(test, vehicle_type::weapon_turns, type, test.random(2));
    set(test, vehicle_type::second_weapon_turns, type, test.random(2));
    set(test, vehicle::weapon_facing, one, test.random(4096));
}
void moving_in_its_step(RoutineCase& test) {
    const u32 one = any_moving(test), driver = any_unit(test);
    if (!one || !driver) return;
    set(test, vehicle::driver, one, test.chance(85) ? driver : 0);
    for (const Field<s16>& stick : {unit::pad_x, unit::pad_z}) set(test, stick, driver, test.pick({(u32)-128, (u32)-127, (u32)-126, 0u, 126u, 127u}));
    set(test, unit::buttons_held, driver, test.chance(15) ? unit::LOOK_ABOUT : test.random(2) * unit::DRIVE_BUTTON | test.random(2) * unit::KEEP_FACING);
    set(test, unit::buttons_pressed, driver, test.random(2) * unit::DRIVE_BUTTON);
    set(test, vehicle::moves, one, test.random(3));
    set(test, vehicle::flags, one, test.pick({0u, 0u, (u32)vehicle::STANDS, (u32)vehicle::WRECKED, (u32)vehicle::TIMED}));
    set(test, vehicle::time_left, one, 1 + test.random(2));
    set(test, body::shape, one + vehicle::BODY, test.chance(70) ? body::BOX : test.random(5));
    any_riders(test, one);
}

// ---------------------------------------------------------------- where those that move are, and what they run into
void moving_beyond_edge(RoutineCase& test) {
    const u32 one = any_moving(test);
    if (!one) return;
    for (u32 wheel = 0; wheel < vehicle::MOST_WHEELS; wheel++)
        for (const u32 at : {vehicle::wheel_place(one, wheel), vehicle::wheel_last_place(one, wheel)}) {
            if (test.chance(40)) test.set16(at, any_speed(test, MAP_HX));
            if (test.chance(40)) test.set16(at + 4, any_speed(test, MAP_HZ));
        }
}
void moving_that_rests(RoutineCase& test) {
    const u32 one = any_moving(test);
    if (!one) return;
    set(test, vehicle::moves, one, test.random(3));
    set(test, vehicle::still_steps, one, test.random(4));
    set(test, vehicle::wheels_down, one, test.chance(90));
    set(test, vehicle::driver, one, test.chance(50) ? any_unit(test) : 0);
    set(test, vehicle::controls, one, test.chance(70) ? test.random(2) * vehicle::HAND_BRAKE : test.random(256));
    if (test.chance(20)) set(test, vehicle::number, one, vehicle::FLINGS_CRATES);
    test.set16(vehicle::turn.at(one, 4), (u32)test.random_between(2990, 4096));
    for (u32 wheel = 0; wheel < vehicle::MOST_WHEELS; wheel++)
        for (u32 i = 0; i < 3; i++) test.set16(vehicle::wheel_speed(one, wheel) + 2 * i, any_speed(test, test.chance(97) ? 100 : 120));
}
// how much memory of nobody's a case may write in
u32 spare_memory() { return last_place(); }

void any_rotation(RoutineCase& test) {
    const u32 one = any_moving(test);
    if (!one) return;
    const u32 matrix = spare_memory();
    for (u32 i = 0; i < 9; i++) test.set16(matrix + 2 * i, any_speed(test, 4096));
    test.argument(1, matrix);
    test.argument(2, matrix + 32);
}
void moving_with_wheels_marked(RoutineCase& test) {
    const u32 one = any_moving(test);
    if (!one) return;
    for (u32 wheel = 0; wheel < vehicle::MOST_WHEELS; wheel++) {
        test.set16(vehicle::wheel_flags.at(one, wheel), test.chance(70) ? vehicle::ON_STEEP : test.random(8));
        if (test.chance(50)) test.set16(vehicle_type::wheel_at(vehicle::type(one), wheel) + 6, test.random(16));
    }
    for (u32 i = 0; i < 4; i++) test.argument(1 + i, spare_memory() + i);
}
void moving_and_place(RoutineCase& test) {
    any_moving(test);
    test.argument(2, spare_memory());
}
void moving_that_shoots(RoutineCase& test) {
    const u32 one = any_moving(test);
    if (!one) return;
    set(test, vehicle::kick, one, test.chance(85) ? any_speed(test, 3000) : 0);
    set(test, vehicle_type::gun_part, vehicle::type(one), test.chance(90) ? 1 : (u32)-1);
    set(test, vehicle_type::gunner_seat, vehicle::type(one), test.random(4));
    if (test.chance(90)) set(test, vehicle::weapon_manned, one, vehicle::weapon(one));
    for (u32 seat = 0; seat < 4; seat++) test.set16(vehicle::seat_facing.at(one, seat), any_angle(test));
}
void moving_to_push(RoutineCase& test) {
    if (!any_moving(test)) return;
    const u32 push = spare_memory(), from = push + 8;
    for (u32 i = 0; i < 3; i++) {
        test.set16(push + 2 * i, any_speed(test, 3000));
        test.set16(from + 2 * i, any_speed(test, 400));
    }
    test.argument(1, push);
    test.argument(2, from);
}
void moving_in_a_tangle(RoutineCase& test) {
    const u32 one = any_moving(test);
    if (!one) return;
    set(test, vehicle::wheels, one, test.chance(90) ? 5 : 4);
    if (test.chance(50)) return;
    const u32 which = test.random(4);
    for (const u32 along : {0u, 4u}) test.set16(vehicle::wheel_place(one, which) + along, mem_read16(vehicle::wheel_place(one, which) + along) + any_speed(test, 900));
}

void move_to(RoutineCase& test, u32 one, u32 x, u32 z) {
    const u32 from_x = (u32)(s32)thing::x(one), from_z = (u32)(s32)thing::z(one);
    const auto shift = [&](u32 at) {
        test.set16(at, mem_read16(at) - from_x + x);
        test.set16(at + 4, mem_read16(at + 4) - from_z + z);
    };
    shift(one + vehicle::POSITION);
    shift(vehicle::middle.at(one, 0));
    for (u32 wheel = 0; wheel < vehicle::MOST_WHEELS; wheel++) {
        shift(vehicle::wheel_place(one, wheel));
        shift(vehicle::wheel_last_place(one, wheel));
    }
}
void any_velocity(RoutineCase& test, u32 one) {
    for (u32 i = 0; i < 3; i++) test.set16(one + vehicle::VELOCITY + 2 * i, any_speed(test, 4000));
}
// a vehicle on top of a unit, a crate, another vehicle or some scenery
void moving_into_things(RoutineCase& test) {
    const u32 one = any_moving(test);
    if (!one) return;
    set(test, vehicle::number, one, test.chance(8) ? vehicles_ours::BOSS : 1);
    set(test, vehicle::driver, one, test.chance(50) ? any_unit(test) : 0);
    test.set16(vehicle::pace.at(one), any_speed(test, 200));
    test.set16(vehicle::lowest.at(one), (u32)(thing::y(one) + test.random_between(-900, 300)));
    any_velocity(test, one);
    test.set32(ra(0x8004D8DCu), test.chance(20));           // a base can't be lost
    const u32 what = test.random(4);
    const std::vector<u32> scenery_there = ai_test::some_scenery(test);
    const u32 other = what == 0 ? any_unit(test) : what == 1 ? any_crate(test) : what == 2 || scenery_there.empty() ? any_vehicle(test) : test.pick(scenery_there);
    if (!other || other == one) return;
    any_velocity(test, other);
    if (what == 0) {
        if (test.chance(40)) set(test, unit_type::number, unit::type(other), test.pick({5u, 39u}));
    } else if (what == 1) {
        set(test, crate::holder, other, test.chance(10) ? any_unit(test) : 0);
        if (test.chance(30)) set(test, crate::flags, other, crate::BLACK);
        if (test.chance(40)) set(test, crate::on_pad, other, test.chance(70) ? 0 : crate::NO_PAD);
    } else if (what == 2) {
        test.set16(vehicle::lowest.at(other), (u32)(thing::y(other) + test.random_between(-900, 300)));
    }
    const u32 its_body = other + thing::BODY;
    move_to(test, one, (u32)(body::x(its_body) + test.random_between(-500, 500)), (u32)(body::z(its_body) + test.random_between(-500, 500)));
    test.set16(thing::y.at(one), (u32)(thing::y(other) + test.random_between(-100, 100)));
}

// ---------------------------------------------------------------- each species that moves
// how fast it goes, near the speeds where its engine or its brake takes over
void any_driving_speed(RoutineCase& test, u32 one) {
    const u32 type = vehicle::type(one);
    const s32 most = vehicle_type::speed(type) * 64, back = -vehicle_type::reverse_speed(type) * 64, slowing = vehicle_type::slowing(type);
    test.set16(vehicle::driving_speed.at(one), (u32)(test.pick({most, back, slowing, -slowing, 0}) + test.pick({-700, -64, -1, 0, 1, 64, 700})));
}
u32 any_to_steer(RoutineCase& test) {
    const u32 one = any_moving(test);
    if (!one) return 0;
    any_driving_speed(test, one);
    set(test, vehicle::controls, one, test.chance(70) ? test.pick({0u, vehicle::GO, vehicle::GO_BACK}) | test.random(16) * vehicle::PAD_LEFT : test.random(256));
    const s32 most = vehicle_type::most_steering(vehicle::type(one));
    test.set16(vehicle::front_turned.at(one), any_speed(test, test.chance(50) ? 20 : most ? most : 100));
    if (test.chance(20)) {
        set(test, vehicle::number, one, 76);                // the one that does not drive on the ground
        for (u32 wheel = 0; wheel < vehicle::MOST_WHEELS; wheel++) test.set16(vehicle::wheel_flags.at(one, wheel), test.chance(15) ? vehicle::ON_STEEP : 1);
    }
    any_velocity(test, one);
    return one;
}
void moving_to_steer(RoutineCase& test) { any_to_steer(test); }
void bomber_or_other_to_make(RoutineCase& test) {
    moving_to_make(test);
    const u32 TYPES = ra(0x8011A3C0u), SECOND_WEAPON = 81, TYPES_OF_WEAPONS = ra(0x8011A528u);
    const u32 like = any_vehicle(test), armed = any_unit(test);
    if (!like || !armed || test.chance(60)) return;
    test.argument(1, vehicles_ours::BOMBER);
    test.set32(TYPES + 4 * vehicles_ours::BOMBER, vehicle::type(like));
    test.set32(TYPES_OF_WEAPONS + 4 * SECOND_WEAPON, weapon::type(unit::in_hand(armed)));
}
void tracks_that_sound(RoutineCase& test) {
    const u32 one = any_moving(test);
    if (!one) return;
    for (const u32 other : ai_test::vehicles_in_battle())    // any sound that is being played will do
        if (vehicle::engine_sound(other)) set(test, vehicle::engine_sound, one, vehicle::engine_sound(other));
    if (test.chance(15)) set(test, vehicle::engine_sound, one, 0);
    for (u32 side = 0; side < 2; side++) test.set16(tracked::speed.at(one, side), any_speed(test, test.chance(50) ? 9000 : 32000));
}
void moving_that_turns(RoutineCase& test) {
    const u32 one = any_moving(test);
    if (one && test.chance(20)) set(test, vehicle_type::steering, vehicle::type(one), test.random(2));
}

void moving_that_glides(RoutineCase& test) {
    const u32 one = any_to_steer(test);
    if (!one) return;
    const s32 most = vehicle_type::hover_most_turn(vehicle::type(one));
    if (!most) {                                            // no type that glides
        set(test, vehicle_type::hover_most_turn, vehicle::type(one), 100);
        set(test, vehicle_type::hover_turning, vehicle::type(one), 9);
        set(test, vehicle_type::hover_turning_back, vehicle::type(one), 6);
    }
    test.set16(hovering::turns_by.at(one), any_speed(test, test.chance(50) ? 12 : 110));
}

// a vehicle with legs in any of their moves: whatever it is, it has room for them
u32 any_walker(RoutineCase& test) {
    const u32 one = any_moving(test);
    if (!one) return 0;
    for (const walker::Part part : {walker::LEGS, walker::KICKING_LEG}) {
        const u32 move = test.random(11), first = mem_read16(ra(0x80119858u) + 4 * move), last = mem_read16(ra(0x80119858u) + 4 * move + 2);
        test.set32(walker::moves.at(one, part), move);
        test.set16(walker::frame.at(one, part), test.pick({first, last, first + test.random(last - first + 1)}));
        test.set32(walker::goes_on.at(one, part), test.random(2));
        test.set32(walker::forwards.at(one, part), test.random(2));
    }
    set(test, walker::getting_up, one, test.random(5));
    set(test, walker::kicks, one, test.random(2));
    set(test, walker::has_hit, one, test.chance(20));
    set(test, walker::foot_is_out, one, test.random(2));
    set(test, walker::driven_steps, one, test.pick({0u, 0u, 3u, 14u, 15u}));
    set(test, vehicle::driver, one, test.chance(70) ? any_unit(test) : 0);
    return one;
}
void walker_to_end(RoutineCase& test) {
    if (any_walker(test)) test.argument(1, test.random(4));
}
void walker_on_its_way(RoutineCase& test) {
    const u32 one = any_walker(test), driver = test.chance(70) ? any_unit(test) : 0;
    if (!one) return;
    set(test, vehicle::driver, one, driver);
    if (test.chance(50)) test.set32(walker::moves.at(one, walker::LEGS), test.pick({walker::STANDS, walker::SETS_OFF, walker::WALKS, walker::GETS_UP}));
    if (test.chance(40)) test.set16(walker::frame.at(one, walker::LEGS), test.pick({1u, 18u, 20u, 28u, 38u, 48u}));
    if (test.chance(20)) test.set16(walker::frame.at(one, walker::KICKING_LEG), 61);
    if (test.chance(50)) set(test, vehicle::controls, one, test.random(2) * vehicle::HAND_BRAKE);
    if (test.chance(50)) test.set16(vehicle::driving_speed.at(one), test.random(80));
    test.set16(hovering::turns_by.at(one), test.random(14));
    if (driver) set(test, unit::buttons_held, driver, test.random(2) * unit::FIRE_BUTTON);
    test.set32(ra(0x8011989Cu), test.pick({1u, ~0u, 0u}));  // 0 and all bits: the other kick, which the game never comes to
}
void walker_that_begins_a_move(RoutineCase& test) {
    if (!any_walker(test)) return;
    test.argument(1, test.random(11));
    test.argument(2, test.random(2));
    test.argument(3, test.random(2));
    test.argument(4, test.random(2));
}
void walker_that_kicks(RoutineCase& test) {
    const u32 one = any_walker(test);
    if (!one) return;
    if (!vehicle::weapon(one)) return test.skip();          // a walker always has one
    struct { u32 move, from, to; } const KICKS[] = {{6, 60, 65}, {6, 63, 63}, {7, 75, 81}, {9, 117, 121}, {10, 144, 149}};
    const auto& kick = KICKS[test.random(5)];
    if (test.chance(85)) {
        test.set32(walker::moves.at(one, walker::KICKING_LEG), kick.move);
        test.set16(walker::frame.at(one, walker::KICKING_LEG), kick.from + test.random(kick.to - kick.from + 1));
    }
    const u32 near = test.chance(50) ? any_unit(test) : any_vehicle(test);
    for (u32 foot = 0; foot < 3; foot++) {
        const u32 place = one + vehicle::LEG_PLACES + position::SIZE * foot;
        test.set16(place, (u32)(thing::x(near) + test.random_between(-300, 300)));
        test.set16(place + 2, (u32)(thing::y(near) + test.random_between(-1500, 1500)));
        test.set16(place + 4, (u32)(thing::z(near) + test.random_between(-300, 300)));
    }
}
void walker_to_make(RoutineCase& test) {
    moving_to_make(test);
    const u32 like = any_vehicle(test), TYPES = ra(0x8011A3C0u);
    for (const u32 one : ai_test::vehicles_in_battle())
        if (vehicle::number(one) == 26) {                   // the walker, where the battle has one
            test.argument(1, 26);
            return;
        }
    if (like) test.set32(TYPES + 4 * 26, vehicle::type(like));
}

// ---- those that fly: any vehicle, with the numbers of one that does
void moving_that_flies(RoutineCase& test) {
    const u32 one = any_to_steer(test);
    if (!one) return;
    const u32 type = vehicle::type(one);
    if (!vehicle_type::highest(type)) {
        const struct { Field<s16> field; s32 least, most; } NUMBERS[] = {
            {vehicle_type::drag, 20, 200}, {vehicle_type::roll, 300, 700}, {vehicle_type::roll_sharply, 500, 1000}, {vehicle_type::turns_by_roll, 1, 8},
            {vehicle_type::pitch, 200, 500}, {vehicle_type::highest, 2000, 5000}, {vehicle_type::climb, 40, 120},
            {vehicle_type::most_rolling, 20, 60}, {vehicle_type::rolling, 100, 600}, {vehicle_type::most_rolling_back, 20, 60}, {vehicle_type::rolling_back, 100, 600},
            {vehicle_type::most_pitching, 20, 60}, {vehicle_type::pitching, 100, 600}, {vehicle_type::most_pitching_back, 20, 60}, {vehicle_type::pitching_back, 100, 600}};
        for (const auto& number : NUMBERS) set(test, number.field, type, (u32)test.random_between(number.least, number.most));
    }
    set(test, vehicle::wheels_down, one, test.chance(25));
    set(test, vehicle::driver, one, test.chance(80) ? any_unit(test) : 0);
    set(test, vehicle::off_map, one, test.chance(25) ? 1 + test.random(4) : 0);
    set(test, vehicle::facing, one, test.chance(10) ? test.random(4) * 1024 : any_angle(test));
    set(test, vehicle::flags, one, test.pick({0u, (u32)vehicle::RISES, (u32)vehicle::STALLS, 0u}));
    test.set16(vehicle::engine_effort.at(one), test.pick({test.random(4097), 1990 + test.random(20), 990 + test.random(20)}));
    const s32 highest = test.chance(70) ? 3000 : 1000;
    test.set16(vehicle_type::highest.at(type), (u32)highest);
    test.set16(thing::y.at(one), (u32)(thing::y(one) - test.random_between(0, 4000)));
    for (const Field<s16>& lean : {vehicle::lean_forwards, vehicle::lean_aside}) test.set16(lean.at(one), any_speed(test, test.chance(40) ? 20 : 900));
    for (const Field<s16>& speed : {flying::rolls_by, flying::pitches_by}) test.set16(speed.at(one), any_speed(test, test.chance(40) ? 300 : 4000));
    test.set16(vehicle::wheels_out.at(one), test.pick({0u, 100u, 2000u, 4000u, 4096u}));
    test.set16(vehicle::propeller_speed.at(one), test.pick({0u, 2u, 300u, 590u, 600u}));
    if (test.chance(30))                                    // near an edge of the map
        for (u32 wheel = 0; wheel < vehicle::MOST_WHEELS; wheel++) {
            const u32 place = vehicle::wheel_place(one, wheel);
            if (test.chance(30)) test.set16(place, (test.chance(50) ? 1 : -1) * (MAP_HX - test.random(400)));
            if (test.chance(30)) test.set16(place + 4, (test.chance(50) ? 1 : -1) * (MAP_HZ - test.random(400)));
        }
}
void speed_and_angle(RoutineCase& test) {
    test.argument(1, any_speed(test, test.chance(50) ? 500 : 5000));
    test.argument(2, any_speed(test, test.chance(30) ? 13 : 1200));
    test.argument(3, 2 + test.random(600));
    test.argument(4, test.random(70));
}

// ---- the boss: only the battle of its own mission has it, and room for all of its record
u32 any_boss(RoutineCase& test) {
    u32 the_boss = 0;
    for (const u32 one : ai_test::vehicles_in_battle())
        if (vehicle::number(one) == vehicles_ours::BOSS) the_boss = one;
    const std::vector<u32> units = ai_test::units_in_battle();
    if (!the_boss || units.empty()) {
        test.skip();
        return 0;
    }
    test.argument(0, the_boss);
    const u32 its_type = vehicle::type(the_boss), type_of_crew = ra(0x80119B00u) + 4 * 52;
    if (!mem_read32(type_of_crew)) test.set32(type_of_crew, unit::type(units[0]));
    const auto maybe = [&](u32 percent) { return test.chance(percent) ? test.pick(units) : 0; };
    set(test, boss::has_crew, the_boss, test.random(2));
    set(test, boss::crew_waits, the_boss, (u32)test.random_between(-1, 2));
    set(test, boss::flung_steps, the_boss, (u32)test.random_between(-1, 2));
    set(test, boss::draws_since, the_boss, mem_read32(ra(0x800BDF9Cu)) - test.pick({0u, 400u, 401u, 1500u, 2500u, 2501u, 4000u}));
    set(test, boss::can_be_mended, the_boss, test.chance(70));
    set(test, boss::goes_for_prey, the_boss, test.random(2));
    set(test, boss::caught, the_boss, maybe(35));
    set(test, boss::prey, the_boss, maybe(35));
    set(test, boss::leaping, the_boss, test.random(3));
    set(test, boss::leap_done, the_boss, test.pick({0u, 25u, test.random(256), 230u + test.random(30), 740u + test.random(40), test.random(1024), 1000u, 1023u, 1024u, 1025u}));
    set(test, boss::leap_step, the_boss, 25);
    set(test, boss::life_store, the_boss, test.random(70));
    set(test, vehicle::life, the_boss, 1800);
    test.set16(thing::hurt.at(the_boss), test.pick({0u, 1700u, 1790u, 1800u, 1801u, 1800u}));
    set(test, vehicle::flags, the_boss, test.chance(20) ? vehicle::TIMED : 0);
    set(test, vehicle::driver, the_boss, maybe(70));
    set(test, vehicle::wheels_down, the_boss, test.random(3));
    set(test, vehicle::controls, the_boss, test.random(256));
    set(test, vehicle::driving_speed, the_boss, test.random(100));
    set(test, hovering::turns_by, the_boss, test.random(14));
    for (u32 seat = 0; seat < vehicle_type::seats(its_type); seat++)
        if (test.chance(50)) test.set32(vehicle::seats.at(the_boss, seat), test.chance(60) && seat < units.size() ? units[seat] : 0);
    for (const walker::Part part : {walker::LEGS, walker::KICKING_LEG}) {
        const u32 move = test.chance(30) ? (u32)walker::KICK_3 : test.random(11), frames = ra(0x80119858u) + 4 * move;
        const u32 first = mem_read16(frames), last = mem_read16(frames + 2);
        test.set32(boss::moves.at(the_boss, part), move);
        test.set16(boss::frame.at(the_boss, part), test.pick({first, last, last, first + test.random(last - first + 1)}));
        test.set32(boss::goes_on.at(the_boss, part), test.random(2));
        test.set32(boss::forwards.at(the_boss, part), test.random(2));
    }
    const auto legs_do = [&](u32 move, u32 frame) {
        test.set32(boss::moves.at(the_boss, walker::LEGS), move);
        test.set16(boss::frame.at(the_boss, walker::LEGS), frame);
    };
    if (test.chance(50)) legs_do(test.pick({walker::STANDS, walker::SETS_OFF, walker::WALKS, walker::GETS_UP}), test.pick({1u, 18u, 20u, 20u, 28u, 38u, 48u}));
    set(test, boss::driven_steps, the_boss, test.pick({0u, 0u, 3u, 14u, 15u}));
    test.set32(ra(0x801198D4u), test.random(3));             // what its crew has to say
    test.set32(ra(0x801198D0u), test.random(2));
    test.set16(ra(0x801198CCu), test.random(5));
    return the_boss;
}
void a_boss(RoutineCase& test) { any_boss(test); }
void boss_to_end(RoutineCase& test) {
    if (any_boss(test)) test.argument(1, test.random(4));
}
void boss_to_make(RoutineCase& test) {
    if (!any_boss(test)) return;
    test.argument(0, last_place());
    test.argument(1, vehicles_ours::BOSS);
    test.argument(2, somewhere(test));
}
void any_players(RoutineCase& test, u32 percent) {
    for (const u32 one : ai_test::units_in_battle()) set(test, unit::control, one, test.chance(percent) ? unit::BY_PLAYER : unit::BY_COMPUTER);
}
void boss_and_crew(RoutineCase& test) {
    const u32 the_boss = any_boss(test);
    if (!the_boss) return;
    any_players(test, 15);
    const bool all_in = test.chance(20);
    const u32 catcher = any_unit(test), caught = any_unit(test);      // one alone: a round of them has no end in the game
    for (const u32 one : ai_test::units_in_battle()) {
        set(test, unit::vehicle, one, all_in || test.chance(20) ? the_boss : 0);
        set(test, unit::grabbed, one, one == catcher && caught != catcher ? caught : 0);
        if (test.chance(20)) set(test, unit::carries, one, any_crate(test));
        if (test.chance(70)) continue;
        for (u32 i = 0; i < 3; i++)                          // near the first seat
            test.set16(one + unit::POSITION + 2 * i, mem_read16(vehicle::seat_place(the_boss, 0) + 2 * i) + test.random(400));
    }
}
void boss_and_unit(RoutineCase& test) {
    const u32 the_boss = any_boss(test), one = any_unit(test);
    if (!the_boss) return;
    if (test.chance(30)) set(test, boss::caught, the_boss, one);
    if (test.chance(50)) set(test, boss::prey, the_boss, test.chance(50) ? one : 0);
    test.argument(1, one);
}
void boss_and_place(RoutineCase& test) {
    const u32 the_boss = any_boss(test);
    if (!the_boss) return;
    const u32 to = somewhere(test);
    if (test.chance(40)) {
        test.set16(to, (u32)(thing::x(the_boss) + test.random_between(-1500, 1500)));
        test.set16(to + 4, (u32)(thing::z(the_boss) + test.random_between(-1500, 1500)));
    }
    test.argument(1, to);
}
void boss_that_leaps(RoutineCase& test) {
    const u32 the_boss = any_boss(test);
    if (!the_boss) return;
    if (test.chance(60)) set(test, boss::leaping, the_boss, 1);
    for (const Fields<s16>& place : {boss::leaps_from, boss::leaps_to})
        for (u32 i = 0; i < 3; i++) test.set16(place.at(the_boss, i), (u32)(i == 1 ? test.random_between(-3000, 500) : test.random_between(-9000, 9000)));
    const u32 prey = any_unit(test), its_body = the_boss + vehicle::BODY;
    set(test, boss::prey, the_boss, test.chance(65) ? prey : 0);
    if (test.chance(20)) set(test, unit::effect_flags, prey, unit::TELEPORTS);
    if (test.chance(50)) return;                             // or right under it, or beside
    test.set16(thing::x.at(prey), (u32)(body::x(its_body) + test.random_between(-500, 500)));
    test.set16(thing::y.at(prey), (u32)(body::y(its_body) + test.random_between(-300, 900)));
    test.set16(thing::z.at(prey), (u32)(body::z(its_body) + test.random_between(-500, 500)));
}
// One zone of the mission, over the whole map, that heals the crew, or does something else, or is for others
void boss_to_mend(RoutineCase& test) {
    const u32 SENSORS = mem_read32(ra(0x8011A37Cu));
    if (!any_boss(test) || !SENSORS || test.chance(20)) return;
    set(test, sensor::mode, SENSORS, test.chance(85) ? sensor::HEALTH_ZONE : sensor::TEMPERATURE_ZONE);
    set(test, sensor::zone_count, SENSORS, 1);
    test.set16(sensor::on.at(SENSORS), test.pick({1u, 1u, ~0u, 0u}));
    set(test, sensor::types_listed, SENSORS, test.chance(80) ? 0 : 1);
    set(test, sensor::strength, SENSORS, test.random(400));
    const bool here = test.chance(80);
    for (const Fields<s16>& side : {sensor::zone_left, sensor::zone_top}) test.set16(side.at(SENSORS, 0), here ? (u32)-1000 : 1000);
    for (const Fields<s16>& side : {sensor::zone_right, sensor::zone_bottom}) test.set16(side.at(SENSORS, 0), 1000);
}
void boss_and_words(RoutineCase& test) {
    if (!any_boss(test)) return;
    any_players(test, 20);
    if (test.chance(40)) test.set32(ra(0x800BD168u), test.chance(50) ? any_unit(test) : 0);
    test.argument(1, 61 + test.random(8));
}
void boss_that_begins_a_move(RoutineCase& test) {
    if (!any_boss(test)) return;
    test.argument(1, test.random(11));
    test.argument(2, test.random(2));
    test.argument(3, test.random(2));
    test.argument(4, test.random(2));
}

const RoutineTests tests("vehicles", {
    {"create", ra(0x800F23F4u), vehicles_ours::create, ANSWERS, vehicle_to_create},
    {"take_place", ra(0x800F2768u), vehicles_ours::take_place, ANSWERS, any_count},
    {"make", ra(0x800F2B34u), vehicles_ours::make, ANSWERS, vehicle_to_make},
    {"give_place_back", ra(0x800F2740u), vehicles_ours::give_place_back, NO_ANSWER, a_vehicle},
    {"end", ra(0x800F2F80u), vehicles_ours::end, NO_ANSWER, vehicle_to_end},
    {"leave_battle", ra(0x800F31A8u), vehicles_ours::leave_battle, NO_ANSWER, a_vehicle},
    {"forget", ra(0x800F30F8u), vehicles_ours::forget, NO_ANSWER, vehicle_and_unit},
    {"step_all", ra(0x800F25ECu), vehicles_ours::step_all, NO_ANSWER, any_count},
    {"nearest", ra(0x800F27D0u), vehicles_ours::nearest, ANSWERS, place_and_vehicle},
    {"nearest_of_species", ra(0x800F28A8u), vehicles_ours::nearest_of_species, ANSWERS, place_and_species},
    {"is_there_one", ra(0x800F29ECu), vehicles_ours::is_there_one, ANSWERS, a_number},
    {"which_seat", ra(0x800F3170u), vehicles_ours::which_seat, ANSWERS, vehicle_and_unit},
    {"which_crate", ra(0x800F57C4u), vehicles_ours::which_crate, ANSWERS, vehicle_and_crate},
    {"taken_seats", ra(0x800F5A38u), vehicles_ours::taken_seats, ANSWERS, vehicle_with_seats},
    {"empty_seats", ra(0x800F5B70u), vehicles_ours::empty_seats, ANSWERS, vehicle_with_seats},
    {"hidden_from", ra(0x800F5A84u), vehicles_ours::hidden_from, ANSWERS, vehicle_and_who_looks},
    {"friction", ra(0x800F5B5Cu), vehicles_ours::friction, ANSWERS, a_vehicle},
    {"tell_kind", ra(0x800F5B4Cu), vehicles_ours::tell_kind, ANSWERS, a_vehicle},
    {"tell_sort", ra(0x800F5B54u), vehicles_ours::tell_sort, ANSWERS, a_vehicle},
    {"before_steps", ra(0x800FB28Cu), vehicles_ours::before_steps, NO_ANSWER, a_vehicle},
    {"does_nothing", ra(0x800F5BBCu), vehicles_ours::does_nothing, NO_ANSWER, a_vehicle},
    {"seat_taken", ra(0x800F3914u), vehicles_ours::seat_taken, NO_ANSWER, unit_that_gets_in},
    {"seat_left", ra(0x800F3AF4u), vehicles_ours::seat_left, NO_ANSWER, unit_that_gets_out},
    {"place_seats", ra(0x800F3BC8u), vehicles_ours::place_seats, NO_ANSWER, vehicle_with_places},
    {"place_riders", ra(0x800F41ECu), vehicles_ours::place_riders, NO_ANSWER, any_crew},
    {"half_round", ra(0x800F49A8u), vehicles_ours::half_round, ANSWERS, angle_to_halve},
    {"can_look", ra(0x800F4A18u), vehicles_ours::can_look, ANSWERS, vehicle_and_angle},
    {"pick_up", ra(0x800F56C0u), vehicles_ours::pick_up, ANSWERS, crate_to_pick_up},
    {"drop_crates", ra(0x800F5808u), vehicles_ours::drop_crates, NO_ANSWER, crates_to_drop},
    {"step_gun", ra(0x800F4A90u), vehicles_ours::step_gun, NO_ANSWER, gun_to_step},
    {"begin_to_shoot", ra(0x800F4D78u), vehicles_ours::begin_to_shoot, NO_ANSWER, gunner_and_vehicle},
    {"stop_shooting", ra(0x800F4DDCu), vehicles_ours::stop_shooting, NO_ANSWER, gunner_and_vehicle},
    {"step_weapons", ra(0x800F4E28u), vehicles_ours::step_weapons, NO_ANSWER, vehicle_to_shoot},
    {"step_sounds", ra(0x800F5880u), vehicles_ours::step_sounds, NO_ANSWER, vehicle_that_sounds},
    {"sound_of_turning", ra(0x800F59E4u), vehicles_ours::sound_of_turning, NO_ANSWER, vehicle_that_sounds},
    {"step", ra(0x800F31C8u), vehicles_ours::step, ANSWERS, vehicle_in_its_step},
    {"blow_up", ra(0x800F3440u), vehicles_ours::blow_up, NO_ANSWER, vehicle_to_blow_up},
    {"set_length_to_one", ra(0x800F3854u), vehicles_ours::set_length_to_one, NO_ANSWER, direction_of_words},
    {"smoke", ra(0x800F50ECu), vehicles_ours::smoke, NO_ANSWER, vehicle_that_smokes},
    {"is_hit", ra(0x800F5288u), vehicles_ours::is_hit, NO_ANSWER, vehicle_and_what_hits},
    {"sound_of_engine", ra(0x800F5908u), vehicles_ours::sound_of_engine, NO_ANSWER, vehicle_with_engine},
    {"make_turret", ra(0x800FF084u), vehicles_ours::make_turret, ANSWERS, turret_to_make},
    {"end_turret", ra(0x800FF130u), vehicles_ours::end_turret, NO_ANSWER, turret_to_end},
    {"turret_forgets", ra(0x800FF45Cu), vehicles_ours::turret_forgets, NO_ANSWER, turret_and_thing},
    {"turret_is_hit", ra(0x800FED48u), vehicles_ours::turret_is_hit, NO_ANSWER, turret_and_what_hits},
    {"nearest_enemy", ra(0x800FED94u), vehicles_ours::nearest_enemy, ANSWERS, turret_and_team},
    {"step_turret", ra(0x800FF184u), vehicles_ours::step_turret, ANSWERS, turret_in_its_step},
    {"steer_turret", ra(0x800FF4A4u), vehicles_ours::steer_turret, NO_ANSWER, turret_that_steers},
    {"make_moving", ra(0x800F75DCu), vehicles_ours::make_moving, ANSWERS, moving_to_make},
    {"end_moving", ra(0x800F77F8u), vehicles_ours::end_moving, NO_ANSWER, moving_to_end},
    {"step_moving", ra(0x800F784Cu), vehicles_ours::step_moving, ANSWERS, moving_in_its_step},
    {"turn_gun", ra(0x800F7E60u), vehicles_ours::turn_gun, NO_ANSWER, moving_with_gun},
    {"move_wheels", ra(0x800F8190u), vehicles_ours::move_wheels, NO_ANSWER, moving},
    {"stay_on_ground", ra(0x800F8C48u), vehicles_ours::stay_on_ground, NO_ANSWER, moving},
    {"find_turn", ra(0x800F92C8u), vehicles_ours::find_turn, NO_ANSWER, moving},
    {"find_axes", ra(0x800F94ECu), vehicles_ours::find_axes, NO_ANSWER, moving},
    {"find_axes_of_walker", ra(0x800FE254u), vehicles_ours::find_axes_of_walker, NO_ANSWER, moving},
    {"find_axes_of_boss", ra(0x80102C80u), vehicles_ours::find_axes_of_walker, NO_ANSWER, moving},
    {"fall_asleep", ra(0x800F9774u), vehicles_ours::fall_asleep, NO_ANSWER, moving_that_rests},
    {"stay_on_map", ra(0x800F98ECu), vehicles_ours::stay_on_map, NO_ANSWER, moving_beyond_edge},
    {"angles_of_turn", ra(0x800F9B1Cu), vehicles_ours::angles_of_turn, NO_ANSWER, any_rotation},
    {"trail_of_wheels", ra(0x800FAB40u), vehicles_ours::trail_of_wheels, NO_ANSWER, moving},
    {"middle_of_front", ra(0x800FAC88u), vehicles_ours::middle_of_front, NO_ANSWER, moving_and_place},
    {"count_steep_wheels", ra(0x800FACECu), vehicles_ours::count_steep_wheels, NO_ANSWER, moving_with_wheels_marked},
    {"kick_back", ra(0x800FB354u), vehicles_ours::kick_back, NO_ANSWER, moving_that_shoots},
    {"push_all", ra(0x800FB4ECu), vehicles_ours::push_all, NO_ANSWER, moving_to_push},
    {"untangle", ra(0x800FB6C8u), vehicles_ours::untangle, NO_ANSWER, moving_in_a_tangle},
    {"stay_off_things", ra(0x800F9F00u), vehicles_ours::stay_off_things, NO_ANSWER, moving_into_things},
    {"make_four_wheels", ra(0x800FBA64u), vehicles_ours::make_four_wheels, ANSWERS, moving_to_make},
    {"end_four_wheels", ra(0x800FBAC8u), vehicles_ours::end_four_wheels, NO_ANSWER, moving_to_end},
    {"steer_four_wheels", ra(0x800FBB1Cu), vehicles_ours::steer_four_wheels, NO_ANSWER, moving_to_steer},
    {"turn_radius_of_wheels", ra(0x800FBE34u), vehicles_ours::turn_radius_of_wheels, NO_ANSWER, moving},
    {"make_two_wheels", ra(0x800FBE84u), vehicles_ours::make_two_wheels, ANSWERS, moving_to_make},
    {"end_two_wheels", ra(0x800FBED8u), vehicles_ours::end_two_wheels, NO_ANSWER, moving_to_end},
    {"steer_two_wheels", ra(0x800FBF2Cu), vehicles_ours::steer_two_wheels, NO_ANSWER, moving_to_steer},
    {"find_axes_of_two_wheels", ra(0x800FBF5Cu), vehicles_ours::find_axes_of_two_wheels, NO_ANSWER, moving},
    {"make_tracked", ra(0x800FC0A0u), vehicles_ours::make_tracked, ANSWERS, bomber_or_other_to_make},
    {"end_tracked", ra(0x800FC174u), vehicles_ours::end_tracked, NO_ANSWER, moving_to_end},
    {"steer_tracks", ra(0x800FC1C8u), vehicles_ours::steer_tracks, NO_ANSWER, moving_to_steer},
    {"turn_radius_of_tracks", ra(0x800FC520u), vehicles_ours::turn_radius_of_tracks, NO_ANSWER, moving_that_turns},
    {"sound_of_tracks", ra(0x800FC5B0u), vehicles_ours::sound_of_tracks, NO_ANSWER, tracks_that_sound},
    {"make_hover", ra(0x800FDAB8u), vehicles_ours::make_hover, ANSWERS, moving_to_make},
    {"end_hover", ra(0x800FDB08u), vehicles_ours::end_hover, NO_ANSWER, moving_to_end},
    {"steer_hover", ra(0x800FDB5Cu), vehicles_ours::steer_hover, NO_ANSWER, moving_that_glides},
    {"stop_turning", ra(0x800FDDD0u), vehicles_ours::stop_turning, NO_ANSWER, moving_that_glides},
    {"make_saucer", ra(0x800FD818u), vehicles_ours::make_saucer, ANSWERS, moving_to_make},
    {"end_saucer", ra(0x800FD8A0u), vehicles_ours::end_saucer, NO_ANSWER, moving_to_end},
    {"steer_saucer", ra(0x800FD8F4u), vehicles_ours::steer_saucer, NO_ANSWER, moving_that_glides},
    {"float_over_ground", ra(0x800FDA00u), vehicles_ours::float_over_ground, NO_ANSWER, moving_that_glides},
    {"make_walker", ra(0x800FDFECu), vehicles_ours::make_walker, ANSWERS, walker_to_make},
    {"end_walker", ra(0x800FE1ACu), vehicles_ours::end_walker, NO_ANSWER, walker_to_end},
    {"steer_walker", ra(0x800FE214u), vehicles_ours::steer_walker, NO_ANSWER, moving_that_glides},
    {"walker_stays_on_ground", ra(0x800FE234u), vehicles_ours::walker_stays_on_ground, NO_ANSWER, moving},
    {"move_legs", ra(0x800FE49Cu), vehicles_ours::move_legs, NO_ANSWER, walker_on_its_way},
    {"begin_move", ra(0x800FE7C8u), vehicles_ours::begin_move, NO_ANSWER, walker_that_begins_a_move},
    {"step_moves", ra(0x800FE85Cu), vehicles_ours::step_moves, NO_ANSWER, walker_on_its_way},
    {"step_kick", ra(0x800FEA10u), vehicles_ours::step_kick, NO_ANSWER, walker_that_kicks},
    {"make_aeroplane", ra(0x800FC720u), vehicles_ours::make_aeroplane, ANSWERS, moving_to_make},
    {"end_aeroplane", ra(0x800FC7F8u), vehicles_ours::end_aeroplane, NO_ANSWER, moving_to_end},
    {"steer_aeroplane", ra(0x800FC84Cu), vehicles_ours::steer_aeroplane, NO_ANSWER, moving_that_flies},
    {"fly_aeroplane", ra(0x800FC988u), vehicles_ours::fly_aeroplane, NO_ANSWER, moving_that_flies},
    {"move_parts_of_aeroplane", ra(0x800FD204u), vehicles_ours::move_parts_of_aeroplane, NO_ANSWER, moving_that_flies},
    {"come_back", ra(0x800FD66Cu), vehicles_ours::come_back, NO_ANSWER, moving_that_flies},
    {"make_helicopter", ra(0x800FFAECu), vehicles_ours::make_helicopter, ANSWERS, moving_to_make},
    {"end_helicopter", ra(0x800FFBA0u), vehicles_ours::end_helicopter, NO_ANSWER, moving_to_end},
    {"steer_helicopter", ra(0x800FFBF4u), vehicles_ours::steer_helicopter, NO_ANSWER, moving_that_flies},
    {"fly_helicopter", ra(0x800FFD38u), vehicles_ours::fly_helicopter, NO_ANSWER, moving_that_flies},
    {"move_parts_of_helicopter", ra(0x801008F4u), vehicles_ours::move_parts_of_helicopter, NO_ANSWER, moving_that_flies},
    {"come_back_slowly", ra(0x80100CF0u), vehicles_ours::come_back_slowly, NO_ANSWER, moving_that_flies},
    {"stop_turning_in_air", ra(0x800FD308u), vehicles_ours::stop_turning_in_air, NO_ANSWER, moving_that_flies},
    {"stop_turning_in_air_2", ra(0x8010098Cu), vehicles_ours::stop_turning_in_air, NO_ANSWER, moving_that_flies},
    {"look_for_edge", ra(0x800FD574u), vehicles_ours::look_for_edge, NO_ANSWER, moving_that_flies},
    {"look_for_edge_2", ra(0x80100BF8u), vehicles_ours::look_for_edge, NO_ANSWER, moving_that_flies},
    {"turn_radius_in_air", ra(0x800FD724u), vehicles_ours::turn_radius_in_air, NO_ANSWER, moving_that_flies},
    {"turn_radius_in_air_2", ra(0x80100DA8u), vehicles_ours::turn_radius_in_air, NO_ANSWER, moving_that_flies},
    {"speed_to_lean", ra(0x800F5BD4u), vehicles_ours::speed_to_lean, ANSWERS, speed_and_angle},
    {"make_boss", ra(0x80100E68u), vehicles_ours::make_boss, ANSWERS, boss_to_make},
    {"end_boss", ra(0x80101030u), vehicles_ours::end_boss, NO_ANSWER, boss_to_end},
    {"crew_gets_in", ra(0x80101124u), vehicles_ours::crew_gets_in, ANSWERS, boss_and_crew},
    {"throw_crew_out", ra(0x80101328u), vehicles_ours::throw_crew_out, NO_ANSWER, a_boss},
    {"fling_crew", ra(0x801015A8u), vehicles_ours::fling_crew, NO_ANSWER, boss_and_crew},
    {"step_boss", ra(0x80101688u), vehicles_ours::step_boss, ANSWERS, boss_that_leaps},
    {"move_legs_of_boss", ra(0x801018E8u), vehicles_ours::move_legs_of_boss, NO_ANSWER, a_boss},
    {"begin_move_of_boss", ra(0x80101B30u), vehicles_ours::begin_move_of_boss, NO_ANSWER, boss_that_begins_a_move},
    {"step_legs_of_boss", ra(0x80101BC4u), vehicles_ours::step_legs_of_boss, NO_ANSWER, a_boss},
    {"boss_forgets", ra(0x80101F34u), vehicles_ours::boss_forgets, NO_ANSWER, boss_and_unit},
    {"leap", ra(0x80101F7Cu), vehicles_ours::leap, NO_ANSWER, boss_and_place},
    {"leap_at_unit", ra(0x801020FCu), vehicles_ours::leap_at_unit, NO_ANSWER, boss_and_unit},
    {"step_leap", ra(0x80102168u), vehicles_ours::step_leap, NO_ANSWER, boss_that_leaps},
    {"mend", ra(0x801028B0u), vehicles_ours::mend, NO_ANSWER, boss_to_mend},
    {"throw_caught", ra(0x80102A50u), vehicles_ours::throw_caught, NO_ANSWER, a_boss},
    {"announce", ra(0x80102ED4u), vehicles_ours::announce, NO_ANSWER, a_boss},
    {"who_tells", ra(0x80102EF0u), vehicles_ours::who_tells, ANSWERS, boss_and_crew},
    {"tell_of_boss", ra(0x80102F48u), vehicles_ours::tell_of_boss, NO_ANSWER, boss_and_words},
});

}
