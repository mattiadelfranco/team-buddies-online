// crates_test.cpp - test harness: the cases on which the crates' routines (crates.h) are compared with the game's own
// (routine_test.h). Each takes crates, pads and zones of the battle and draws at random what the routine reads.
#include "crates.h"
#include "region.h"
#include "routine_test.h"

using namespace crates;

namespace {
const u32 LIST = ra(0x8011603Cu);                // of the crates (namespace game_list)
const u32 PADS = ra(0x801166A0u);
const u32 ZONE_COUNT = ra(0x80117790u);          // u16
const u32 ZONE_LIST = ra(0x80117794u);           // the address of the first zone
const u32 STEP_NOW = ra(0x800BDF98u);
const u32 UNITS_OF_GAME = ra(0x80110058u);        // the game's own list; a battle with more of them has its own
const u32 UNITS_ALWAYS_THERE = 4;                // no battle has fewer
const u32 PADS_ALWAYS_THERE = 4;
const u32 PILE_ORDERS = 18;
const u32 PILE_KINDS = 20;                       // two more than there are: those are the hidden toys
constexpr s32 MAP_SIDE = 64 * 512;
const u32 SINE_AND_COSINE = ra(0x80014E9Cu);     // for each angle two s16
constexpr u32 FULL_TURN = 4096;
constexpr s32 ONE = 4096;                        // what stands for 1 in a sine

template <class T> void set(RoutineCase& test, const Field<T>& field, u32 record, u32 value) {
    if constexpr (sizeof(T) == 2) test.set16(record + field.offset, value);
    else test.set32(record + field.offset, value);
}
template <class T> void set(RoutineCase& test, const Fields<T>& fields, u32 record, u32 index, u32 value) {
    set(test, Field<T>(fields.offset + index * (u32)sizeof(T)), record, value);
}

u32 first_unit() { return units_moved() ? units_at() : UNITS_OF_GAME; }
u32 any_crate(RoutineCase& test) { return crates_at() + test.random(crates_most()) * crate::SIZE; }

std::vector<u32> crates_in_battle() {
    std::vector<u32> crates;
    for (u32 place = game_list::first(LIST); place != game_list::END; place = game_list::next(LIST, place))
        crates.push_back(crates_at() + place * crate::SIZE);
    return crates;
}

u32 any_pad(RoutineCase& test) { return PADS + test.random(PADS_ALWAYS_THERE) * pad::SIZE; }
u32 sides_of(u32 wide, u32 high, u32 deep) { return wide | high << 2 | deep << 4; }

void set_any_place(RoutineCase& test, u32 at) {
    set(test, position::x, at, test.random(MAP_SIDE));
    set(test, position::y, at, (u32)test.random_between(-2000, 100));
    set(test, position::z, at, test.random(MAP_SIDE));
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

void a_crate_on_a_pad(RoutineCase& test) {
    const u32 crate = any_crate(test);
    put_on_pad(test, crate);
    fill_squares(test, PADS);
    test.argument(0, crate);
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

void a_crate_and_its_pad(RoutineCase& test) {
    const u32 crate = any_crate(test);
    set(test, crate::on_pad, crate, test.chance(30) ? crate::NO_PAD : test.random(PADS_ALWAYS_THERE));
    test.argument(0, crate);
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
    const u32 sine_and_cosine = SINE_AND_COSINE + 4 * towards_crate;
    const s32 sine = (s16)mem_read16(sine_and_cosine);
    const s32 cosine = (s16)mem_read16(sine_and_cosine + 2);
    const s32 away = test.random_between(100, 700);
    set(test, position::x, buddy_middle, (u32)(position::x(crate_middle) - away * sine / ONE));
    set(test, position::y, buddy_middle, (u32)position::y(crate_middle));
    set(test, position::z, buddy_middle, (u32)(position::z(crate_middle) - away * cosine / ONE));
    set(test, unit::facing, buddy, (towards_crate + (u32)test.random_between(-200, 200)) % FULL_TURN);
    set(test, unit::touched, buddy, test.chance(70) ? crate : 0);
    test.argument(0, test.chance(70) ? crate : test.pick(crates_there));
    test.argument(1, buddy);
}

void a_square_to_find(RoutineCase& test) {
    const u32 pad = any_pad(test);
    set(test, pad::x, pad, test.random(MAP_SIDE));
    set(test, pad::z, pad, test.random(MAP_SIDE));
    test.argument(0, pad);
    test.argument(1, any_crate(test));
    test.argument(2, test.random(pad::SQUARES));
}

void a_square_to_look_at(RoutineCase& test) {
    const u32 pad = any_pad(test);
    fill_squares(test, pad);
    test.argument(0, pad);
    test.argument(1, test.random(pad::SQUARES));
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

const RoutineTests tests(OURS_CRATES, {
    {"crate_order_box", ra(0x800E4C50u), ANSWERS, an_order},
    {"crate_zone_nearest", ra(0x800E4DC8u), ANSWERS, a_place_among_zones},
    {"crate_count_loose", ra(0x800E4F14u), ANSWERS, crates_lying_about},
    {"crate_pad_leave", ra(0x800E5D60u), NO_ANSWER, a_crate_on_a_pad},
    {"crate_pad_fill", ra(0x800E5DD4u), NO_ANSWER, a_pad_to_fill},
    {"crate_size", ra(0x800E8B94u), NO_ANSWER, a_crate_to_measure},
    {"crate_pad_of", ra(0x800E91B0u), ANSWERS, a_crate_and_its_pad},
    {"crate_first_ahead", ra(0x800E91ECu), ANSWERS, a_buddy_by_a_crate},
    {"crate_square_middle", ra(0x800E939Cu), NO_ANSWER, a_square_to_find},
    {"crate_on_square", ra(0x800E942Cu), ANSWERS, a_square_to_look_at},
    {"crate_top", ra(0x800E9AC8u), ANSWERS, a_place_over_a_pad},
    {"crate_blue_on_pad", ra(0x800E9C14u), ANSWERS, a_pad_with_crates},
    {"crate_squares_taken", ra(0x800E9CA0u), ANSWERS, a_pad_with_crates},
    {"crate_zone_open", ra(0x800EA254u), ANSWERS, a_zone},
    {"crate_toy", ra(0x800EA494u), ANSWERS, a_pile_kind},
    {"crate_toy_place", ra(0x800EA4DCu), ANSWERS, a_toy},
    {"crate_begin", ra(0x800E423Cu), ANSWERS, a_free_place},
    {"crate_end", ra(0x800E67A0u), NO_ANSWER, a_crate_and_its_end},
    {"crate_leave_all", ra(0x800E6838u), NO_ANSWER, a_crate_with_ties},
    {"crate_set_holder", ra(0x800E68A0u), NO_ANSWER, a_crate_and_who_may_take_it},
    {"crate_picked_up", ra(0x800E4438u), NO_ANSWER, a_crate_and_who_takes_it},
    {"crate_into_vehicle", ra(0x800E6B64u), NO_ANSWER, a_crate_and_who_may_take_it},
    {"crate_out_of_vehicle", ra(0x800E6C58u), NO_ANSWER, a_crate_with_ties},
    {"crate_make_black", ra(0x800E9120u), NO_ANSWER, a_crate_with_ties},
    {"crate_zone_begin", ra(0x800E9D58u), NO_ANSWER, a_zone_to_begin},
    {"crate_zone_drop", ra(0x800E9E58u), NO_ANSWER, a_zone_to_drop_in},
    {"crate_zone_step", ra(0x800EA0F0u), NO_ANSWER, a_zone_to_drop_in},
    {"crate_make_blue", ra(0x800E6C94u), NO_ANSWER, a_crate_with_ties},
});
} // namespace
