// units_test.cpp - test harness: the cases on which the routines of units.cpp and unit_*.cpp are compared with the game's own
// (routine_test.h). Each takes a unit of the battle and draws at random what the routine reads.
#include "region.h"
#include "routine_test.h"
#include "game_records.h"
#include "units.h"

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
    set_any(test, unit_type::swing_kept, type, 4096);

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
    test.set32(unit::busy.at(buddy, unit::IN_BODY), test.chance(50) ? test.pick({0x800u, 0x1000u, 0x2000u, 0x4000u}) : 0);
    test.set32(unit::busy.at(buddy, unit::IN_ARMS), test.chance(20) ? unit::ARMS_KEEP_REACH : 0);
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
    {"unit_swing_kept", ra(0x8005B074u), ANSWERS, any_unit},
    {"unit_type_push", ra(0x8005B088u), ANSWERS, any_unit},
    {"unit_pick_target", ra(0x8005A390u), ANSWERS, armed_unit},
    {"unit_best_target", ra(0x8005A480u), ANSWERS, searching_unit},
    {"unit_take_target", ra(0x800592ECu), ANSWERS, unit_told_a_target},
    {"unit_face_target", ra(0x8005AA00u), ANSWERS, armed_unit},
    {"unit_aim", ra(0x80058254u), NO_ANSWER, aiming_unit},
    {"units_first", ra(0x800E38E8u), ANSWERS, any_place_in_list},
    {"units_next", ra(0x800E3D7Cu), ANSWERS, any_place_in_list},
    {"units_round", ra(0x800E399Cu), NO_ANSWER, round_of_units},
});

}  // namespace
