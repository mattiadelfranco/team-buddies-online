// units_test.cpp - test harness: the cases on which the routines of units.cpp and unit_*.cpp are compared with the game's own
// (routine_test.h). Each takes a unit of the battle and draws at random what the routine reads.
#include "region.h"
#include "routine_test.h"
#include "game_records.h"
#include "units.h"
#include <algorithm>
#include <cstring>

namespace {

constexpr u32 UNITS_BY_GAME = 16;                    // the places of the game's own list
const u32 UNITS_OF_GAME = ra(0x80110058u);
constexpr u32 NO_POWERUP = 0xFFFF, FIRST_POWERUP = 62, POWERUPS = 23;   // as toys
constexpr s32 MAP_HALF = 64 * 512 / 2;               // map units from the middle of the smallest map to its edge
constexpr s32 WHOLE_16_MIN = -32768, WHOLE_16_MAX = 32767;


// A unit that is gone leaves its numbers in its place, but its table of routines is one without any
bool is_there(u32 place) { return unit::type(place) && own_routine::KIND(unit::routines(place)); }

std::vector<u32> units_in_battle() {
    const u32 first = units_moved() ? units_at() : UNITS_OF_GAME;
    const u32 places = units_moved() ? units_places() : UNITS_BY_GAME;
    std::vector<u32> units;
    for (u32 i = 0; i < places; i++) {
        const u32 one = first + i * unit::SIZE;
        if (is_there(one)) units.push_back(one);
    }
    return units;
}

template <class T> void set(RoutineCase& test, const Field<T>& field, u32 record, u32 value) {
    if constexpr (sizeof(T) == 2) test.set16(record + field.offset, value);
    else test.set32(record + field.offset, value);
}

// Mostly numbers a battle has, now and then any that fits: the game's sums overflow with some of those
void set_any(RoutineCase& test, const Field<s16>& field, u32 record, s32 usual) {
    const bool wild = test.chance(15);
    set(test, field, record, (u32)(wild ? test.random_between(WHOLE_16_MIN, WHOLE_16_MAX) : test.random_between(-usual, usual)));
}

void set_any(RoutineCase& test, const Field<u16>& field, u32 record, s32 usual) {
    const bool wild = test.chance(15);
    set(test, field, record, wild ? test.random(65536) : test.random((u32)usual + 1));
}

// Some of these bits, the others as they are
void set_bits(RoutineCase& test, const Field<u32>& field, u32 record, std::initializer_list<u32> bits) {
    u32 value = field(record);
    for (const u32 bit : bits)
        if (test.chance(50)) value ^= bit;
    set(test, field, record, value);
}

void any_unit(RoutineCase& test) {
    const std::vector<u32> units = units_in_battle();
    if (units.empty()) {
        test.skip();
        return;
    }
    const u32 buddy = test.pick(units), type = unit::type(buddy);
    test.argument(0, buddy);

    set_bits(test, unit::state_flags, buddy, {unit::SLIDING, unit::QUICK});
    set_bits(test, unit::body_flags, buddy, {unit::IN_AIR, unit::JUMPED, unit::ON_THING});
    set_bits(test, unit::effect_flags, buddy, {unit::KEEP_PUSH});
    set(test, unit::powerup, buddy, test.chance(30) ? NO_POWERUP : FIRST_POWERUP + test.random(POWERUPS));

    const u32 any_crate = crates_at() + test.random(crates_most()) * crate::SIZE;
    set(test, unit::carries, buddy, test.chance(40) ? any_crate : 0);
    set_bits(test, crate::flags, any_crate, {crate::BLUE});
    set(test, unit::grabbed, buddy, test.chance(30) ? test.pick(units) : 0);

    set_any(test, unit_type::top_speed, type, 400);
    set_any(test, unit_type::top_speed_carrying, type, 400);
    set_any(test, unit_type::top_speed_heavy, type, 400);
    set_any(test, unit_type::jump, type, 200);
    set_any(test, unit_type::push, type, 400);
    set_any(test, unit_type::turn, type, 600);
    set_any(test, unit_type::warmth_kept, type, 4096);

    set(test, unit::x, buddy, (u32)test.random_between(-MAP_HALF, MAP_HALF));
    set(test, unit::z, buddy, (u32)test.random_between(-MAP_HALF, MAP_HALF));
    set_any(test, unit::speed_x, buddy, 2000);
    set_any(test, unit::speed_y, buddy, 2000);
    set_any(test, unit::speed_z, buddy, 2000);
    set_any(test, unit::slope_x, buddy, 4096);
    set_any(test, unit::slope_y, buddy, 4096);
    set_any(test, unit::slope_z, buddy, 4096);
    set_any(test, unit::grip, buddy, 4096);
    set_any(test, unit::push_share, buddy, 4096);
}

void steered_unit(RoutineCase& test) {
    any_unit(test);
    if (test.skipped()) return;
    const u32 buddy = g_cpu.r[4];
    set(test, unit::facing, buddy, test.random(4096));
    set_any(test, unit::walk_x, buddy, 128);
    set_any(test, unit::walk_z, buddy, 128);
    set(test, unit::buttons_held, buddy, test.random(65536));
    set(test, unit::control, buddy, test.random(4));
}

void walking_unit(RoutineCase& test) {
    steered_unit(test);
    if (test.skipped()) return;
    const u32 buddy = g_cpu.r[4];
    set(test, unit::facing_wanted, buddy, test.random(4096));
    set(test, unit::walk_angle, buddy, test.random(4096));
    set_any(test, unit_type::brake, unit::type(buddy), 400);
    set_any(test, unit::push, buddy, 2000);
    set_any(test, unit::thrown_x, buddy, 2000);
    set_any(test, unit::thrown_y, buddy, 2000);
    set_any(test, unit::thrown_z, buddy, 2000);
    if (test.chance(20)) test.set32(unit::speed_x.at(buddy), 0);       // at rest
    if (test.chance(20)) test.set32(unit::speed_z.at(buddy), 0);
    if (test.chance(30)) set(test, unit::push, buddy, 0);
}

// The flags that make a step another one, each now and then
void step_of_unit(RoutineCase& test) {
    walking_unit(test);
    if (test.skipped()) return;
    const u32 buddy = g_cpu.r[4];
    u32 body = test.random(256), state = 0;
    for (const u32 flag : {unit::SPUN, unit::KNOCKED_OFF, unit::PLANTED, unit::LAUNCHED})
        if (test.chance(12)) body |= flag;
    for (const u32 flag : {unit::CAUGHT, unit::STEPLESS})
        if (test.chance(4)) state |= flag;
    for (const u32 flag : {unit::SLIDING, unit::STUNNED, unit::QUICK})
        if (test.chance(40)) state |= flag;
    set(test, unit::body_flags, buddy, body);
    set(test, unit::state_flags, buddy, state);
}

void any_place_in_list(RoutineCase& test) {
    test.argument(0, test.chance(20) ? 0 : test.pick(units_in_battle()));
}

// A whole round from this step's memory: one unit is hurt, dead or to be removed
void round_of_units(RoutineCase& test) {
    const u32 buddy = test.pick(units_in_battle());
    set(test, unit::hurt, buddy, test.random(120));
    if (test.chance(20)) set_bits(test, unit::state_flags, buddy, {unit::DYING, unit::REMOVED});
}

// ---------------------------------------------------------------- targets and aim
constexpr s32 NEAR_BY = 1500;                        // map units: within most weapons' range, and across a few sectors
const u32 BATTLE_TYPE = ra(0x8004B394u) + 18, SECTORS_OF_GAME = ra(0x800B2A00u);
constexpr u32 SECTOR_BYTES = 108, SECTORS = 64;      // on a map of 64 x 64 squares
constexpr u32 KINDS_ASKED = 12;                      // the bits of a search

// Whatever stands in a sector of the battle's map
std::vector<u32> things_in_battle() {
    std::vector<u32> things;
    for (u32 i = 0; i < SECTORS; i++)
        for (u32 kind = 0; kind < KINDS_ASKED; kind++)
            for (u32 one = sector::first(SECTORS_OF_GAME + i * SECTOR_BYTES, kind); one; one = thing::next_in_sector(one)) things.push_back(one);
    return things;
}

std::vector<u32> weapons_in_battle() {
    std::vector<u32> weapons;
    for (const u32 buddy : units_in_battle())
        if (unit::in_hand(buddy)) weapons.push_back(unit::in_hand(buddy));
    return weapons;
}

void place_near(RoutineCase& test, u32 one, u32 buddy) {
    const s32 x = unit::x(buddy) + test.random_between(-NEAR_BY, NEAR_BY), z = unit::z(buddy) + test.random_between(-NEAR_BY, NEAR_BY);
    const s32 y = unit::y(buddy) + test.random_between(-NEAR_BY / 2, NEAR_BY / 2);
    const u32 its_body = one + thing::BODY;
    set(test, thing::x, one, (u32)x);
    set(test, thing::y, one, (u32)y);
    set(test, thing::z, one, (u32)z);
    set(test, body::x, its_body, (u32)x);
    set(test, body::y, its_body, (u32)y);
    set(test, body::z, its_body, (u32)z);
}

void arm(RoutineCase& test, u32 buddy) {
    const std::vector<u32> weapons = weapons_in_battle();
    const u32 weapon = weapons.empty() || test.chance(20) ? 0 : test.pick(weapons);
    set(test, unit::in_hand, buddy, weapon);
    if (!weapon) return;
    const u32 type = weapon::type(weapon);
    set(test, weapon_type::lock_least, type, test.random(1500));
    set(test, weapon_type::lock_most, type, test.random(5000));
    set(test, weapon_type::aim_up, type, test.chance(20) ? 0 : test.random(2000));
    set(test, weapon_type::aim_round, type, test.random(1000));
    set(test, weapon_type::aim_step, type, test.random(400));
    set(test, weapon_type::targets, type, test.random(512));
    if (test.chance(20)) set(test, weapon_type::flags, type, test.random(32));
}

// A unit somewhere in its fight: a few of the others near it, hurt, caught, hidden ...
void armed_unit(RoutineCase& test) {
    any_unit(test);
    if (test.skipped()) return;
    const u32 buddy = g_cpu.r[4];
    const std::vector<u32> things = things_in_battle(), units = units_in_battle();
    arm(test, buddy);
    set(test, unit::facing, buddy, test.random(4096));
    set(test, unit::walk_angle, buddy, test.chance(20) ? (u32)unit::facing(buddy) : test.random(4096));
    test.set32(unit::busy.at(buddy, unit::UPPER), test.chance(50) ? test.pick({activity::BLOW_1, activity::BLOW_2, activity::KICK, activity::SHOOT}) : 0);
    test.set32(unit::busy.at(buddy, unit::LEGS), test.chance(20) ? activity::KICK : 0);
    set_bits(test, unit::state_flags, buddy, {unit::TARGET_STUNNED, unit::TARGET_IN_REACH, unit::AIM_ARRIVED, unit::AIM_POSSIBLE});
    set(test, unit::goal_unit, buddy, test.chance(50) ? test.pick(units) : 0);
    set(test, unit::vehicle, buddy, test.chance(10) ? test.pick(things) : 0);
    set(test, unit::aim_returns, buddy, test.random(2));
    set(test, unit::target, buddy, test.chance(30) ? 0 : test.pick(test.chance(50) ? units : things));
    if (unit::target(buddy) && test.chance(80)) place_near(test, unit::target(buddy), buddy);
    for (u32 i = 0; i < 6; i++) {
        const u32 other = test.pick(test.chance(50) ? units : things);
        if (other != buddy) place_near(test, other, buddy);
    }
    const u32 other = test.pick(units);
    set_bits(test, unit::state_flags, other, {unit::STUNNED});
    if (test.chance(20)) set_bits(test, unit::state_flags, other, {unit::DYING});
    if (test.chance(20)) set(test, unit::held_by, other, buddy);
    test.set16(BATTLE_TYPE, 1 + test.random(2));
}

void searching_unit(RoutineCase& test) {
    armed_unit(test);
    if (test.skipped()) return;
    const u32 buddy = g_cpu.r[4], on_stack = g_cpu.r[29] + 16, own_team = unit::team(buddy);
    test.argument(1, test.random(5000));
    test.argument(2, test.chance(30) ? 0 : test.random(1500));
    test.argument(3, test.random(1000));
    test.set32(on_stack, test.random(1u << KINDS_ASKED));
    test.set32(on_stack + 4, test.chance(50) ? team::pad(own_team) : 0);
    test.set32(on_stack + 8, test.chance(50) ? own_team : 0);
}

void unit_told_a_target(RoutineCase& test) {
    armed_unit(test);
    if (test.skipped()) return;
    const u32 buddy = g_cpu.r[4], target = test.pick(test.chance(50) ? units_in_battle() : things_in_battle());
    if (test.chance(70) && target != buddy) place_near(test, target, buddy);
    test.argument(1, test.chance(20) ? 0 : target);
}

void aiming_unit(RoutineCase& test) {
    armed_unit(test);
    if (test.skipped()) return;
    const u32 buddy = g_cpu.r[4];
    test.argument(1, test.random(2));
    const s32 tilt = test.random_between(-900, 900);
    const u32 sine_and_cosine = mem_read32(ra(0x80014E9Cu) + ((u32)tilt & 4095) * 4);
    test.set32(unit::tilt_sine.at(buddy), sine_and_cosine);
    if (test.chance(10)) set_any(test, unit::tilt_sine, buddy, 4096);
    set(test, unit_type::aim_quickness, unit::type(buddy), test.random(8192));
    set(test, unit_type::aim_freedom, unit::type(buddy), test.random(8192));
}

// ---------------------------------------------------------------- vehicles and the button for shots
const u32 VEHICLES = ra(0x8011736Cu), VEHICLES_AT = ra(0x80117EF4u);

std::vector<u32> vehicles_in_battle() {
    std::vector<u32> vehicles;
    for (u32 place = game_list::first(VEHICLES); place != game_list::END; place = game_list::next(VEHICLES, place))
        vehicles.push_back(mem_read32(VEHICLES_AT) + place * vehicle_size());
    return vehicles;
}

void put_on_seat(RoutineCase& test, u32 the_vehicle, u32 seat, u32 buddy) {
    test.set32(vehicle::seats.at(the_vehicle, seat), buddy);
    if (seat == 0) set(test, vehicle::driver, the_vehicle, buddy);
}

void seats_near(RoutineCase& test, u32 the_vehicle, u32 buddy) {
    place_near(test, the_vehicle, buddy);
    const u32 type = vehicle::type(the_vehicle), seats = test.chance(50) ? 1 + test.random(vehicle::MOST_SEATS) : vehicle_type::seats(type);
    set(test, vehicle_type::seats, type, seats);
    for (u32 seat = 0; seat < seats; seat++) {
        const u32 place = vehicle::seat_place(the_vehicle, seat);
        set(test, position::x, place, (u32)(unit::x(buddy) + test.random_between(-NEAR_BY, NEAR_BY)));
        set(test, position::y, place, (u32)unit::y(buddy));
        set(test, position::z, place, (u32)(unit::z(buddy) + test.random_between(-NEAR_BY, NEAR_BY)));
        put_on_seat(test, the_vehicle, seat, test.chance(30) ? test.pick(units_in_battle()) : 0);
    }
}

// A unit on foot with a few vehicles around it; it may bump into one
void unit_near_vehicles(RoutineCase& test) {
    any_unit(test);
    const std::vector<u32> vehicles = vehicles_in_battle();
    if (test.skipped() || vehicles.empty()) {
        test.skip();
        return;
    }
    const u32 buddy = g_cpu.r[4], near = test.pick(vehicles);
    for (u32 i = 0; i < 3; i++) seats_near(test, test.pick(vehicles), buddy);
    if (test.chance(20)) test.set16(vehicle::flags.at(near), test.pick({0u, 1u, 4u}));
    set(test, unit::touched, buddy, test.chance(50) ? 0 : test.chance(70) ? near : test.pick(units_in_battle()));
    set(test, unit::near_vehicle, buddy, test.chance(50) ? 0 : near);
    test.set16(unit::near_seat.at(buddy), test.random(3) | (test.random(4) - 1) << 8);   // and the one wanted, the next byte
    set(test, unit::control, buddy, 1 + test.random(2));
    const u32 player = mem_read32(ra(0x800BDFBCu) + 4);
    if (test.chance(50)) test.set32(player, buddy);
    test.set32(ra(0x800B28ECu), test.chance(50) ? buddy : 0);
}

void unit_told_a_seat(RoutineCase& test) {
    unit_near_vehicles(test);
    if (test.skipped()) return;
    const u32 the_vehicle = test.pick(vehicles_in_battle());
    if (test.chance(20)) set(test, vehicle::species, the_vehicle, vehicle::TWO_WHEELS);
    if (test.chance(20)) set(test, vehicle::number, the_vehicle, 74);
    if (test.chance(20)) set(test, unit_type::number, unit::type(g_cpu.r[4]), test.pick({5u, 39u}));
    set(test, unit::vehicle, g_cpu.r[4], 0);
    test.argument(1, the_vehicle);
    test.argument(2, test.random(vehicle_type::seats(vehicle::type(the_vehicle))));
}

void unit_in_vehicle(RoutineCase& test) {
    unit_near_vehicles(test);
    if (test.skipped()) return;
    const u32 buddy = g_cpu.r[4], the_vehicle = test.pick(vehicles_in_battle());
    put_on_seat(test, the_vehicle, test.random(vehicle_type::seats(vehicle::type(the_vehicle))), buddy);
    set(test, unit::vehicle, buddy, the_vehicle);
    set(test, body::shape, the_vehicle + thing::BODY, test.pick({0u, 1u, 3u, 4u}));
    if (test.chance(20)) set_bits(test, unit::effect_flags, buddy, {unit::OUT_OF_SIGHT});
    set(test, unit_type::sneaks, unit::type(buddy), test.random(2));
    if (test.chance(30)) set(test, unit::x, buddy, test.pick({(u32)-16384, 16383u, (u32)-20000, 20000u}));
    if (test.chance(30)) set(test, unit::z, buddy, test.pick({(u32)-16384, 16383u, (u32)-20000, 20000u}));
}

void unit_with_own_things(RoutineCase& test) {
    if (test.chance(30)) unit_in_vehicle(test);
    else any_unit(test);
    if (test.skipped()) return;
    const u32 type = unit::type(g_cpu.r[4]);
    const std::vector<u32> weapons = weapons_in_battle(), vehicles = vehicles_in_battle();
    const u32 weapon = weapons.empty() || test.chance(30) ? 0xFFFF : weapon::number(weapon::type(test.pick(weapons)));
    const u32 its_vehicle = vehicles.empty() || test.chance(30) ? 0xFFFF : vehicle::number(test.pick(vehicles));
    test.set32(unit_type::own_weapon.at(type), weapon | its_vehicle << 16);
}

void unit_that_fires(RoutineCase& test) {
    if (test.chance(20)) unit_in_vehicle(test);
    else armed_unit(test);
    if (test.skipped()) return;
    const u32 buddy = g_cpu.r[4], moves = g_cpu.r[29] + 16;
    std::vector<u32> crates;                         // only one that is there has routines to be called
    for (u32 i = 0; i < crates_most(); i++)
        if (crate::sides(crates_at() + i * crate::SIZE) != crate::NO_CRATE) crates.push_back(crates_at() + i * crate::SIZE);
    const u32 carried = crates.empty() || test.chance(60) ? 0 : test.pick(crates), other = test.pick(units_in_battle());
    set(test, unit::carries, buddy, carried);
    set(test, unit::grabbed, buddy, test.chance(60) || other == buddy ? 0 : other);
    if (test.chance(80) && !carried) set(test, unit::vehicle, buddy, 0);
    set(test, unit::state, buddy, test.random(32));
    set(test, unit::ammo, buddy, test.random(3));
    set_bits(test, unit::state_flags, buddy, {unit::ARMS_SHOWN});
    if (carried) set_bits(test, crate::flags, carried, {crate::BALL});
    if (test.chance(50)) place_near(test, crates_at() + test.random(crates_most()) * crate::SIZE, buddy);
    test.set16(moves, test.random(4));
    test.argument(1, moves);
}

void unit_changing_hands(RoutineCase& test) {
    armed_unit(test);
    if (test.skipped()) return;
    const u32 buddy = g_cpu.r[4];
    const std::vector<u32> weapons = weapons_in_battle();
    const u32 weapon = weapons.empty() || test.chance(30) ? 0 : test.pick(weapons);
    set(test, unit::in_hand, buddy, weapon);
    set(test, unit::control, buddy, test.random(3));
    if (weapon && test.chance(30)) set(test, weapon::number, weapon::type(weapon), 11);
    test.argument(1, test.random(3));
}

// ---------------------------------------------------------------- the moves of its body
constexpr u32 ALL_ACTIVITIES = 16;                   // the bits of activity
constexpr s16 MOST_FRAMES = 460;

u32 any_activity(RoutineCase& test) { return test.chance(25) ? 0 : 1u << test.random(ALL_ACTIVITIES); }

u32 any_clip(RoutineCase& test, u32 moves) {
    u32 one = moveset::chain(moves, test.random(moveset::CATEGORIES));
    for (u32 further = test.random(4); one && further; further--) one = clip::next(one);
    return one;
}

u32 any_gait(RoutineCase& test, u32 moves) {
    u32 one = moveset::gaits(moves, 0);
    for (u32 further = test.random(9); one && further; further--) one = gait::next(one);
    return one;
}

// A unit in the middle of any two moves, at their edges more often than not
void moving_unit(RoutineCase& test) {
    armed_unit(test);
    if (test.skipped()) return;
    const u32 buddy = g_cpu.r[4], type = unit::type(buddy), moves = unit_type::moves(type);
    const std::vector<u32> weapons = weapons_in_battle();
    if (weapons.empty() || test.chance(60)) set(test, unit::in_hand, buddy, 0);
    if (test.chance(70)) set(test, unit::target, buddy, 0);
    if (test.chance(60)) set(test, unit::grabbed, buddy, 0);
    if (test.chance(80)) set(test, unit::vehicle, buddy, 0);
    set(test, unit::control, buddy, 1 + test.random(2));
    set(test, unit_type::number, type, test.chance(50) ? 1 : test.pick({5u, 33u, 34u, 37u, 39u}));
    test.set16(unit::holds_up.at(buddy), test.random(2));
    test.set16(unit::gait_number.at(buddy), test.chance(80) ? 0 : test.pick({1u, 2u, 4u}));
    if (test.chance(20)) set(test, unit::last_busy, buddy, 0);
    if (test.chance(20)) set_bits(test, unit::state_flags, buddy, {unit::LOOKS_ABOUT, unit::STUNNED});
    for (u32 part = 0; part < unit::PARTS; part++) {
        const u32 its_clip = test.chance(50) ? 0 : any_clip(test, moves), its_gait = its_clip ? 0 : any_gait(test, moves);
        const bool walks = its_gait && test.chance(80);
        const s16 first = its_clip ? clip::first(its_clip) : gait::first(its_gait), last = its_clip ? clip::last(its_clip) : gait::last(its_gait);
        const s16 now = test.chance(70) ? test.pick({first, last}) : (s16)test.random(MOST_FRAMES);
        test.set32(unit::clip.at(buddy, part), its_clip);
        test.set32(unit::walk.at(buddy, part), walks ? its_gait : 0);
        test.set16(unit::frame.at(buddy, part), (u16)now);
        test.set16(unit::frame_first.at(buddy, part), (u16)first);
        test.set16(unit::frame_last.at(buddy, part), (u16)(test.chance(80) ? last : first));
        test.set32(unit::forwards.at(buddy, part), test.chance(80));
        test.set32(unit::busy.at(buddy, part), walks && test.chance(50) ? test.pick({activity::RUN, activity::BACKWARDS, activity::RUN_LADEN}) : any_activity(test));
        test.set32(unit::busy_next.at(buddy, part), any_activity(test));
    }
}

void part_of_moving_unit(RoutineCase& test) {
    moving_unit(test);
    test.argument(1, test.random(unit::PARTS));
}

void unit_asked_moves(RoutineCase& test) {
    moving_unit(test);
    u32 asked = any_activity(test);
    while (test.chance(50)) asked |= any_activity(test);
    test.argument(1, asked);
}

void any_place_in_moves(RoutineCase& test) {
    test.argument(0, unit_type::moves(unit::type(test.pick(units_in_battle()))));
    test.argument(1, test.random(10));
    test.argument(2, test.random(moveset::CATEGORIES));
}

void any_place_in_gaits(RoutineCase& test) {
    any_place_in_moves(test);
    test.argument(2, test.random(2));
}

// ---------------------------------------------------------------- holding, throwing and harm
constexpr u32 TYPES_OF_UNITS = 62;
constexpr u32 STEPS_KEPT = 90;                       // as far back as these routines look
const u32 STEPS_NOW = ra(0x800BDF98u);

u32 some_steps_ago(RoutineCase& test) { return mem_read32(STEPS_NOW) - test.random(STEPS_KEPT); }

u32 another_unit(RoutineCase& test, u32 buddy) {
    std::vector<u32> others;
    for (const u32 one : units_in_battle())
        if (one != buddy) others.push_back(one);
    return test.pick(others);
}

// Units that hold each other in all the ways they can. Never in a ring: the game would let go for ever
void holding_unit(RoutineCase& test) {
    any_unit(test);
    if (test.skipped()) return;
    const u32 buddy = g_cpu.r[4], other = another_unit(test, buddy);
    for (const u32 one : units_in_battle()) set(test, unit::grabbed, one, 0);
    const u32 type = unit::type(buddy), its_type = unit::type(other);
    const bool is_held = test.chance(50);
    set(test, unit::held_by, buddy, is_held ? other : 0);
    set(test, unit::grabbed, buddy, !is_held && test.chance(60) ? other : 0);
    if (test.chance(70)) set(test, unit::carries, buddy, 0);
    set(test, unit::state_flags, buddy, (is_held ? unit::CAUGHT | unit::HELPLESS : 0) | (test.chance(20) ? unit::STUNNED : 0) | (test.chance(15) ? unit::UNHARMED : 0));
    set(test, unit::state_flags, other, test.chance(15) ? test.pick({unit::CAUGHT, unit::DYING, unit::REMOVED}) : 0);
    set(test, unit_type::number, type, test.chance(70) ? test.pick({0u, 3u, 5u, 13u, 22u, 31u, 36u, 38u, 39u, 41u, 58u, 61u}) : test.random(TYPES_OF_UNITS));
    if (its_type != type) set(test, unit_type::number, its_type, test.pick({0u, 1u, 3u, 5u, 31u, 36u, 38u, 39u, 41u}));
    set(test, unit_type::never_grabs, type, test.chance(15));
    set(test, unit_type::throw_strength, its_type, test.random(400));
    set(test, unit_type::struggle_pause, its_type, test.random(30));
    set(test, unit_type::struggle_presses, type, test.random(12));
    set(test, unit::struggle, buddy, test.random(12));
    set(test, unit::last_press, buddy, mem_read32(STEPS_NOW) - test.random(30));
    set(test, unit::held_since, buddy, some_steps_ago(test));
    set(test, unit::swollen, buddy, test.random(4097));
    set(test, unit::control, buddy, test.random(3));
    set(test, unit::facing, other, test.random(4096));
    set_bits(test, unit::body_flags, other, {unit::IN_AIR});
    if (test.chance(30)) test.set32(unit::busy.at(other, unit::UPPER), activity::BLOW_2);
}

void unit_told_another(RoutineCase& test) {
    holding_unit(test);
    test.argument(1, test.chance(35) ? 0 : another_unit(test, g_cpu.r[4]));
}

void unit_that_throws(RoutineCase& test) {
    holding_unit(test);
    test.argument(1, another_unit(test, g_cpu.r[4]));
}

void holding_unit_and_buttons(RoutineCase& test) {
    holding_unit(test);
    test.argument(1, test.chance(40) ? 0 : 1u << test.random(16));
}

void thrown_unit(RoutineCase& test) {
    holding_unit(test);
    if (test.skipped()) return;
    const u32 buddy = g_cpu.r[4];
    set(test, unit::thrown_how, buddy, test.pick({0u, unit::THROWN_DOWN, unit::THROWN_IN_SPARKS, unit::THROWN_IN_SPARKS, unit::THROWN_SPINNING}));
    set(test, unit::thrown_by_type, buddy, test.pick({0u, 5u, 31u, 36u, 38u, 39u}));
    set(test, unit::thrown_since, buddy, some_steps_ago(test));
    set_any(test, unit::life_to_come, buddy, 2000);
    set_bits(test, unit::effect_flags, buddy, {unit::TELEPORTS});
    if (test.chance(40)) set(test, unit::y, buddy, (u32)test.random_between(-2000, 100));
}

void unit_marked_thrown(RoutineCase& test) {
    holding_unit(test);
    test.argument(1, test.random(5));
    test.argument(2, test.random(TYPES_OF_UNITS));
}

void unit_being_hurt(RoutineCase& test) {
    holding_unit(test);
    if (test.skipped()) return;
    set_any(test, unit::hurt, g_cpu.r[4], 200);
    test.argument(1, test.chance(20) ? test.random(3) : test.random(300));
}

void dizzy_unit(RoutineCase& test) {
    holding_unit(test);
    if (test.skipped()) return;
    const u32 buddy = g_cpu.r[4], type = unit::type(buddy);
    const u32 limit = test.random(400);
    set(test, unit_type::stun_limit, type, limit);
    set(test, unit_type::stun_steps, type, test.random(200));
    set(test, unit_type::stun_recovery, type, test.random(20));
    set(test, unit::dizzy, buddy, test.chance(50) ? limit + test.random(3) - 1 : test.random(600));
    set(test, unit::stunned_steps, buddy, test.chance(40) ? 1 + test.random(2) : test.random(200));
}

void unit_with_life_to_come(RoutineCase& test) {
    holding_unit(test);
    if (test.skipped()) return;
    set(test, unit::life_to_come, g_cpu.r[4], (u32)test.random_between(-500, 500));
    set(test, unit::hurt, g_cpu.r[4], test.random(120));
}

// ---------------------------------------------------------------- being hit, and dying
const u32 SHOTS = ra(0x8011A690u);                   // -> the first of the list of shots
const u32 SHOT_ROUTINES = ra(0x800C7F44u), BLOW_ROUTINES = ra(0x800C81E4u);
const u32 LIST_OF_SHOTS = ra(0x801198F8u), TEAMS_THAT_SCORE = ra(0x800BE814u), MIND_CLOCK = ra(0x800BDF9Cu);
const u32 SETUP_OF_MATCH = ra(0x8004B394u);
constexpr u32 VOICES = 6;                            // of shot_type::voice

u32 any_number_of_type(RoutineCase& test) {
    return test.chance(75) ? test.pick({0u, 3u, 5u, 31u, 33u, 36u, 37u, 38u, 39u, 40u, 41u, 52u}) : test.random(TYPES_OF_UNITS);
}

// A unit with all that a hit looks at, and a match of any sort
void unit_in_the_line(RoutineCase& test) {
    holding_unit(test);
    if (test.skipped()) return;
    const u32 buddy = g_cpu.r[4], type = unit::type(buddy);
    set(test, unit_type::number, type, any_number_of_type(test));
    u32 state = test.chance(10) ? unit::DYING : 0;
    for (const u32 flag : {unit::UNHARMED, unit::STUNNED, unit::LOOKS_ABOUT, unit::JUST_BORN | unit::HELPLESS})
        if (test.chance(12)) state |= flag;
    set(test, unit::state_flags, buddy, state);
    set_bits(test, unit::body_flags, buddy, {unit::IN_ICE, unit::SPUN});
    if (test.chance(80)) set(test, unit::powerup, buddy, NO_POWERUP);
    if (test.chance(10)) set_bits(test, unit::effect_flags, buddy, {unit::TELEPORTS});
    set(test, unit::warmth, buddy, (u32)(test.chance(50) ? test.random_between(-200, 200) : test.random_between(-8000, 8000)));
    set(test, unit::hurt, buddy, test.random((u32)unit::life(buddy) + 1));
    set(test, unit::swollen, buddy, test.chance(70) ? test.random(3072) : 3072 + test.random(1000));
    set(test, unit_type::stun_limit, type, test.random(2000));
    set(test, unit_type::stun_steps, type, test.random(200));
    set(test, unit::dizzy, buddy, test.random(1200));
    set(test, unit::struck_by, buddy, test.chance(50) ? 0 : unit::team(another_unit(test, buddy)));
    set(test, unit::last_attacker, buddy, test.chance(50) ? 0 : another_unit(test, buddy));
    test.set16(unit::attack_voice.at(buddy), test.random(VOICES) | (test.chance(60) ? test.random(50) : 255) << 8);   // and its age, the next byte
    test.set16(unit::rumble.at(buddy), test.random(65536));       // and its steps
    const u32 its_mind = buddy + unit::MIND;
    test.set32(mind::hurt_at.at(its_mind), mem_read32(MIND_CLOCK) - test.random(2000));
    test.set32(setup::versus.at(SETUP_OF_MATCH), test.chance(50));
    test.set16(setup::battle_type.at(SETUP_OF_MATCH), test.pick({0u, 1u, 3u, 4u}));
    if (test.chance(20)) test.set32(TEAMS_THAT_SCORE, test.random(4));
}

u32 shot_or_blow(RoutineCase& test, u32 buddy) {
    const u32 list = mem_read32(SHOTS), what = list + (shots_most() - 3) * shot::SIZE, type = what + shot::SIZE;   // two of its last places
    const u32 temperature = test.chance(60) ? 0 : (u32)test.random_between(-300, 300);
    test.set16(shot_type::number.at(type), test.chance(20) ? 68 : test.random(80));
    test.set16(shot_type::damage.at(type), test.chance(20) ? 0 : test.random(80));
    test.set32(shot_type::flags.at(type), test.chance(20) ? shot_type::FRIGHTENS : 0);
    test.set16(shot_type::voice.at(type), test.random(VOICES));
    test.set16(shot_type::temperature.at(type), temperature);
    test.set16(shot_type::push.at(type), test.random(1000));
    test.set32(shot::type.at(what), type);
    test.set32(shot::routines.at(what), test.chance(50) ? SHOT_ROUTINES : BLOW_ROUTINES);
    test.set32(unit::warmth.at(what), (u32)test.random_between(-3000, 3000));
    for (u32 i = 0; i < 3; i++) {
        test.set16(shot::velocity.at(what, i), (u32)test.random_between(-500, 500));
        test.set16(shot::place.at(what, i), (u32)test.random_between(-MAP_HALF, MAP_HALF));
    }
    test.set32(shot::state.at(what), test.chance(20) ? shot::UPGRADED : 0);
    const std::vector<u32> vehicles = vehicles_in_battle();
    u32 owner = test.chance(15) ? 0 : test.chance(10) ? buddy : another_unit(test, buddy);
    if (!vehicles.empty() && test.chance(20)) {
        owner = test.pick(vehicles);
        set(test, vehicle::gunner, owner, test.chance(25) ? 0 : another_unit(test, buddy));
    } else if (owner && unit::type(owner) != unit::type(buddy)) {
        set(test, unit_type::number, unit::type(owner), any_number_of_type(test));
    }
    if (owner && test.chance(30)) test.set32(unit::goal_unit.at(owner), buddy);
    test.set32(shot::owner.at(what), owner);
    return what;
}

void unit_and_what_hits_it(RoutineCase& test) {
    unit_in_the_line(test);
    if (test.skipped()) return;
    const u32 buddy = g_cpu.r[4], kind = test.random(10);
    const std::vector<u32> vehicles = vehicles_in_battle();
    u32 what = 0;
    if (kind == 0) {
        what = another_unit(test, buddy);
    } else if (kind == 1 && !vehicles.empty()) {
        what = test.pick(vehicles);
        set(test, vehicle::ramming, what, test.random(3));
        set(test, vehicle_type::ram_force, vehicle::type(what), test.random(60));
    } else if (kind == 2) {
        for (u32 i = 0; i < crates_most() && !what; i++)
            if (own_routine::KIND(thing::routines(crates_at() + i * crate::SIZE))) what = crates_at() + i * crate::SIZE;
        if (what) {
            set_bits(test, crate::flags, what, {crate::BALL});
            test.set32(special_crate::team.at(what), test.chance(30) ? 0 : unit::team(another_unit(test, buddy)));
        }
    }
    test.argument(1, what ? what : shot_or_blow(test, buddy));
}

void unit_that_dies(RoutineCase& test) {
    unit_in_the_line(test);
    if (test.skipped()) return;
    const u32 buddy = g_cpu.r[4], its_team = unit::team(buddy);
    set(test, unit::ammo, buddy, test.random(200));
    if (test.chance(50)) test.set32(team::alive.at(its_team), 1);
    if (test.chance(20)) test.set16(setup::map.at(SETUP_OF_MATCH), 7);
}

void unit_that_strikes(RoutineCase& test) {
    holding_unit(test);
    if (test.skipped()) return;
    const u32 buddy = g_cpu.r[4];
    set(test, unit::next_blow, buddy, test.chance(90) ? test.random(2) : test.random(5));
    if (test.chance(20)) test.set16(moveset::clips.at(unit_type::moves(unit::type(buddy)), moveset::KICK), test.random(3));
    if (test.chance(20)) test.set32(game_list::used.at(LIST_OF_SHOTS), shots_most());
}

// ---------------------------------------------------------------- small things
void unit_on_any_ground(RoutineCase& test) {
    unit_in_the_line(test);
    if (test.skipped()) return;
    const u32 buddy = g_cpu.r[4];
    set(test, unit::ground, buddy, test.random(9));
    if (test.chance(30)) set(test, unit::powerup, buddy, 80);
    if (test.chance(70)) set(test, unit::body_flags, buddy, 0);
    else set_bits(test, unit::body_flags, buddy, {unit::ON_THING});
    if (test.chance(20)) for (const u32 i : {0, 2, 4}) test.set16(unit::speed_x.at(buddy) + i, 0);
    if (test.chance(50)) set(test, unit::warmth, buddy, 3190 + test.random(4000));
    if (test.chance(30)) set(test, unit::state_flags, buddy, unit::IN_LAVA);
    test.set16(setup::map.at(SETUP_OF_MATCH), test.pick({6u, 7u, 8u, 11u, 12u, 17u, 36u}));
    test.set32(unit::busy.at(buddy, unit::LEGS), test.pick({0u, activity::RUN, activity::BACKWARDS, 0xFFFFu}));
    test.set16(unit::frame.at(buddy, unit::LEGS), test.random(50));
}

void unit_and_step_sounds(RoutineCase& test) {
    unit_on_any_ground(test);
    test.argument(1, test.random(20));
    test.argument(2, test.random(20));
}

void unit_that_looks(RoutineCase& test) {
    std::vector<u32> viewed;
    for (const u32 one : units_in_battle())
        if (unit::view(one) && view::camera(unit::view(one))) viewed.push_back(one);
    if (viewed.empty()) return test.skip();
    const u32 buddy = test.pick(viewed), its_camera = view::camera(unit::view(buddy));
    test.argument(0, buddy);
    test.argument(1, its_camera);
    test.argument(2, test.pick({0u, 0x10u, 0x100u, 0x110u, 0xFFFFu}));
    test.argument(3, test.pick({0u, 0x100u, 0x100u, 0xFFFFu}));
    u32 state = 0;
    for (const u32 flag : {unit::LOOKS_ABOUT, unit::LOOKS_ABOUT, unit::JUST_BORN, unit::DYING, unit::HELPLESS})
        if (test.chance(20)) state |= flag;
    set(test, unit::state_flags, buddy, state);
    set_any(test, unit::walk_x, buddy, 128);
    set_any(test, unit::walk_z, buddy, 128);
    set(test, unit::buttons_held, buddy, test.random(65536));
    set(test, unit::control, buddy, test.chance(80) ? unit::BY_PLAYER : unit::BY_COMPUTER);
    set_bits(test, camera::flags, its_camera, {camera::LOOKS_ABOUT});
    test.set32(camera::angle.at(its_camera), test.random(camera::VIEWS));
    test.set32(ra(0x8004CF44u), test.chance(50));
    if (test.chance(30)) test.set32(setup::screens.at(SETUP_OF_MATCH), test.random(4));
}

void unit_with_load(RoutineCase& test) {
    moving_unit(test);
    if (test.skipped()) return;
    const u32 buddy = g_cpu.r[4];
    set(test, unit::carries, buddy, crates_at() + test.random(crates_most()) * crate::SIZE);
    set(test, unit::facing, buddy, test.random(4096));
    set_bits(test, unit::state_flags, buddy, {unit::LOOKS_ABOUT});
    const bool known = test.chance(60);
    test.set32(buddy + unit::CARRIED_AT, known ? test.random(65536) << 16 | test.random(65536) : 0);
    test.set32(buddy + unit::CARRIED_AT + 4, known || test.chance(20) ? test.random(65536) : 0);
}

void unit_and_square(RoutineCase& test) {
    any_unit(test);
    if (test.skipped()) return;
    const u32 buddy = g_cpu.r[4], pad = team::pad(unit::team(buddy)), square = test.random(27);
    if (!pad) return test.skip();
    test.argument(1, square);
    if (test.chance(80)) {                           // near its pad: some of these are at the square
        set(test, unit::x, buddy, mem_read16(pad + 184) + test.random(1000) - 100);
        set(test, unit::z, buddy, mem_read16(pad + 186) + test.random(1000) - 100);
    }
}

void set_some(RoutineCase& test, const Field<u16>& field, u32 record, u32 percent, u32 below) {
    if (test.chance(percent)) set(test, field, record, 1 + test.random(below));
}

// A unit as the battle has it, in one of its many states now and then, told to do anything
void unit_at_its_round(RoutineCase& test) {
    if (test.chance(15)) unit_in_vehicle(test);
    else test.argument(0, test.pick(units_in_battle()));
    if (test.skipped()) return;
    const u32 buddy = g_cpu.r[4], type = unit::type(buddy), other = test.pick(units_in_battle());
    u32 body = unit::body_flags(buddy), state = unit::state_flags(buddy), effect = unit::effect_flags(buddy);
    for (const u32 flag : {unit::IN_AIR, unit::JUMPED, unit::ON_FOOT, unit::SPUN, unit::IN_ICE, unit::KNOCKED_OFF, unit::PLANTED})
        if (test.chance(7)) body ^= flag;
    for (const u32 flag : {unit::DYING, unit::REMOVED, unit::CAUGHT, unit::LOOKS_ABOUT, unit::JUST_BORN, unit::HELPLESS, unit::STUNNED,
                           unit::IN_LAVA, unit::ARMS_SHOWN, unit::TARGET_IN_REACH})
        if (test.chance(6)) state ^= flag;
    if (test.chance(4)) effect ^= unit::TELEPORTS;
    if (test.chance(10)) effect ^= unit::KEEP_PUSH;
    test.set32(unit::body_flags.at(buddy), body);
    test.set32(unit::state_flags.at(buddy), state);
    test.set32(unit::effect_flags.at(buddy), effect);

    set(test, unit::buttons_held, buddy, test.random(65536) & (test.chance(50) ? 0xFFFFu : 0x380Fu));
    set(test, unit::control, buddy, 1 + test.random(2));
    if (test.chance(50)) test.set32(unit::walk_x.at(buddy), test.chance(50) ? 0 : test.random(128) | test.random(128) << 16);
    if (test.chance(50)) set(test, unit::state, buddy, test.random(32));
    if (test.chance(40)) set(test, unit::target, buddy, test.chance(30) ? 0 : other);
    if (test.chance(30)) set(test, unit::facing, buddy, test.random(4096));
    if (test.chance(15)) set(test, unit::stands_on, buddy, other);
    if (test.chance(20)) test.set16(unit::powerup.at(buddy), test.pick({64u, 65u, 68u, 70u, 70u, 75u, 79u, 81u}));
    if (test.chance(20)) set(test, unit_type::number, type, test.pick({34u, 39u, 5u, 33u, 1u}));
    if (test.chance(20)) test.set32(unit::busy.at(buddy, unit::UPPER), test.pick({activity::BLOW_1, activity::SHOOT, activity::RUN}));
    set_some(test, unit::hurt_shown, buddy, 20, 5);
    set_some(test, unit::blink_steps, buddy, 25, 5);
    set_some(test, unit::ice_steps, buddy, 30, 8);
    set_some(test, unit::swollen, buddy, 10, 4096);
    set_some(test, unit::not_hit_steps, buddy, 30, 50);
    if (test.chance(20)) set(test, unit::ground, buddy, test.random(9));
    if (test.chance(50))
        for (u32 axis = 0; axis < 3; axis++) {
            const bool calm = test.chance(40);
            test.set16(unit::lean.at(buddy, axis), (u32)(calm ? test.random_between(-40, 40) : test.random_between(-4000, 4000)));
            test.set16(unit::lean_speed.at(buddy, axis), (u32)(calm ? test.random_between(-40, 40) : test.random_between(-600, 600)));
        }
    if (test.chance(30)) {
        std::vector<u32> crates;
        for (u32 i = 0; i < crates_most(); i++)
            if (crate::sides(crates_at() + i * crate::SIZE) != crate::NO_CRATE) crates.push_back(crates_at() + i * crate::SIZE);
        if (!crates.empty()) set(test, unit::carries, buddy, test.pick(crates));
    }
    if (test.chance(10) && other != buddy) set(test, unit::grabbed, buddy, other);
    if (test.chance(10)) {                           // it says what it has built
        test.set32(team::builder.at(unit::team(buddy)), test.chance(70) ? buddy : other);
        test.set32(team::build_item.at(unit::team(buddy)), 1 + test.random(18));
        test.set16(buddy + unit::tell_toy_steps.offset, 1 + test.random(2));
    }
    if (test.chance(20)) test.set32(setup::cheats.at(SETUP_OF_MATCH), test.random(16) << 28 | (test.chance(50) ? setup::NO_SLIDING : 0u));
    if (test.chance(5)) test.set32(ra(0x800C0460u), 1);
    if (test.chance(10) && unit::vehicle(buddy)) test.set32(vehicle::off_map.at(unit::vehicle(buddy)), 1);
}

// What one of the game's routines does, as a part of the case; what is drawn after it finds that done
void happens_first(RoutineCase& test, u32 routine, u32 first, u32 second) {
    const CPU cpu = g_cpu;
    const u64 cycles = g_cycles, next_event = g_next_event;
    const std::vector<u8> before(g_ram, g_ram + RAM_BYTES);
    g_next_event = ~0ull;                            // no interrupt comes in the middle
    call_game(&g_cpu, routine, first, second);
    g_cpu = cpu;
    g_cycles = cycles;
    g_next_event = next_event;
    for (u32 at = 0; at < RAM_BYTES; at += 4)
        if (memcmp(g_ram + at, &before[at], 4) != 0) test.set32(0x80000000u + at, mem_read32(0x80000000u + at));
}

// One of the weapons this battle has
void give_weapon(RoutineCase& test, u32 buddy) {
    constexpr u32 WEAPONS = 89;
    std::vector<u32> numbers;
    for (u32 number = 0; number < WEAPONS; number++)
        if (mem_read32(ra(0x8011A528u) + 4 * number)) numbers.push_back(number);
    if (numbers.empty()) return;
    g_cpu.r[6] = 0;
    g_cpu.r[7] = 1;                                  // the one it has just goes
    happens_first(test, ra(0x80077C00u), buddy, test.pick(numbers));
}

// The things of the battle a unit can bump into, and what lies there to be taken
std::vector<u32> things_to_meet() {
    std::vector<u32> things = units_in_battle();
    for (u32 i = 0; i < crates_most(); i++)
        if (crate::sides(crates_at() + i * crate::SIZE) != crate::NO_CRATE) things.push_back(crates_at() + i * crate::SIZE);
    for (const u32 one : units_in_battle())
        for (const u32 near : {unit::near_vehicle(one), unit::goal_crate(one), unit::target(one), unit::touched(one)})
            if (near) things.push_back(near);
    return things;
}

// The scenery of one part of the map, or of the next that has any
std::vector<u32> some_scenery(RoutineCase& test) {
    constexpr u32 SECTORS = 64, SECTOR_BYTES = 108;  // of a map of the usual size
    std::vector<u32> things;
    for (u32 i = 0, from = test.random(SECTORS); i < SECTORS && things.empty(); i++)
        for (u32 one = sector::first(SECTORS_OF_GAME + (from + i) % SECTORS * SECTOR_BYTES, KIND_SCENERY); one; one = thing::next_in_sector(one))
            things.push_back(one);
    return things;
}

std::vector<u32> items_that_lie() {
    std::vector<u32> items;
    for (u32 i = 0; i < items_most(); i++) {
        const u32 one = items_at() + i * item::SIZE;
        if (item::type(one) && thing::routines(one) && own_routine::KIND(thing::routines(one))) items.push_back(one);
    }
    return items;
}

s32 top_of_thing(u32 one) {
    const u32 its_body = one + thing::BODY, shape = body::shape(its_body);
    return body::y(its_body) - (shape == body::BALL ? body::radius(its_body) : shape == body::PILLAR ? body::pillar_height(its_body) / 2 : body::box_height(its_body) / 2);
}

bool is_one_of(const std::vector<u32>& things, u32 one) { return std::find(things.begin(), things.end(), one) != things.end(); }

void put_at(RoutineCase& test, u32 buddy, u32 place, s32 around) {
    set(test, unit::x, buddy, (u32)(position::x(place) + test.random_between(-around, around)));
    set(test, unit::z, buddy, (u32)(position::z(place) + test.random_between(-around, around)));
}

// It comes down on top of something: rolling over another unit, on a slope, at the end of its way into the battle
void unit_that_lands(RoutineCase& test, u32 buddy) {
    std::vector<u32> others;
    for (const u32 one : units_in_battle())
        if (one != buddy && unit::type(one) != unit::type(buddy)) others.push_back(one);
    const std::vector<u32> scenery_there = some_scenery(test);
    const bool on_unit = test.chance(40) && !others.empty();
    if (!on_unit && scenery_there.empty()) return;
    const u32 other = test.pick(on_unit ? others : scenery_there);
    set(test, unit::x, buddy, (u32)thing::x(other));
    set(test, unit::z, buddy, (u32)thing::z(other));
    set(test, unit::y, buddy, (u32)(top_of_thing(other) - test.random_between(1, 20)));
    set(test, unit::speed_y, buddy, 1500 + test.random(3000));
    test.set32(unit::body_flags.at(buddy), unit::SHOWN | unit::ON_FOOT | unit::IN_AIR | unit::JUMPED);
    test.set32(unit::effect_flags.at(buddy), 0);
    test.set32(unit::vehicle.at(buddy), 0);
    set(test, unit::warmth, buddy, 0);
    const bool arrives = test.chance(50);
    test.set32(unit::state_flags.at(buddy), unit::ALL_SHOWN | (arrives ? unit::JUST_BORN | unit::HELPLESS : 0u));
    if (arrives) {
        set(test, setup::players, SETUP_OF_MATCH, 0);
        test.set32(setup::tutorial.at(SETUP_OF_MATCH), 0);
        set(test, unit_type::flags_68, unit::type(buddy), unit_type::GREETS);
    }
    if (on_unit) set(test, unit_type::number, unit::type(buddy), 31);
    else test.set32(scenery::flags.at(other), test.random(8));
}

// All that a turn adds to a round: something to bump into or to pick up, and the time of everything that ends by itself
void unit_at_its_turn(RoutineCase& test) {
    unit_at_its_round(test);
    if (test.skipped()) return;
    const u32 buddy = g_cpu.r[4], type = unit::type(buddy);
    const bool takes = test.chance(30);
    const u32 giver = test.pick(units_in_battle());
    if (takes) {
        give_weapon(test, giver);
        if (test.chance(80)) give_weapon(test, buddy);
        happens_first(test, ra(0x80077EC8u), giver, 0);   // its weapon falls to the ground
        happens_first(test, ra(0x80072AC4u), 0, 0);  // and is found there from the next step of all that lies there on
    }
    const std::vector<u32> items = items_that_lie();
    if (takes && !items.empty()) {
        const u32 lying = test.pick(items);
        put_at(test, buddy, lying + item::POSITION, 60);
        set(test, unit::y, buddy, (u32)item::y(lying));
        if (test.chance(90)) test.set32(item::state.at(lying), item::state(lying) & ~item::IN_AIR);
        if (test.chance(80)) set(test, item::flags, lying, test.chance(50) ? item::USED : 0);
        if (test.chance(30)) {
            test.set32(toy::kind.at(item::type(lying)), test.chance(80) ? toy::POWERUP : toy::VEHICLE);
            test.set32(toy::number.at(item::type(lying)), toy::FIRST_POWERUP + test.random(22));
        }
        if (test.chance(20)) set(test, item::flags, lying, test.random(16));
        if (test.chance(20)) test.set32(unit::in_hand.at(buddy), 0);
        for (const u32 one : units_in_battle())
            if (unit::in_hand(one) && test.chance(30)) set(test, weapon::game_number, unit::in_hand(one), test.random(8));
        test.set16(unit::takes_nothing.at(buddy), test.chance(20));
    } else if (test.chance(80)) {
        const std::vector<u32> scenery_there = some_scenery(test);
        const u32 other = test.pick(scenery_there.empty() || test.chance(70) ? things_to_meet() : scenery_there);
        put_at(test, buddy, other + thing::POSITION, 250);
        const s32 above = test.pick({0, 100, 200, 260, 300, 600});
        set(test, unit::y, buddy, (u32)(test.chance(50) ? thing::y(other) - above : top_of_thing(other) - 60 + test.random_between(0, 120)));
        if (test.chance(60)) set(test, unit::speed_y, buddy, test.random(9000));
        if (is_one_of(scenery_there, other) && test.chance(40)) set(test, unit::swollen, buddy, 3200 + test.random(200));
        if (test.chance(20)) test.set32(crate::flags.at(other), test.random(1024) & ~(test.chance(50) ? crate::BLUE : crate::BLACK));   // never both
        if (is_one_of(scenery_there, other) && test.chance(40)) test.set32(scenery_type::flags.at(scenery::type(other)), test.random(16));
    }
    if (test.chance(30)) set(test, unit::team, buddy, unit::team(test.pick(units_in_battle())));
    if (test.chance(30)) test.set32(ra(0x800BDF98u), mem_read32(ra(0x800BDF98u)) & ~31u);
    if (test.chance(10)) test.set32(ra(0x800BDF7Cu), test.random(4) << 12);
    if (test.chance(20)) test.set16(setup::map.at(SETUP_OF_MATCH), 30);
    if (test.chance(10)) test.set32(setup::tutorial.at(SETUP_OF_MATCH), 1);
    if (test.chance(25)) set(test, unit_type::number, type, test.pick({31u, 31u, 31u, 52u, 38u}));
    if (test.chance(20)) test.set16(unit::powerup.at(buddy), test.pick({69u, 69u, 70u}));
    if (test.chance(30)) set(test, unit::powerup_ticks, buddy, test.random(3));
    if (test.chance(20)) set(test, unit::scared_steps, buddy, 1 + test.random(3));
    if (test.chance(5)) {                            // one that was looking about dies
        test.set32(unit::state_flags.at(buddy), unit::DYING | unit::LOOKS_ABOUT | unit::ALL_SHOWN);
        test.set32(unit::effect_flags.at(buddy), 0);
        set(test, unit::control, buddy, unit::BY_PLAYER);
        for (const u32 one : units_in_battle())
            if (unit::view(one)) test.set32(unit::view.at(buddy), unit::view(one));
    }
    if (test.chance(20)) set(test, unit_type::sneaks, type, 1);
    if (test.chance(20)) set(test, unit::unseen_steps, buddy, 100 + test.random(40));
    if (test.chance(10)) set(test, unit::buttons_held, buddy, 0x0802);
    if (test.chance(15)) {                           // it is still on its way into the battle
        test.set32(unit::state_flags.at(buddy), unit::JUST_BORN | (test.chance(70) ? unit::HELPLESS : 0u) | unit::ALL_SHOWN);
        if (test.chance(70)) set(test, setup::players, SETUP_OF_MATCH, 0), set(test, unit_type::flags_68, type, unit_type::GREETS);
    }
    if (test.chance(15)) unit_that_lands(test, buddy);
    if (test.chance(20)) test.set32(unit::shield_sound.at(buddy), PORT_RAM + 0xFC000);   // nothing is kept there
    if (test.chance(5)) test.set32(unit::robbed_by.at(buddy), test.pick(units_in_battle()));
}

// A place that is given to a new unit still has what the one before left there
void place_for_unit(RoutineCase& test) {
    any_unit(test);
    if (test.skipped()) return;
    const u32 buddy = g_cpu.r[4];
    for (u32 offset = thing::BODY; offset < unit::SIZE; offset += 4)
        if (offset < 288 || offset >= 560) test.set32(buddy + offset, test.random(65536) << 16 | test.random(65536));
    test.set16(unit::powerup.at(buddy), test.chance(50) ? NO_POWERUP : FIRST_POWERUP + test.random(POWERUPS));
    test.argument(1, test.chance(80));
}

// Anywhere in how it goes, with each of the ways it can end
void unit_that_goes(RoutineCase& test) {
    if (units_in_battle().empty()) return test.skip();
    const u32 buddy = test.pick(units_in_battle()), its_team = unit::team(buddy);
    test.argument(0, buddy);
    test.set32(unit::effect_flags.at(buddy), test.pick({0u, 0u, unit::BURNT, unit::IN_PIECES, unit::UNSEEN}));
    test.set32(unit::state_flags.at(buddy), unit::state_flags(buddy) | unit::DYING);
    test.set32(unit::warmth.at(buddy), (u32)(test.chance(70) ? 0 : test.random_between(-6500, -6300)));
    set(test, unit::swollen, buddy, test.random(10001));
    set(test, unit::blink_steps, buddy, test.chance(35) ? 124 + test.random(4) : test.random(127));
    set(test, unit::control, buddy, test.chance(70) ? unit::BY_PLAYER : unit::BY_COMPUTER);
    if (!unit::view(buddy)) set(test, unit::control, buddy, unit::BY_COMPUTER);
    set(test, unit::facing, buddy, test.random(4096));
    test.set16(unit::frame.at(buddy, unit::UPPER), test.random(24));
    for (u32 hand = 0; hand < 2; hand++) test.set32(unit::lost_hands.at(buddy, hand), test.chance(30) ? 0 : test.pick(units_in_battle()));
    test.set16(setup::battle_type.at(SETUP_OF_MATCH), test.chance(60) ? setup::DEATH_MATCH : setup::DOMINATION);
    if (test.chance(70)) test.set32(team::alive.at(its_team), 1);
    test.set16(team::ghosts_left.at(its_team), test.pick({0xFFFFu, 0u, 1u, 2u}));
    if (test.chance(10)) set(test, unit_type::number, unit::type(buddy), 34);
}

void swollen_unit(RoutineCase& test) {
    walking_unit(test);
    if (test.skipped()) return;
    const u32 buddy = g_cpu.r[4], body = buddy + unit::BODY, type = unit::type(buddy);
    set(test, unit::swollen, buddy, test.chance(20) ? test.random(30) : test.random(12000));
    set(test, body::shape, body, test.pick({body::BALL, body::PILLAR, body::PILLAR, body::BOX, body::BOX, body::NONE}));
    test.set16(unit_type::body_size.at(type, 0), test.random(600));
    test.set16(unit_type::body_size.at(type, 1), test.random(900));
    if (test.chance(50)) {                           // slow
        set(test, unit::speed_x, buddy, (u32)test.random_between(-900, 900));
        set(test, unit::speed_z, buddy, (u32)test.random_between(-900, 900));
    }
    if (test.chance(10)) set_bits(test, unit::state_flags, buddy, {unit::CAUGHT});
}

// A type of the battle, made again from any numbers, some of them left out on the disc
void type_and_row(RoutineCase& test) {
    std::vector<u32> numbers;
    for (u32 number = 0; number < 62; number++)
        if (mem_read32(ra(0x80119B00u) + 4 * number)) numbers.push_back(number);
    const u32 row = PORT_RAM + 0xFC000;             // nothing is kept there
    if (numbers.empty()) return test.skip();
    test.argument(0, test.pick(numbers));
    test.argument(1, row);
    for (u32 word = 0; word < unit_row::SIZE; word += 4) test.set32(row + word, test.chance(25) ? 0 : 1 + test.random(5000));
    test.set16(setup::battle_type.at(SETUP_OF_MATCH), test.chance(50) ? setup::CAPTURE : setup::DEATH_MATCH);
    if (test.chance(50)) test.set16(setup::map.at(SETUP_OF_MATCH), 4);
}

void unit_without_bones(RoutineCase& test) {
    if (units_in_battle().empty()) return test.skip();
    const u32 buddy = test.pick(units_in_battle());
    test.argument(0, buddy);
    for (u32 offset = unit::hands.offset; offset < unit::holds_up.offset; offset += 4) test.set32(buddy + offset, test.random(65536));
    test.set16(unit::back_bone.at(buddy), 77);
}

void no_argument(RoutineCase&) {}

const RoutineTests tests(OURS_UNITS, {
    {"unit_carries", ra(0x800546F8u), ANSWERS, any_unit},
    {"unit_top_speed", ra(0x80054704u), ANSWERS, steered_unit},
    {"unit_step", ra(0x80056AB4u), NO_ANSWER, step_of_unit},
    {"unit_footing_on_ground", ra(0x800574C4u), NO_ANSWER, any_unit},
    {"unit_footing_in_air", ra(0x800575D8u), NO_ANSWER, any_unit},
    {"unit_steer", ra(0x8005AD74u), NO_ANSWER, steered_unit},
    {"unit_sidestep", ra(0x8005AEC0u), NO_ANSWER, steered_unit},
    {"unit_no_push", ra(0x8005AFACu), NO_ANSWER, any_unit},
    {"unit_jump", ra(0x8005AFB4u), ANSWERS, any_unit},
    {"unit_warmth_kept", ra(0x8005B074u), ANSWERS, any_unit},
    {"unit_type_push", ra(0x8005B088u), ANSWERS, any_unit},
    {"unit_pick_target", ra(0x8005A390u), ANSWERS, armed_unit},
    {"unit_best_target", ra(0x8005A480u), ANSWERS, searching_unit},
    {"unit_take_target", ra(0x800592ECu), ANSWERS, unit_told_a_target},
    {"unit_face_target", ra(0x8005AA00u), ANSWERS, armed_unit},
    {"unit_aim", ra(0x80058254u), NO_ANSWER, aiming_unit},
    {"unit_look_for_seat", ra(0x80057690u), NO_ANSWER, unit_near_vehicles},
    {"unit_get_in", ra(0x80057CC0u), NO_ANSWER, unit_told_a_seat},
    {"unit_get_out", ra(0x80057D94u), NO_ANSWER, unit_in_vehicle},
    {"unit_equip", ra(0x8005B490u), NO_ANSWER, unit_with_own_things},
    {"unit_press_fire", ra(0x8005504Cu), NO_ANSWER, unit_that_fires},
    {"unit_set_control", ra(0x80057FB4u), NO_ANSWER, unit_changing_hands},
    {"unit_find_clip", ra(0x80095F4Cu), ANSWERS, any_place_in_moves},
    {"unit_find_gait", ra(0x80095FC8u), ANSWERS, any_place_in_gaits},
    {"unit_choose_move", ra(0x8005B5FCu), NO_ANSWER, part_of_moving_unit},
    {"unit_animate", ra(0x8005C614u), NO_ANSWER, moving_unit},
    {"unit_ask_moves", ra(0x8005DB3Cu), NO_ANSWER, unit_asked_moves},
    {"unit_hands_overhead", ra(0x80059784u), NO_ANSWER, moving_unit},
    {"unit_set_holder", ra(0x8005B09Cu), NO_ANSWER, unit_told_another},
    {"unit_grab", ra(0x8005B35Cu), NO_ANSWER, unit_told_another},
    {"unit_take_harm", ra(0x8005B54Cu), ANSWERS, unit_being_hurt},
    {"unit_dizzy_step", ra(0x8005D1ECu), NO_ANSWER, dizzy_unit},
    {"unit_hold_step", ra(0x8005D3F0u), NO_ANSWER, holding_unit_and_buttons},
    {"unit_life_step", ra(0x8005DA30u), NO_ANSWER, unit_with_life_to_come},
    {"unit_throw", ra(0x8005E174u), NO_ANSWER, unit_that_throws},
    {"unit_thrown_step", ra(0x8005E2FCu), NO_ANSWER, thrown_unit},
    {"unit_mark_thrown", ra(0x8005E71Cu), NO_ANSWER, unit_marked_thrown},
    {"unit_struck", ra(0x800598DCu), NO_ANSWER, unit_and_what_hits_it},
    {"unit_strike", ra(0x8005D0B0u), ANSWERS, unit_that_strikes},
    {"unit_die", ra(0x80061440u), NO_ANSWER, unit_that_dies},
    {"unit_hit", ra(0x800620D8u), NO_ANSWER, unit_and_what_hits_it},
    {"unit_let_go_when_dizzy", ra(0x800625F4u), NO_ANSWER, unit_in_the_line},
    {"unit_stand_idle", ra(0x800626C8u), NO_ANSWER, moving_unit},
    {"unit_idle_move", ra(0x8005CB50u), NO_ANSWER, moving_unit},
    {"unit_look_about", ra(0x80054F40u), NO_ANSWER, unit_that_looks},
    {"unit_look_while_waiting", ra(0x800548ACu), NO_ANSWER, unit_that_looks},
    {"unit_sound_steps", ra(0x800549FCu), NO_ANSWER, unit_and_step_sounds},
    {"unit_feel_ground", ra(0x80054AECu), NO_ANSWER, unit_on_any_ground},
    {"unit_place_load", ra(0x80061BE8u), NO_ANSWER, unit_with_load},
    {"unit_is_at_square", ra(0x8005A31Cu), ANSWERS, unit_and_square},
    {"unit_round", ra(0x80055600u), NO_ANSWER, unit_at_its_round},
    {"unit_turn", ra(0x8005F4E8u), NO_ANSWER, unit_at_its_turn},
    {"unit_begin", ra(0x8005EFA8u), ANSWERS, place_for_unit},
    {"unit_find_bones", ra(0x8005D5F4u), NO_ANSWER, unit_without_bones},
    {"unit_dying_step", ra(0x80062AE4u), NO_ANSWER, unit_that_goes},
    {"unit_swollen_step", ra(0x800552BCu), NO_ANSWER, swollen_unit},
    {"unit_type_from_disc", ra(0x800E2EBCu), NO_ANSWER, type_and_row},
    {"units_colour_tables", ra(0x800E3458u), ANSWERS, no_argument},
    {"units_first", ra(0x800E38E8u), ANSWERS, any_place_in_list},
    {"units_next", ra(0x800E3D7Cu), ANSWERS, any_place_in_list},
    {"units_round", ra(0x800E399Cu), NO_ANSWER, round_of_units},
});

}  // namespace
