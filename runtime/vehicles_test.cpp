// vehicles_test.cpp - test harness: the cases on which the routines of vehicles_*.cpp are compared with the game's own
// (routine_test.h). They take the vehicles and turrets of the battle, or make one in the last place of the list, which a
// battle does not come to.
#include "ai_test.h"
#include "region.h"
#include "routine_test.h"
#include "vehicles.h"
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
    if (test.chance(50)) set(test, vehicle_type::species, vehicle::type(like), 1 + test.random(13));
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
        if (test.chance(30)) set(test, vehicle::word_564, other, 1);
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
    if (const u32 its_toy = vehicle_type::toy(vehicle::type(one))) set(test, toy::name_shown, its_toy, test.random(2));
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
    test.set32(one + 1820, test.chance(15));             // the boss is busy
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

const RoutineTests tests(OURS_VEHICLES, {
    {"create", ra(0x800F23F4u), ANSWERS, vehicle_to_create},
    {"take_place", ra(0x800F2768u), ANSWERS, any_count},
    {"make", ra(0x800F2B34u), ANSWERS, vehicle_to_make},
    {"give_place_back", ra(0x800F2740u), NO_ANSWER, a_vehicle},
    {"end", ra(0x800F2F80u), NO_ANSWER, vehicle_to_end},
    {"leave_battle", ra(0x800F31A8u), NO_ANSWER, a_vehicle},
    {"forget", ra(0x800F30F8u), NO_ANSWER, vehicle_and_unit},
    {"step_all", ra(0x800F25ECu), NO_ANSWER, any_count},
    {"nearest", ra(0x800F27D0u), ANSWERS, place_and_vehicle},
    {"nearest_of_species", ra(0x800F28A8u), ANSWERS, place_and_species},
    {"is_there_one", ra(0x800F29ECu), ANSWERS, a_number},
    {"which_seat", ra(0x800F3170u), ANSWERS, vehicle_and_unit},
    {"which_crate", ra(0x800F57C4u), ANSWERS, vehicle_and_crate},
    {"taken_seats", ra(0x800F5A38u), ANSWERS, vehicle_with_seats},
    {"empty_seats", ra(0x800F5B70u), ANSWERS, vehicle_with_seats},
    {"hidden_from", ra(0x800F5A84u), ANSWERS, vehicle_and_who_looks},
    {"friction", ra(0x800F5B5Cu), ANSWERS, a_vehicle},
    {"seat_taken", ra(0x800F3914u), NO_ANSWER, unit_that_gets_in},
    {"seat_left", ra(0x800F3AF4u), NO_ANSWER, unit_that_gets_out},
    {"place_seats", ra(0x800F3BC8u), NO_ANSWER, vehicle_with_places},
    {"place_riders", ra(0x800F41ECu), NO_ANSWER, any_crew},
    {"half_round", ra(0x800F49A8u), ANSWERS, angle_to_halve},
    {"can_look", ra(0x800F4A18u), ANSWERS, vehicle_and_angle},
    {"pick_up", ra(0x800F56C0u), ANSWERS, crate_to_pick_up},
    {"drop_crates", ra(0x800F5808u), NO_ANSWER, crates_to_drop},
    {"step_gun", ra(0x800F4A90u), NO_ANSWER, gun_to_step},
    {"begin_to_shoot", ra(0x800F4D78u), NO_ANSWER, gunner_and_vehicle},
    {"stop_shooting", ra(0x800F4DDCu), NO_ANSWER, gunner_and_vehicle},
    {"step_weapons", ra(0x800F4E28u), NO_ANSWER, vehicle_to_shoot},
    {"step_sounds", ra(0x800F5880u), NO_ANSWER, vehicle_that_sounds},
    {"sound_of_turning", ra(0x800F59E4u), NO_ANSWER, vehicle_that_sounds},
    {"step", ra(0x800F31C8u), ANSWERS, vehicle_in_its_step},
    {"blow_up", ra(0x800F3440u), NO_ANSWER, vehicle_to_blow_up},
    {"set_length_to_one", ra(0x800F3854u), NO_ANSWER, direction_of_words},
    {"smoke", ra(0x800F50ECu), NO_ANSWER, vehicle_that_smokes},
    {"is_hit", ra(0x800F5288u), NO_ANSWER, vehicle_and_what_hits},
    {"sound_of_engine", ra(0x800F5908u), NO_ANSWER, vehicle_with_engine},
});

}
