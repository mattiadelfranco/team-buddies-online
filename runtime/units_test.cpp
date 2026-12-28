// units_test.cpp - test harness: the cases on which the routines of units.cpp are compared with the game's own
// (routine_test.h). Each takes a unit of the battle and draws at random what the routine reads.
#include "region.h"
#include "routine_test.h"
#include "game_records.h"

namespace {

constexpr u32 UNITS_BY_GAME = 16;                    // the places of the game's own list
const u32 UNITS_OF_GAME = ra(0x80110058u), CRATES_OF_GAME = ra(0x80113BC0u);
constexpr u32 NO_POWERUP = 0xFFFF, FIRST_POWERUP = 62, POWERUPS = 23;   // as toys
constexpr s32 MAP_HALF = 64 * 512 / 2;               // map units from the middle of the smallest map to its edge
constexpr s32 WHOLE_16_MIN = -32768, WHOLE_16_MAX = 32767;

std::vector<u32> units_in_battle() {
    const u32 first = units_moved() ? units_at() : UNITS_OF_GAME;
    const u32 places = units_moved() ? units_places() : UNITS_BY_GAME;
    std::vector<u32> units;
    for (u32 i = 0; i < places; i++)
        if (unit::type(first + i * unit::SIZE)) units.push_back(first + i * unit::SIZE);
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

    const u32 any_crate = CRATES_OF_GAME + test.random(crate::PLACES) * crate::SIZE;
    set(test, unit::carries, buddy, test.chance(40) ? any_crate : 0);
    set_bits(test, crate::flags, any_crate, {crate::HEAVY});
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
    {"units_first", ra(0x800E38E8u), ANSWERS, any_place_in_list},
    {"units_next", ra(0x800E3D7Cu), ANSWERS, any_place_in_list},
    {"units_round", ra(0x800E399Cu), NO_ANSWER, round_of_units},
});

}  // namespace
