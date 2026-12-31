// bodies_test.cpp - test harness: the cases on which the routines of bodies_*.cpp are compared with the game's own
// (routine_test.h). Each takes a thing of the battle and draws at random what the routine reads.
#include "game/battle/physics/body_routines.h"
#include "ai_test.h"
#include "game/battle/physics/bodies.h"
#include "routine_test.h"
#include "game/battle/weapons/weapons.h"

using namespace bodies;

namespace {

const u32 FREE_MEMORY = PORT_RAM + 0x7A000;          // nothing uses it (0x6000 bytes)
const u32 MADE_UP_TUNNELS = FREE_MEMORY, MADE_UP_ZONES = FREE_MEMORY + 0x100;
const u32 TUNNEL_COUNT = ra(0x800BFEECu), TUNNELS = ra(0x800BFEE8u);
const u32 CRATE_ZONE_COUNT = ra(0x80119C24u), CRATE_ZONES = ra(0x80119C28u);
const u32 MADE_UP_SENSORS = FREE_MEMORY + 0x200, SENSORS = ra(0x8011A37Cu), SENSOR_COUNT = ra(0x801197BCu);
const u32 CHANCE = ra(0x800BC8C8u);

template <class T> void set(RoutineCase& test, const Field<T>& field, u32 record, u32 value) {
    if constexpr (sizeof(T) == 1) {
        const u32 at = record + field.offset, even = at & ~1u, other = mem_read8(at ^ 1);
        test.set16(even, at & 1 ? value << 8 | other : other << 8 | (value & 0xFF));
    } else if constexpr (sizeof(T) == 2) test.set16(record + field.offset, value);
    else test.set32(record + field.offset, value);
}
template <class T> void set_between(RoutineCase& test, const Field<T>& field, u32 record, s32 least, s32 most) {
    set(test, field, record, (u32)test.random_between(least, most));
}
// Two fields of a byte that share a half word
void set_pair(RoutineCase& test, const Field<u8>& first, u32 record, u32 value, u32 next) { test.set16(record + first.offset, value | next << 8); }

// Some of these bits, the others as they are
void set_bits(RoutineCase& test, const Field<u32>& field, u32 record, std::initializer_list<u32> bits) {
    u32 value = field(record);
    for (const u32 bit : bits)
        if (test.chance(40)) value ^= bit;
    set(test, field, record, value);
}

// ---------------------------------------------------------------- whom to try it on

u32 any_thing(RoutineCase& test) {
    const std::vector<u32> things = different_things(test, 1);
    const u32 one = things.empty() ? 0 : things[0];
    test.argument(0, one);
    return one;
}
u32 any_of(RoutineCase& test, const std::vector<u32>& all) {
    if (all.empty()) test.skip();
    const u32 one = all.empty() ? 0 : test.pick(all);
    test.argument(0, one);
    return one;
}
u32 any_unit(RoutineCase& test) { return any_of(test, ai_test::units_in_battle()); }
u32 any_unit_or_vehicle(RoutineCase& test) {
    const std::vector<u32> vehicles = ai_test::vehicles_in_battle();
    return !vehicles.empty() && test.chance(30) ? any_of(test, vehicles) : any_unit(test);
}
void any_chance(RoutineCase& test) { test.set32(CHANCE, test.random(~0u)); }

void any_speed(RoutineCase& test, u32 one) {
    for (u32 axis = 0; axis < 3; axis++) test.set16(thing::speed.at(one, axis), test.chance(30) ? 0 : (u32)test.random_between(-7000, 7000));
}
void any_height(RoutineCase& test, u32 one) { set(test, thing::y, one, (u32)(thing::y(one) + test.random_between(-200, 200))); }

// ---------------------------------------------------------------- life, ammunition, flashes

void life_and_how_much(RoutineCase& test) {
    const u32 one = any_thing(test);
    if (!one) return;
    set_between(test, thing::life, one, 1, 3000);
    set_between(test, thing::hurt, one, -20, 3000);
    test.argument(1, test.random(test.chance(20) ? 40000 : 600));
}
void life_and_change(RoutineCase& test) {
    const u32 one = any_thing(test);
    if (!one) return;
    set_between(test, thing::life, one, 0, test.chance(20) ? 3000 : 400);
    test.argument(1, (u32)test.random_between(-500, 500));
}
void ammunition_and_how_much(RoutineCase& test) {
    const u32 one = any_unit_or_vehicle(test);
    if (!one) return;
    set(test, unit::ammo, one, test.random(600));
    test.argument(1, test.random(test.chance(10) ? 70000 : 300));
}
void any_flash(RoutineCase& test, u32 one) {
    set_pair(test, thing::flash_steps, one, test.pick({0u, 1u, 2u, 9u, 255u}), test.random(6));
}
void new_flash(RoutineCase& test) {
    const u32 one = any_thing(test);
    if (!one) return;
    any_flash(test, one);
    test.argument(1, test.random(6));
    test.argument(2, test.random(300));
}
void order_and_steps(RoutineCase& test) {
    const u32 one = any_thing(test);
    if (!one) return;
    any_flash(test, one);
    test.argument(1, test.chance(50) ? 258 + test.random(16) : test.pick({573u, 0u, 572u}));
    test.argument(2, test.random(300));
}
void a_flashing_thing(RoutineCase& test) {
    if (const u32 one = any_thing(test)) any_flash(test, one);
}

void a_launched_thing(RoutineCase& test) {
    if (const u32 one = any_thing(test)) set_bits(test, thing::body_flags, one, {unit::LAUNCHED});
}
void ending(RoutineCase& test) {
    const u32 one = any_unit(test);
    if (!one) return;
    set_bits(test, unit::effect_flags, one, {unit::BURNT, unit::IN_PIECES});
    test.argument(1, test.random(4) << 16);
}
void who_and_what_is_gone(RoutineCase& test) {
    const std::vector<u32> things = different_things(test, 2);
    if (things.size() < 2) return;
    set(test, thing::touched, things[0], test.chance(50) ? things[1] : test.random(3));
    test.argument(0, things[0]);
    test.argument(1, things[1]);
}
void who_has_a_bell(RoutineCase& test) {
    any_chance(test);
    if (const u32 one = any_unit(test)) set(test, thing::body_flags, one, thing::body_flags(one) ^ (test.chance(80) ? thing::HOLDS_BELL : 0));
}
void one_that_ends(RoutineCase& test) {
    any_chance(test);
    any_unit_or_vehicle(test);
    test.argument(1, test.random(4));
}

// ---------------------------------------------------------------- warmth

void any_warmth(RoutineCase& test, u32 one) {
    const s32 usual = usual_temperature() * A_DEGREE;
    set(test, thing::warmth, one, (u32)(test.chance(20) ? usual : usual + test.random_between(-400, 400)));
    if (test.chance(60)) set_between(test, thing::warmth, one, -20000, 40000);
    set(test, thing::burnt, one, test.random(5000));
}
// One or two zones of the rules that cover the whole map: some of them freeze or warm
void any_zones(RoutineCase& test) {
    const u32 how_many = 1 + test.random(2);         // the game never asks where there is none
    test.set32(SENSORS, MADE_UP_SENSORS);
    test.set16(SENSOR_COUNT, how_many);
    for (u32 i = 0; i < how_many; i++) {
        const u32 zone = MADE_UP_SENSORS + i * sensor::SIZE;
        for (u32 offset = 0; offset < sensor::SIZE; offset += 4) test.set32(zone + offset, 0);
        set(test, sensor::on, zone, (u32)sensor::ALWAYS_ON);
        set(test, sensor::zone_count, zone, 1);
        test.set16(sensor::zone_right.at(zone, 0), 1000);
        test.set16(sensor::zone_bottom.at(zone, 0), 1000);
        set(test, sensor::mode, zone, test.pick({(u32)sensor::TEMPERATURE_ZONE, (u32)sensor::HEALTH_ZONE}));
        set_between(test, sensor::strength, zone, -120, 120);
    }
}
void a_warm_thing(RoutineCase& test) {
    if (test.chance(50)) any_zones(test);
    any_chance(test);
    const u32 one = test.chance(50) ? any_unit(test) : any_thing(test);
    if (!one) return;
    any_warmth(test, one);
    if (test.chance(20)) set(test, body::shape, one + thing::BODY, body::BALL);
    if (test.chance(20)) test.set32(ra(0x800B57C8u), (u32)test.random_between(-120, 70));
    if (kind_of_thing(&g_cpu, one) == KIND_UNIT && test.chance(20)) set(test, unit::powerup, one, toy::SHIELD);
}
void warmth_and_heat(RoutineCase& test) {
    const u32 one = any_thing(test);
    if (!one) return;
    any_warmth(test, one);
    test.argument(1, (u32)test.random_between(-400, 400));
    test.argument(2, test.random(2));
}

// ---------------------------------------------------------------- steps

// Now and then at one of the edges of the map
void any_step(RoutineCase& test, u32 one) {
    any_chance(test);
    any_speed(test, one);
    any_height(test, one);
    any_warmth(test, one);
    if (test.chance(15)) {
        const Field<s16>& along = test.chance(50) ? thing::x : thing::z;
        set(test, along, one, mem_read16(test.pick({ra(0x800C04FCu), ra(0x800C0504u), ra(0x800C0510u), ra(0x800C0518u)})) + test.random_between(-300, 300));
    }
    set(test, thing::heading, one, test.random(8192));
    set(test, thing::pace, one, test.chance(30) ? 0 : (u32)test.random_between(-60, 260));
    set_bits(test, thing::body_flags, one, {unit::IN_AIR, unit::JUMPED, unit::ON_THING, unit::SPUN, unit::MOVED, unit::LAUNCHED, unit::ON_FOOT});
}
void a_moving_thing(RoutineCase& test) {
    if (const u32 one = any_thing(test)) any_step(test, one);
}
void a_thing_that_went_on(RoutineCase& test) {
    const u32 one = any_thing(test);
    if (one) for (u32 i = 0; i < 3; i++) test.set16(one + thing::LAST_PLACE + i * 2, (u32)test.random_between(-9000, 9000));
}
void two_things_near(RoutineCase& test) {
    const std::vector<u32> things = different_things(test, 2);
    if (things.size() < 2) return;
    test.argument(0, things[0]);
    test.argument(1, things[1]);
    set(test, thing::x, things[0], (u32)(thing::x(things[1]) + test.random_between(-900, 900)));
    set(test, thing::z, things[0], (u32)(thing::z(things[1]) + test.random_between(-900, 900)));
    if (test.chance(50)) set(test, thing::y, things[0], (u32)thing::y(things[1]));
}

// Any two things do for what rolls over a unit: only its body and its speed are looked at
void roller_and_unit(RoutineCase& test) {
    const std::vector<u32> things = different_things(test, 1), units = ai_test::units_in_battle();
    if (things.empty() || units.empty()) return test.skip();
    const u32 roller = things[0], buddy = test.pick(units);
    test.argument(0, roller);
    test.argument(1, buddy);
    if (roller == buddy) return test.skip();
    any_chance(test);
    any_speed(test, roller);
    any_speed(test, buddy);
    any_height(test, buddy);
    set(test, thing::pace, roller, (u32)test.random_between(-200, 200));
    set_bits(test, unit::body_flags, buddy, {unit::PLANTED});
    const u32 other = test.pick(units);
    if (other != buddy && test.chance(40)) set(test, test.chance(50) ? unit::grabbed : unit::held_by, buddy, other);
    if (test.chance(20)) set(test, unit_type::number, unit::type(buddy), test.pick({5u, 31u, 38u, 39u}));
}

// ---------------------------------------------------------------- weapons

u32 type_of_weapon(u32 place) { return mem_read32(ra(0x8011A528u) + place * 4); }
void unit_and_weapon(RoutineCase& test) {
    constexpr u32 WEAPONS = 60;
    any_chance(test);
    const u32 one = any_unit(test);
    if (!one) return;
    const u32 place = 1 + test.random(WEAPONS);
    test.argument(1, place);
    // few battles have the barrel, and few have the bomb below: another weapon takes their number
    if (type_of_weapon(place) && test.chance(25)) set(test, weapon::number, type_of_weapon(place), weapons::ARMAGEDDON_BARREL);
    test.argument(2, test.random(2));
    test.argument(3, test.random(2));
    set(test, unit::facing, one, test.random(4096));
    if (test.chance(50)) set(test, unit::control, one, unit::BY_COMPUTER);
    if (test.chance(10)) set(test, game_list::used, weapons::LIST, game_list::places(weapons::LIST));
}
void one_that_fires(RoutineCase& test) {
    any_chance(test);
    const u32 one = any_unit_or_vehicle(test);
    if (one) set_bits(test, unit::effect_flags, one, {unit::OUT_OF_SIGHT});
}
void one_that_drops_its_weapon(RoutineCase& test) {
    constexpr u32 MAP_OF_THE_BOMB = 15, BOMB = 60;
    any_chance(test);
    const u32 one = any_unit_or_vehicle(test);
    if (!one) return;
    test.argument(1, test.random(2));
    set(test, unit::facing, one, test.random(4096));
    set(test, unit::walk_angle, one, test.random(4096));
    if (test.chance(50)) set(test, unit::pace, one, 0);
    if (test.chance(25)) test.set16(MISSION, MAP_OF_THE_BOMB);
    if (unit::in_hand(one) && test.chance(50)) set(test, weapon::number, weapon::type(unit::in_hand(one)), BOMB);
}

// ---------------------------------------------------------------- being seen

void one_seen_or_not(RoutineCase& test) {
    any_chance(test);
    const u32 one = any_unit_or_vehicle(test);
    if (!one) return;
    set_bits(test, unit::effect_flags, one, {unit::OUT_OF_SIGHT});
    set(test, unit::unseen_steps, one, test.pick({0u, 50u, 97u, 98u, 113u, 114u, 119u, 120u, 121u}));
    if (test.chance(60)) any_warmth(test, one);
}
void one_and_who_looks(RoutineCase& test) {
    one_seen_or_not(test);
    const std::vector<u32> units = ai_test::units_in_battle();
    if (units.empty()) return;
    const u32 who = test.pick(units);
    test.argument(1, test.chance(20) ? 0 : who);
    if (test.chance(20)) set(test, unit::powerup, who, toy::SUPER_VISION);
    if (test.chance(20)) set(test, unit_type::number, unit::type(who), test.pick({5u, 39u}));
    if (test.chance(20)) set(test, unit_type::never_grabs, unit::type(who), test.random(3));
}

// ---------------------------------------------------------------- tunnels

u32 half_square_of(s32 place, u32 map_half) { return (u32)(place + (s32)map_half) / 256; }

// Two ends of one tunnel: the first where the unit is, the second near something else. No level has all the kinds
void make_tunnel(RoutineCase& test, u32 one) {
    const std::vector<u32> things = different_things(test, 1);
    if (things.empty()) return;
    test.set32(TUNNELS, MADE_UP_TUNNELS);
    test.set16(TUNNEL_COUNT, 2);
    const u32 kind = test.random(8) == 7 ? 64 : test.random(7);
    const u32 here[2] = {one, test.chance(20) ? one : things[0]};
    for (u32 i = 0; i < 2; i++) {
        const u32 end = MADE_UP_TUNNELS + i * tunnel::SIZE;
        const u32 x = half_square_of(thing::x(here[i]), MAP_HX), z = half_square_of(thing::z(here[i]), MAP_HZ);
        test.set16(tunnel::other_end.at(end), 1 - i);
        set_pair(test, tunnel::kind, end, kind, 1);
        test.set16(tunnel::left.at(end), x - test.random(3));
        test.set16(tunnel::top.at(end), z - test.random(3));
        test.set16(tunnel::right.at(end), x + test.random(3));
        test.set16(tunnel::bottom.at(end), z + test.random(3));
        test.set32(tunnel::mouth.at(end), test.random(4) * 0x400);
    }
}
u32 one_on_its_way(RoutineCase& test) {
    const u32 one = test.chance(85) ? any_unit(test) : any_unit_or_vehicle(test);
    if (!one) return 0;
    any_step(test, one);
    make_tunnel(test, one);
    if (test.chance(40)) set(test, thing::y, one, (u32)thing::y(one));
    set(test, thing::facing, one, test.random(4096));
    set(test, unit::leaving_steps, one, test.random(40));
    set(test, unit::tunnel, one, test.chance(20) ? 0 : MADE_UP_TUNNELS);
    set_bits(test, unit::effect_flags, one, {unit::MAY_GO_IN});
    set_bits(test, thing::body_flags, one, {unit::IN_AIR, unit::ON_THING, unit::LAUNCHED, unit::COMES_DOWN});
    if (test.chance(10)) set(test, unit::vehicle, one, one);
    if (test.chance(10)) test.set16(MISSION, 8 + test.random(4));
    if (kind_of_thing(&g_cpu, one) == KIND_UNIT && test.chance(20)) set(test, unit_type::number, unit::type(one), test.pick({5u, 39u}));
    if (test.chance(50)) {
        test.set16(CRATE_ZONE_COUNT, test.random(2));
        test.set32(CRATE_ZONES, MADE_UP_ZONES);
        const u32 place = MADE_UP_ZONES + zone::POSITION;
        for (u32 i = 0; i < 4; i++) test.set16(place + i * 2, mem_read16(one + thing::POSITION + i * 2));
    }
    return one;
}
void one_in_a_tunnel(RoutineCase& test) { one_on_its_way(test); }
void one_in_a_hole(RoutineCase& test) {
    const u32 one = one_on_its_way(test);
    if (one) set(test, unit::tunnel, one, MADE_UP_TUNNELS);
    test.argument(1, test.random(2));
}
void a_whole_step(RoutineCase& test) {
    const u32 one = one_on_its_way(test);
    if (!one) return;
    set_bits(test, unit::effect_flags, one, {unit::TELEPORTS, unit::MAY_GO_IN, 0x10, 0x20});
    set_pair(test, unit::takes_nothing, one, test.random(3), 0);
}

const RoutineTests tests("bodies", {
    {"heal", ra(0x80075FD0u), bodies::heal, NO_ANSWER, life_and_how_much},
    {"change_whole_life", ra(0x80075FF4u), bodies::change_whole_life, NO_ANSWER, life_and_change},
    {"lose_life", ra(0x80076068u), bodies::lose_life, ANSWERS, life_and_how_much},
    {"share_of_life", ra(0x800768E4u), bodies::share_of_life, ANSWERS, life_and_how_much},
    {"percent_of_life", ra(0x80076914u), bodies::percent_of_life, ANSWERS, life_and_how_much},
    {"use_ammunition", ra(0x80077BC0u), bodies::use_ammunition, NO_ANSWER, ammunition_and_how_much},
    {"add_ammunition", ra(0x80077BD4u), bodies::add_ammunition, NO_ANSWER, ammunition_and_how_much},
    {"begin_flash", ra(0x80076790u), bodies::begin_flash, NO_ANSWER, new_flash},
    {"point_out", ra(0x800767FCu), bodies::point_out, NO_ANSWER, order_and_steps},
    {"step_flash", ra(0x800768A0u), bodies::step_flash, ANSWERS, a_flashing_thing},
    {"launch_over", ra(0x80076970u), bodies::launch_over, NO_ANSWER, a_launched_thing},
    {"note_ending", ra(0x80078A50u), bodies::note_ending, NO_ANSWER, ending},
    {"forget_touched", ra(0x80076954u), bodies::forget_touched, NO_ANSWER, who_and_what_is_gone},
    {"always", ra(0x8007620Cu), bodies::always, ANSWERS, a_flashing_thing},
    {"drop_bell", ra(0x80076188u), bodies::drop_bell, NO_ANSWER, who_has_a_bell},
    {"end_armed_thing", ra(0x800769ECu), bodies::end_armed_thing, NO_ANSWER, one_that_ends},
    {"warmth_step", ra(0x80076214u), bodies::warmth_step, NO_ANSWER, a_warm_thing},
    {"take_heat", ra(0x80076714u), bodies::take_heat, NO_ANSWER, warmth_and_heat},
    {"body_step", ra(0x80075AC8u), bodies::body_step, NO_ANSWER, a_moving_thing},
    {"length_of_step", ra(0x80075F88u), bodies::length_of_step, ANSWERS, a_thing_that_went_on},
    {"is_beside", ra(0x800760A4u), bodies::is_beside, ANSWERS, two_things_near},
    {"run_over", ra(0x800787D4u), bodies::run_over, NO_ANSWER, roller_and_unit},
    {"take_weapon", ra(0x80077C00u), bodies::take_weapon, NO_ANSWER, unit_and_weapon},
    {"fire", ra(0x80077E74u), bodies::fire, NO_ANSWER, one_that_fires},
    {"drop_weapon", ra(0x80077EC8u), bodies::drop_weapon, ANSWERS, one_that_drops_its_weapon},
    {"show_again", ra(0x800779A8u), bodies::show_again, NO_ANSWER, one_seen_or_not},
    {"fade_away", ra(0x80077AACu), bodies::fade_away, ANSWERS, one_seen_or_not},
    {"is_hidden_from", ra(0x8007848Cu), bodies::is_hidden_from, ANSWERS, one_and_who_looks},
    {"tunnel_step", ra(0x80076A60u), bodies::tunnel_step, NO_ANSWER, one_in_a_tunnel},
    {"hole_step", ra(0x80078534u), bodies::hole_step, NO_ANSWER, one_in_a_hole},
    {"enter_tunnel_here", ra(0x800782C4u), bodies::enter_tunnel_here, ANSWERS, one_in_a_tunnel},
    {"whole_step", ra(0x80077B48u), bodies::whole_step, NO_ANSWER, a_whole_step},
});

}  // namespace
