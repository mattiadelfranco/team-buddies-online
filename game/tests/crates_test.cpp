// crates_test.cpp - test harness: the cases on which the crates' routines (crates.h) are compared with the game's own
// (routine_test.h). Each takes crates, pads and zones of the battle and draws at random what the routine reads.
#include "game/battle/crates/crate_routines.h"
#include "game/battle/crates/big_pad_routines.h"
#include "game/battle/map/map_size_routines.h"
#include "game/battle/maths/calculations.h"
#include "game/battle/crates/crates.h"
#include "game/battle/memory/pad_table.h"
#include "game/recompiled/region.h"
#include "routine_test.h"
#include <algorithm>

using namespace crates;

namespace {
const u32 LIST = ra(0x8011603Cu);                // of the crates (namespace game_list)
const u32 ZONE_COUNT = ra(0x80117790u);          // u16
const u32 ZONE_LIST = ra(0x80117794u);           // the address of the first zone
const u32 STEP_NOW = ra(0x800BDF98u);
const u32 UNITS_ALWAYS_THERE = 4;                // no battle has fewer
const u32 PADS_ALWAYS_THERE = 4;
const u32 PILE_ORDERS = 18;
const u32 PILE_KINDS = 20;                       // two more than there are: those are the hidden toys
constexpr s32 MAP_SIDE = 64 * 512;
constexpr u32 FULL_TURN = 4096;
constexpr s32 ONE = 4096;                        // what stands for 1 in a sine

template <class T> void set(RoutineCase& test, const Field<T>& field, u32 record, u32 value) {
    if constexpr (sizeof(T) == 2) test.set16(record + field.offset, value);
    else test.set32(record + field.offset, value);
}
template <class T> void set(RoutineCase& test, const Fields<T>& fields, u32 record, u32 index, u32 value) {
    set(test, Field<T>(fields.offset + index * (u32)sizeof(T)), record, value);
}

u32 first_unit() { return TEAM_UNITS; }
u32 any_crate(RoutineCase& test) { return crates_at() + test.random(crates_most()) * crate::SIZE; }

std::vector<u32> crates_in_battle() {
    std::vector<u32> crates;
    for (u32 place = game_list::first(LIST); place != game_list::END; place = game_list::next(LIST, place))
        crates.push_back(crates_at() + place * crate::SIZE);
    return crates;
}

std::vector<u32> vehicles_in_battle() {
    const u32 vehicle_list = ra(0x8011736Cu);
    const u32 vehicles_at = ra(0x80117EF4u);     // -> the vehicles
    std::vector<u32> vehicles;
    for (u32 place = game_list::first(vehicle_list); place != game_list::END; place = game_list::next(vehicle_list, place))
        vehicles.push_back(mem_read32(vehicles_at) + place * vehicle_size());
    return vehicles;
}

u32 any_pad(RoutineCase& test) { return pad_at(test.random(PADS_ALWAYS_THERE)); }
u32 sides_of(u32 wide, u32 high, u32 deep) { return wide | high << 2 | deep << 4; }

// Anywhere on the map: on one larger than the game's two such places may be farther apart than 16 bits can tell.
void set_any_place(RoutineCase& test, u32 at) {
    set(test, position::x, at, (u32)test.random_between(-(s32)MAP_HX, (s32)MAP_HX - 1));
    set(test, position::y, at, (u32)test.random_between(-2000, 100));
    set(test, position::z, at, (u32)test.random_between(-(s32)MAP_HZ, (s32)MAP_HZ - 1));
}

// The crate covers a box that lies inside a pad; now and then none, its first square never set.
void put_on_pad(RoutineCase& test, u32 crate) {
    const u32 wide = 1 + test.random(pad::SIDE);
    const u32 high = 1 + test.random(pad::SIDE);
    const u32 deep = 1 + test.random(pad::SIDE);
    const u32 x = test.random(pad::SIDE - wide + 1);
    const u32 y = test.random(pad::SIDE - high + 1);
    const u32 z = test.random(pad::SIDE - deep + 1);
    const u32 never_set = 0xFFFFFF;
    const u32 first_square = test.chance(10) ? never_set : x | y << 8 | z << 16;
    set(test, crate::sides, crate, sides_of(wide, high, deep));
    test.set32(crate::pad_x.at(crate), first_square);   // the three bytes at once
    set(test, crate::on_pad, crate, test.random(PADS_ALWAYS_THERE));
    set(test, crate::flags, crate, test.random(0x400));
}

void fill_squares(RoutineCase& test, u32 pad) {
    const u32 filled = test.pick({0u, 30u, 95u});
    for (u32 i = 0; i < pad::SQUARES; i++) set(test, pad::places, pad, i, test.chance(filled) ? any_crate(test) : 0);
}

void an_order(RoutineCase& test) {
    const u32 answers_at = any_crate(test);             // anywhere the comparison looks
    test.argument(0, test.random(PILE_ORDERS));
    test.argument(1, answers_at);
    test.argument(2, answers_at + 2);
    test.argument(3, answers_at + 4);
}

void set_zone(RoutineCase& test, u32 zone) {
    const s32 now = (s32)mem_read32(STEP_NOW);
    const s32 to_the_end = -1;
    set(test, zone::closed, zone, test.chance(20));
    for (u32 colour = 0; colour < zone::COLOURS; colour++) {
        set(test, zone::most, zone, colour, test.random(3));
        set(test, zone::waiting, zone, colour, test.random(2));
        set(test, zone::supply, zone, colour, (u32)test.random_between(-1, 12));
        set(test, zone::fallen, zone, colour, test.random(10));
        set(test, zone::pause, zone, colour, test.random(500));
        set(test, zone::steps_left, zone, colour, test.random(3));
        set(test, zone::dropping, zone, colour, test.random(2));
        set(test, zone::from, zone, colour, (u32)(now + test.random_between(-3, 3)));
        set(test, zone::to, zone, colour, (u32)(test.chance(40) ? to_the_end : now + test.random_between(-3, 3)));
    }
    set_any_place(test, zone + zone::POSITION);
}

void a_zone(RoutineCase& test) {
    const u32 count = mem_read16(ZONE_COUNT);
    if (!count) {
        test.skip();
        return;
    }
    const u32 zone = mem_read32(ZONE_LIST) + test.random(count) * zone::SIZE;
    set_zone(test, zone);
    test.argument(0, zone);
}

void a_zone_to_drop_in(RoutineCase& test) {
    a_zone(test);
    test.argument(1, 1 + test.random(4));
    test.argument(2, test.random(zone::COLOURS));
}

void a_zone_to_begin(RoutineCase& test) {
    const u32 count = mem_read16(ZONE_COUNT);
    if (!count) {
        test.skip();
        return;
    }
    const u32 zone = mem_read32(ZONE_LIST) + test.random(count) * zone::SIZE;
    test.argument(0, zone);
    test.argument(1, zone::squares(zone));
    test.argument(2, test.random(zone::square_count(zone) + 1u));
}

void a_place_among_zones(RoutineCase& test) {
    const u32 count = mem_read16(ZONE_COUNT);
    if (!count) {
        test.skip();
        return;
    }
    for (u32 i = 0; i < count; i++) set_zone(test, mem_read32(ZONE_LIST) + i * zone::SIZE);
    const u32 answer_at = any_crate(test);
    const u32 from = first_unit() + unit::x.offset;
    set_any_place(test, from);
    test.argument(0, answer_at);
    test.argument(1, from);
}

void crates_lying_about(RoutineCase& test) {
    for (u32 i = 0; i < crates_most(); i++) {
        const u32 crate = crates_at() + i * crate::SIZE;
        set(test, crate::on_pad, crate, test.chance(70) ? crate::NO_PAD : test.random(PADS_ALWAYS_THERE));
        set(test, crate::state, crate, test.pick({0u, 0u, crate::CARRIED, crate::IN_VEHICLE, ~(crate::CARRIED | crate::IN_VEHICLE)}));
    }
}

void a_pad_to_fill(RoutineCase& test) {
    const u32 crate = any_crate(test);
    put_on_pad(test, crate);
    test.argument(0, any_pad(test));
    test.argument(1, crate);
    test.argument(2, test.chance(50) ? crate : 0);
}

void a_crate_to_measure(RoutineCase& test) {
    const u32 crate = any_crate(test);
    set(test, crate::sides, crate, test.random(65536));
    test.argument(0, crate);
    test.argument(1, any_crate(test));
    test.argument(2, test.random(2));
}

// A buddy near a crate and turned to it, more or less, so that the crate is often what it has in front.
void a_buddy_by_a_crate(RoutineCase& test) {
    std::vector<u32> crates_there;
    for (const u32 crate : crates_in_battle())
        if (!(crate::state(crate) & (crate::CARRIED | crate::IN_VEHICLE))) crates_there.push_back(crate);
    if (crates_there.empty()) {
        test.skip();
        return;
    }
    const u32 crate = test.pick(crates_there);
    const u32 buddy = first_unit() + test.random(UNITS_ALWAYS_THERE) * unit::SIZE;
    const u32 crate_middle = crate + crate::BODY + body::POSITION;
    const u32 buddy_middle = buddy + unit::BODY + body::POSITION;
    const u32 towards_crate = test.random(FULL_TURN);
    const s32 sine = maths::sine((s32)towards_crate);
    const s32 cosine = maths::cosine((s32)towards_crate);
    const s32 away = test.random_between(100, 700);
    set(test, position::x, buddy_middle, (u32)(position::x(crate_middle) - away * sine / ONE));
    set(test, position::y, buddy_middle, (u32)position::y(crate_middle));
    set(test, position::z, buddy_middle, (u32)(position::z(crate_middle) - away * cosine / ONE));
    set(test, unit::facing, buddy, (towards_crate + (u32)test.random_between(-200, 200)) % FULL_TURN);
    set(test, unit::touched, buddy, test.chance(70) ? crate : 0);
    test.argument(0, test.chance(70) ? crate : test.pick(crates_there));
    test.argument(1, buddy);
}

// Now and then below 0, as a computer's buddy may ask (square_of, crates_read.cpp)
u32 any_square_number(RoutineCase& test) {
    if (test.chance(10)) return (u32)test.random_between(-2 * (s32)pad::SQUARES, -1);
    return test.random(pad::SQUARES);
}

void a_square_to_find(RoutineCase& test) {
    const u32 pad = any_pad(test);
    set(test, pad::x, pad, test.random(MAP_SIDE));
    set(test, pad::z, pad, test.random(MAP_SIDE));
    test.argument(0, pad);
    test.argument(1, any_crate(test));
    test.argument(2, any_square_number(test));
}

void a_square_to_look_at(RoutineCase& test) {
    const u32 pad = any_pad(test);
    fill_squares(test, pad);
    test.argument(0, pad);
    test.argument(1, any_square_number(test));
}

void a_place_over_a_pad(RoutineCase& test) {
    const u32 pad = any_pad(test);
    const u32 place = first_unit() + unit::x.offset;
    fill_squares(test, pad);
    set(test, position::x, place, (u32)(pad::x(pad) + (s32)test.random(pad::SIDE * SQUARE)));
    set(test, position::y, place, (u32)test.random_between(-2000, 100));
    set(test, position::z, place, (u32)(pad::z(pad) + (s32)test.random(pad::SIDE * SQUARE)));
    test.argument(0, pad);
    test.argument(1, place);
}

void a_pad_with_crates(RoutineCase& test) {
    const u32 pad = any_pad(test);
    const u32 blue_ones = test.pick({0u, 10u, 50u});
    for (u32 i = 0; i < crates_most(); i++) {
        const u32 other_colours = test.pick({0u, 0x80u, 0xC0u});
        const u32 colour = test.chance(blue_ones) ? crate::BLUE : other_colours;
        set(test, crate::flags, crates_at() + i * crate::SIZE, colour | test.random(4));
    }
    fill_squares(test, pad);
    test.argument(0, pad);
}

void a_pile_kind(RoutineCase& test) {
    test.argument(0, test.chance(5) ? 0xFFFFFFFF : test.random(PILE_KINDS));
    test.argument(1, test.random(4));
}

void a_toy(RoutineCase& test) {
    test.argument(0, test.random(6));
    test.argument(1, test.random(40));
}

void a_free_place(RoutineCase& test) {
    if (game_list::full(LIST)) {
        test.skip();
        return;
    }
    const u32 next_free = mem_read16(game_list::free_row(LIST) + 2 * game_list::used(LIST));
    test.argument(0, crates_at() + next_free * crate::SIZE);
    test.argument(1, test.random(2));
}

// A crate of the battle, tied now and then to a pad, a drop zone, a unit and a vehicle. A unit stands for the vehicle: to
// the crate it is just another thing.
void a_crate_with_ties(RoutineCase& test) {
    const std::vector<u32> crates = crates_in_battle();
    if (crates.empty()) {
        test.skip();
        return;
    }
    const u32 crate = test.pick(crates);
    const u32 zones = mem_read16(ZONE_COUNT);
    const u32 any_zone = mem_read32(ZONE_LIST) + test.random(zones) * zone::SIZE;
    const u32 any_unit = first_unit() + test.random(UNITS_ALWAYS_THERE) * unit::SIZE;
    const u32 colour = test.pick({0u, crate::BLUE, crate::BLACK});
    const u32 over = test.chance(20) ? crate::OVER : 0;
    put_on_pad(test, crate);
    if (test.chance(50)) set(test, crate::on_pad, crate, crate::NO_PAD);
    set(test, crate::flags, crate, colour | over | test.random(4));
    set(test, crate::state, crate, test.random(0x2000));
    if (zones && test.chance(50)) set(test, crate::zone, crate, any_zone);
    if (test.chance(50)) set(test, crate::holder, crate, any_unit);
    if (test.chance(50)) set(test, crate::vehicle, crate, any_unit);
    if (test.chance(20)) set(test, thing::skeleton, crate, unit::skeleton(any_unit));   // no crate has one: a unit's
    test.argument(0, crate);
}

void a_crate_and_its_end(RoutineCase& test) {
    a_crate_with_ties(test);
    test.argument(1, test.random(2));
}

void a_crate_and_who_takes_it(RoutineCase& test) {
    a_crate_with_ties(test);
    test.argument(1, first_unit() + test.random(UNITS_ALWAYS_THERE) * unit::SIZE);
}

void a_crate_and_who_may_take_it(RoutineCase& test) {
    a_crate_and_who_takes_it(test);
    if (test.chance(30)) test.argument(1, 0);
}

// Fills a pad at random, as far up as asked, with crates of the battle and piles that do not overlap. Gives those it used.
std::vector<u32> stack_crates(RoutineCase& test, u32 pad, u32 layers) {
    const u32 side = big_pad() ? 3 : 2;
    const u32 full = test.pick({40u, 80u, 100u});
    std::vector<u32> crates = crates_in_battle();
    std::vector<u32> used;
    bool taken[pad::SQUARES] = {};
    for (u32 i = 0; i < pad::SQUARES; i++) set(test, pad::places, pad, i, 0);
    for (u32 y = 0; y < layers; y++)
        for (u32 z = 0; z < side; z++)
            for (u32 x = 0; x < side; x++) {
                if (taken[square_number(x, y, z)] || crates.empty() || !test.chance(full)) continue;
                Box box;
                box.wide = 1 + test.random(test.chance(60) ? 1 : side - x);
                box.high = 1 + test.random(test.chance(60) ? 1 : layers - y);
                box.deep = 1 + test.random(test.chance(60) ? 1 : side - z);
                bool fits = true;
                for (u32 i = 0; i < box.wide * box.high * box.deep; i++) {
                    const u32 square = square_number(x + i % box.wide, y + i / box.wide / box.deep, z + i / box.wide % box.deep);
                    fits = fits && !taken[square];
                }
                if (!fits) box = {1, 1, 1};
                const u32 crate = crates.back();
                crates.pop_back();
                used.push_back(crate);
                for (u32 i = 0; i < box.wide * box.high * box.deep; i++) {
                    const u32 square = square_number(x + i % box.wide, y + i / box.wide / box.deep, z + i / box.wide % box.deep);
                    taken[square] = true;
                    set(test, pad::places, pad, square, crate);
                }
                const u32 colour = test.pick({0u, crate::BLUE});
                const u32 stays = test.chance(20) ? 0x100 : 0;
                const u32 over = test.chance(5) ? crate::OVER : 0;
                set(test, crate::sides, crate, sides_of(box.wide, box.high, box.deep));
                set(test, crate::pad_square, crate, x | y << 8 | z << 16);
                set(test, crate::on_pad, crate, (pad - PAD_TABLE) / pad::SIZE);
                set(test, crate::flags, crate, colour | stays | over | crate::PUT_ON_PAD);
                set(test, body::shape, crate + crate::BODY, test.pick({body::BALL, body::PILLAR, 2u, body::BOX, body::NONE}));
            }
    return used;
}

void two_piles(RoutineCase& test) {
    const u32 pad = any_pad(test);
    const std::vector<u32> crates = stack_crates(test, pad, 2);
    if (crates.size() < 2) {
        test.skip();
        return;
    }
    const u32 first = test.pick(crates);
    const u32 other = test.pick(crates);
    if (first == other) {
        test.skip();
        return;
    }
    test.argument(0, pad);
    test.argument(1, first);
    test.argument(2, other);
    test.argument(3, 1u << test.random(6));
}

// A crate of the battle, on a pad among others or loose.
u32 a_crate_somewhere(RoutineCase& test, u32 on_a_pad) {
    std::vector<u32> crates = test.chance(on_a_pad) ? stack_crates(test, any_pad(test), 2) : crates_in_battle();
    if (crates.empty()) crates = crates_in_battle();
    if (crates.empty()) {
        test.skip();
        return 0;
    }
    return test.pick(crates);
}

// ------------------------------------------------------------------ how a crate moves

void set_place(RoutineCase& test, u32 crate, s32 x, s32 y, s32 z) {
    for (const u32 at : {crate + crate::POSITION, crate + crate::BODY + body::POSITION}) {
        set(test, position::x, at, (u32)x);
        set(test, position::y, at, (u32)y);
        set(test, position::z, at, (u32)z);
    }
}

void any_motion(RoutineCase& test, u32 crate) {
    set(test, crate::speed_x, crate, (u32)test.random_between(-300, 300));
    set(test, crate::speed_y, crate, (u32)test.random_between(-8000, 12000));
    set(test, crate::speed_z, crate, (u32)test.random_between(-300, 300));
    set(test, crate::push, crate, test.chance(40) ? 0 : test.random(60));
    set(test, thing::heading, crate, test.random(FULL_TURN));
    set(test, crate::tilt_x, crate, test.random(FULL_TURN));
    set(test, crate::facing, crate, test.random(FULL_TURN));
    for (u32 way = 0; way < 3; way++) {
        const s32 at_rest = way == 1 ? ONE : 0;
        set(test, crate::lean, crate, way, (u32)(at_rest + (test.chance(20) ? 0 : test.random_between(-400, 400))));
        set(test, crate::lean_speed, crate, way, (u32)(test.chance(20) ? 0 : test.random_between(-300, 300)));
    }
}

// Some crates of the battle in a row behind a vehicle; the case is about one of them.
void a_crate_of_a_row(RoutineCase& test) {
    std::vector<u32> crates = crates_in_battle();
    const std::vector<u32> vehicles = vehicles_in_battle();
    if (crates.empty() || vehicles.empty()) {
        test.skip();
        return;
    }
    const u32 vehicle = test.pick(vehicles);
    const u32 in_row = 1 + test.random(std::min((u32)crates.size(), vehicle::crate_at.count));
    const u32 which = test.random(in_row);
    set(test, vehicle::crates, vehicle, in_row);
    for (u32 place = 0; place < in_row; place++) {
        const u32 crate = crates[place];
        const s32 far = 200 + 300 * (s32)place;
        set(test, vehicle::crate_at, vehicle, place, crate);
        set(test, crate::vehicle, crate, vehicle);
        set(test, crate::state, crate, crate::IN_VEHICLE);
        set(test, crate::on_pad, crate, crate::NO_PAD);
        set(test, crate::flags, crate, 0);
        set(test, body::shape, crate + crate::BODY, body::NONE);
        any_motion(test, crate);
        set(test, crate::speed_y, crate, (u32)test.random_between(-300, 300));
        set_place(test, crate, thing::x(vehicle) + test.random_between(-far, far), thing::y(vehicle) + test.random_between(-300, 50),
                  thing::z(vehicle) + test.random_between(-far, far));
        if (place == which) test.argument(0, crate);
    }
}

void a_crate_under_parachute(RoutineCase& test) {
    const u32 crate = a_crate_somewhere(test, 0);
    if (!crate) return;
    any_motion(test, crate);
    set_place(test, crate, crate::x(crate), crate::y(crate) - (s32)test.random(3000), crate::z(crate));
    set(test, crate::landing_x, crate, (u32)(s32)crate::x(crate));
    set(test, crate::landing_z, crate, (u32)(s32)crate::z(crate));
    set(test, crate::swing_angle, crate, test.random(65536));
    set(test, crate::swing, crate, test.random(160));
    set(test, crate::flags, crate, crate::PARACHUTE | test.pick({0u, crate::BLUE}));
    set(test, crate::on_pad, crate, crate::NO_PAD);
    set(test, crate::state, crate, test.random(0x100) & ~crate::CARRIED);
    test.argument(0, crate);
}

void two_crates_of_a_row(RoutineCase& test) {
    const std::vector<u32> crates = crates_in_battle();
    if (crates.size() < 2) {
        test.skip();
        return;
    }
    const u32 crate = test.pick(crates);
    const u32 other = test.pick(crates);
    const s32 near = 300;
    any_motion(test, crate);
    any_motion(test, other);
    set_place(test, crate, crate::x(other) + test.random_between(-near, near), crate::y(other), crate::z(other) + test.random_between(-near, near));
    const u32 shape_that_crates_never_have = 2;
    for (const u32 one : {crate, other}) {
        const u32 shape = test.pick({body::BALL, body::PILLAR, body::PILLAR, body::BOX, body::NONE});
        set(test, body::shape, one + crate::BODY, test.chance(5) ? shape_that_crates_never_have : shape);
    }
    test.argument(0, crate);
    test.argument(1, other);
}

void nothing_to_draw(RoutineCase&) {}

void a_list_with_room(RoutineCase& test) {
    if (test.chance(20)) set(test, game_list::used, LIST, crates_most());
}

void a_crate_of_the_list(RoutineCase& test) {
    const std::vector<u32> crates = crates_in_battle();
    if (crates.empty()) test.skip();
    else test.argument(0, test.pick(crates));
}

// Some crates of the battle are over, with a bang or without, and now and then one is a mission's.
void crates_that_are_over(RoutineCase& test) {
    for (const u32 crate : crates_in_battle()) {
        const u32 over = test.pick({0u, 0u, crate::OVER, crate::OVER | crate::WITH_A_BANG});
        const u32 black = test.chance(20) ? crate::BLACK : 0;
        set(test, crate::flags, crate, (crate::flags(crate) & ~crate::COLOURS) | over | black);
    }
}

void all_crates_to_remove(RoutineCase& test) {
    crates_that_are_over(test);
    test.argument(0, test.random(2));
    test.argument(1, test.random(2));
}

// No battle tried here has a mission's black crate: this gives it one, with the squares of its first drop zone.
void a_black_crate_due(RoutineCase& test) {
    const u32 BLACK_DUE = ra(0x80119C08u);
    const u32 BLACK_WAIT = ra(0x80119C0Cu);
    const u32 BLACK_SQUARE_COUNT = ra(0x80119C18u);
    const u32 BLACK_SQUARES = ra(0x80119C1Cu);
    const u32 zones = mem_read16(ZONE_COUNT);
    if (!zones) {
        test.skip();
        return;
    }
    const u32 zone = mem_read32(ZONE_LIST);
    test.set32(BLACK_DUE, test.chance(70));
    test.set16(BLACK_WAIT, test.pick({0u, 0u, 1u, 125u}));
    test.set16(BLACK_SQUARE_COUNT, test.chance(80) ? zone::square_count(zone) : 0);
    test.set32(BLACK_SQUARES, zone::squares(zone));
    for (u32 i = 0; i < zones; i++) set_zone(test, zone + i * zone::SIZE);
    a_list_with_room(test);
}

void a_step_of_all(RoutineCase& test) {
    crates_that_are_over(test);
    if (test.chance(30)) a_black_crate_due(test);
}

void a_place_among_crates(RoutineCase& test) {
    const u32 answer_at = PAD_TABLE;                     // anywhere the comparison looks
    const u32 from = first_unit() + unit::x.offset;
    const u32 near = 4000 * 4000;
    const u32 far = 30000 * 30000;
    set_any_place(test, from);
    for (const u32 crate : crates_in_battle()) set_any_place(test, crate + crate::POSITION);
    test.argument(0, answer_at);
    test.argument(1, from);
    test.argument(2, test.pick({0u, near}));
    test.argument(3, test.pick({0u, near, far}));
}

void a_pile_to_drop(RoutineCase& test) {
    const u32 pad = any_pad(test);
    const u32 orders = 40;                          // more than there are: the last ones come again
    fill_squares(test, pad);
    if (test.chance(10)) set(test, game_list::used, LIST, crates_dropped_most());
    test.argument(0, pad);
    test.argument(1, test.random(orders));
    test.argument(2, test.random(2));
}

void a_crate_and_what_is_gone(RoutineCase& test) {
    a_crate_with_ties(test);
    if (test.skipped()) return;
    const u32 crate = test.pick(crates_in_battle());
    const u32 any_unit = first_unit() + test.random(UNITS_ALWAYS_THERE) * unit::SIZE;
    const u32 touched = 180;
    set(test, crate::holder, crate, test.chance(40) ? any_unit : 0);
    set(test, crate::vehicle, crate, test.chance(60) ? any_unit : 0);
    if (test.chance(50)) test.set32(crate + touched, any_unit);
    test.argument(0, crate);
    test.argument(1, any_unit);
}

void a_zone_and_its_crate(RoutineCase& test) {
    a_zone(test);
    const u32 crate = any_crate(test);
    set(test, crate::flags, crate, test.pick({0u, crate::BLUE, crate::BLACK}));
    test.argument(1, crate);
}

void a_zone_to_end(RoutineCase& test) {
    a_zone(test);
    test.argument(1, 0);                            // its memory is not its own: all zones are in one piece
}

void a_pad_to_begin(RoutineCase& test) {
    const u32 pad = any_pad(test);
    set(test, pad::x, pad, (u32)test.random_between(-10000, 10000));
    set(test, pad::z, pad, (u32)test.random_between(-10000, 10000));
    set(test, pad::width, pad, test.random(1000));
    set(test, pad::depth, pad, test.random(1000));
    test.argument(0, pad);
}

void a_pad_to_end(RoutineCase& test) {
    test.argument(0, any_pad(test));
    test.argument(1, 0);
}

// The records end, or begin; asked by anyone but the program itself the routine does nothing.
void records_of_the_program(RoutineCase& test) {
    test.argument(0, test.random(2));
    test.argument(1, test.chance(90) ? 0xFFFF : test.random(0xFFFF));
}

void a_set_of_toys(RoutineCase& test) {
    const u32 set_at = any_crate(test);
    const u32 toys = 60;
    const u32 numbers = 12;
    for (u32 i = 0; i < numbers; i++) {
        const bool blue = i % 2;
        test.set16(set_at + 4 + 2 * i, blue && test.chance(30) ? 0xFFFF : test.random(toys));
    }
    test.argument(0, set_at);
}

void a_kind_of_toy(RoutineCase& test) { test.argument(0, test.random(5)); }

const RoutineTests tests("crates", {
    {"crate_order_box", ra(0x800E4C50u), crate_order_box, ANSWERS, an_order},
    {"crate_zone_nearest", ra(0x800E4DC8u), crate_zone_nearest, ANSWERS, a_place_among_zones},
    {"crate_count_loose", ra(0x800E4F14u), crate_count_loose, ANSWERS, crates_lying_about},
    {"crate_pad_fill", ra(0x800E5DD4u), crate_pad_fill, NO_ANSWER, a_pad_to_fill},
    {"crate_size", ra(0x800E8B94u), crate_size, NO_ANSWER, a_crate_to_measure},
    {"crate_first_ahead", ra(0x800E91ECu), crate_first_ahead, ANSWERS, a_buddy_by_a_crate},
    {"crate_square_middle", ra(0x800E939Cu), crate_square_middle, NO_ANSWER, a_square_to_find},
    {"crate_on_square", ra(0x800E942Cu), crate_on_square, ANSWERS, a_square_to_look_at},
    {"crate_top", ra(0x800E9AC8u), crate_top, ANSWERS, a_place_over_a_pad},
    {"crate_blue_on_pad", ra(0x800E9C14u), crate_blue_on_pad, ANSWERS, a_pad_with_crates},
    {"crate_squares_taken", ra(0x800E9CA0u), crate_squares_taken, ANSWERS, a_pad_with_crates},
    {"crate_zone_open", ra(0x800EA254u), crate_zone_open, ANSWERS, a_zone},
    {"crate_toy", ra(0x800EA494u), crate_toy, ANSWERS, a_pile_kind},
    {"crate_toy_place", ra(0x800EA4DCu), crate_toy_place, ANSWERS, a_toy},
    {"crate_begin", ra(0x800E423Cu), crate_begin, ANSWERS, a_free_place},
    {"crate_end", ra(0x800E67A0u), crate_end, NO_ANSWER, a_crate_and_its_end},
    {"crate_leave_all", ra(0x800E6838u), crate_leave_all, NO_ANSWER, a_crate_with_ties},
    {"crate_set_holder", ra(0x800E68A0u), crate_set_holder, NO_ANSWER, a_crate_and_who_may_take_it},
    {"crate_picked_up", ra(0x800E4438u), crate_picked_up, NO_ANSWER, a_crate_and_who_takes_it},
    {"crate_into_vehicle", ra(0x800E6B64u), crate_into_vehicle, NO_ANSWER, a_crate_and_who_may_take_it},
    {"crate_out_of_vehicle", ra(0x800E6C58u), crate_out_of_vehicle, NO_ANSWER, a_crate_with_ties},
    {"crate_make_black", ra(0x800E9120u), crate_make_black, NO_ANSWER, a_crate_with_ties},
    {"crate_zone_begin", ra(0x800E9D58u), crate_zone_begin, NO_ANSWER, a_zone_to_begin},
    {"crate_zone_drop", ra(0x800E9E58u), crate_zone_drop, NO_ANSWER, a_zone_to_drop_in},
    {"crate_zone_step", ra(0x800EA0F0u), crate_zone_step, NO_ANSWER, a_zone_to_drop_in},
    {"crate_join_two", ra(0x800E62F4u), crate_join_two, ANSWERS, two_piles},
    {"crate_follow_vehicle", ra(0x800E7008u), crate_follow_vehicle, NO_ANSWER, a_crate_of_a_row},
    {"crate_swing_down", ra(0x800E78D8u), crate_swing_down, NO_ANSWER, a_crate_under_parachute},
    {"crate_stop_at", ra(0x800E8EDCu), crate_stop_at, NO_ANSWER, two_crates_of_a_row},
    {"crate_make_blue", ra(0x800E6C94u), crate_make_blue, NO_ANSWER, a_crate_with_ties},
    {"crate_list_begin", ra(0x800E449Cu), crate_list_begin, NO_ANSWER, nothing_to_draw},
    {"crate_sky_begin", ra(0x800E44C4u), crate_sky_begin, NO_ANSWER, nothing_to_draw},
    {"crate_take_place", ra(0x800E2280u), crate_take_place, ANSWERS, a_list_with_room},
    {"crate_give_back_place", ra(0x800E47B0u), crate_give_back_place, NO_ANSWER, a_crate_of_the_list},
    {"crate_step_all", ra(0x800E47D8u), crate_step_all, NO_ANSWER, a_step_of_all},
    {"crate_remove_all", ra(0x800E490Cu), crate_remove_all, NO_ANSWER, all_crates_to_remove},
    {"crate_step_sky", ra(0x800E49E8u), crate_step_sky, NO_ANSWER, a_black_crate_due},
    {"crate_nearest", ra(0x800E4CA8u), crate_nearest, ANSWERS, a_place_among_crates},
    {"crate_black_opened", ra(0x800E4FA8u), crate_black_opened, ANSWERS, nothing_to_draw},
    {"crate_drop_pile", ra(0x800E500Cu), crate_drop_pile, ANSWERS, a_pile_to_drop},
    {"crate_records", ra(0x800E52E8u), crate_records, NO_ANSWER, records_of_the_program},
    {"crate_record_begin", ra(0x800E66C0u), crate_record_begin, ANSWERS, a_crate_of_the_list},
    {"crate_thing_gone", ra(0x800E85F8u), crate_thing_gone, NO_ANSWER, a_crate_and_what_is_gone},
    {"crate_pad_record_begin", ra(0x800E9288u), crate_pad_record_begin, ANSWERS, a_pad_to_begin},
    {"crate_pad_end", ra(0x800E9374u), crate_pad_end, NO_ANSWER, a_pad_to_end},
    {"crate_zone_end", ra(0x800E9D30u), crate_zone_end, NO_ANSWER, a_zone_to_end},
    {"crate_zone_lost_one", ra(0x800EA0C8u), crate_zone_lost_one, NO_ANSWER, a_zone_and_its_crate},
    {"crate_toys_begin", ra(0x800EA2DCu), crate_toys_begin, NO_ANSWER, a_set_of_toys},
    {"crate_any_toy", ra(0x800EA584u), crate_any_toy, ANSWERS, a_kind_of_toy},
    {"crate_kind", ra(0x800E68F4u), crate_kind, ANSWERS, nothing_to_draw},
    {"crate_sort", ra(0x800E68FCu), crate_sort, ANSWERS, nothing_to_draw},
    {"crate_says_no", ra(0x800E8C1Cu), crate_says_no, ANSWERS, nothing_to_draw},
    {"crate_pad_kind", ra(0x800E9C04u), crate_pad_kind, ANSWERS, nothing_to_draw},
    {"crate_pad_sort", ra(0x800E9C0Cu), crate_pad_sort, ANSWERS, nothing_to_draw},
    {"crate_pad_says_no", ra(0x800E9D28u), crate_pad_says_no, ANSWERS, nothing_to_draw},
});
} // namespace
