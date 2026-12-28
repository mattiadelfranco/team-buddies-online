// crates_test.cpp - test harness: the cases on which the crates' routines (crates.h) are compared with the game's own
// (routine_test.h). Each takes crates, pads and zones of the battle and draws at random what the routine reads.
#include "crates.h"
#include "region.h"
#include "routine_test.h"
#include <algorithm>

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
const u32 BATTLE_RULES = ra(0x8004D904u);
const u32 ALL_CRATES_BLUE = 0x08000000;
const u32 SMALL_PILES_OF_THEIR_OWN = 0x00800000;
const u32 SHOT_ROUTINES = ra(0x800C7F44u);
const u32 BLOW_ROUTINES = ra(0x800C81E4u);
const u32 SECOND_BLOW_ROUTINES = ra(0x800C8134u);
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

std::vector<u32> vehicles_in_battle() {
    const u32 vehicle_list = ra(0x8011736Cu);
    const u32 vehicles_at = ra(0x80117EF4u);     // -> the vehicles
    std::vector<u32> vehicles;
    for (u32 place = game_list::first(vehicle_list); place != game_list::END; place = game_list::next(vehicle_list, place))
        vehicles.push_back(mem_read32(vehicles_at) + place * vehicle_size());
    return vehicles;
}

u32 any_pad(RoutineCase& test) { return PADS + test.random(PADS_ALWAYS_THERE) * pad::SIZE; }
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
                set(test, crate::on_pad, crate, (pad - PADS) / pad::SIZE);
                set(test, crate::flags, crate, colour | stays | over | crate::PUT_ON_PAD);
                set(test, body::shape, crate + crate::BODY, test.pick({body::BALL, body::PILLAR, 2u, body::BOX, body::NONE}));
            }
    return used;
}

void a_crate_among_others(RoutineCase& test) {
    const std::vector<u32> crates = stack_crates(test, any_pad(test), 2);
    if (crates.empty()) {
        test.skip();
        return;
    }
    const u32 crate = test.pick(crates);
    if (test.chance(5)) set(test, crate::on_pad, crate, crate::NO_PAD);
    test.argument(0, crate);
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

void a_pile_and_its_pad(RoutineCase& test) {
    const u32 pad = any_pad(test);
    const std::vector<u32> crates = stack_crates(test, pad, 3);
    if (crates.empty()) {
        test.skip();
        return;
    }
    test.argument(0, pad);
    test.argument(1, test.pick(crates));
}

void a_full_pad(RoutineCase& test) {
    const u32 pad = any_pad(test);
    stack_crates(test, pad, 3);
    test.argument(0, pad);
}

// A crate over a pad, or just beside it.
void a_crate_coming_down(RoutineCase& test) {
    const u32 pad = any_pad(test);
    const u32 crate = any_crate(test);
    const u32 rules = mem_read32(BATTLE_RULES);
    const s32 beside = 64;
    fill_squares(test, pad);
    set(test, pad::off, pad, test.chance(10));
    set(test, crate::x, crate, (u32)(pad::x(pad) + test.random_between(-beside, pad::width(pad) + beside)));
    set(test, crate::z, crate, (u32)(pad::z(pad) + test.random_between(-beside, pad::depth(pad) + beside)));
    set(test, crate::flags, crate, test.random(0x200));
    test.set32(BATTLE_RULES, test.chance(50) ? rules | ALL_CRATES_BLUE : rules);
    test.argument(0, crate);
    test.argument(1, test.chance(50) ? first_unit() + unit::x.offset : 0);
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

// The number of a turret whose model this battle has loaded, 0 when it has none.
u32 loaded_turret() {
    const u32 first_turret = 30;
    const u32 turrets_end = 46;
    const u32 model_of_vehicle = mem_read32(ra(0x800BE56Cu) + 4 * 3);   // for each vehicle an s16, -1 not loaded
    if (!model_of_vehicle) return 0;
    for (u32 number = first_turret; number < turrets_end; number++)
        if ((s16)mem_read16(model_of_vehicle + 2 * number) >= 0) return number;
    return 0;
}

// Every pile gives a turret, as only a level with recipes of its own has it. A player's is packed; a computer's stands
// beside the pad, or is lost when the pad is where no ground is left.
void a_turret_to_open(RoutineCase& test) {
    const std::vector<u32> crates = stack_crates(test, PADS, 2);
    const u32 turret = loaded_turret();
    if (crates.empty() || !turret) {
        test.skip();
        return;
    }
    const u32 toys_of_piles = ra(0x80117E94u);
    const u32 toy = mem_read32(toys_of_piles);
    const u32 crate = test.pick(crates);
    const u32 who = first_unit() + test.random(UNITS_ALWAYS_THERE) * unit::SIZE;
    const s32 beyond_the_map = 20000;
    set(test, toy::kind, toy, toy::VEHICLE);
    set(test, toy::number, toy, turret);
    for (u32 kind = 0; kind < PILE_ORDERS; kind++) test.set32(toys_of_piles + 4 * kind, toy);
    set(test, crate::flags, crate, test.pick({0u, crate::BLUE, crate::BLACK}));
    set(test, unit::control, who, test.pick({unit::BY_PLAYER, unit::BY_COMPUTER, unit::BY_COMPUTER}));
    if (test.chance(50)) set(test, unit::in_hand, who, 0);
    set(test, team::pad, unit::team(who), PADS);
    if (test.chance(40)) {
        set(test, pad::x, PADS, (u32)beyond_the_map);
        set(test, crate::x, crate, (u32)(beyond_the_map + pad::width(PADS) / 2));
        set(test, crate::z, crate, (u32)(pad::z(PADS) + pad::depth(PADS) / 2));
    }
    test.argument(0, crate);
    test.argument(1, who);
}

void a_crate_to_open(RoutineCase& test) {
    if (test.chance(20)) {
        a_turret_to_open(test);
        return;
    }
    const u32 crate = a_crate_somewhere(test, 70);
    if (!crate) return;
    const u32 rules = mem_read32(BATTLE_RULES);
    const u32 colour = test.pick({0u, crate::BLUE, crate::BLACK});
    const u32 gives = test.chance(60) ? 1u << (crate::BLACK_GIVES_SHIFT + test.random(9)) : 0;
    set(test, crate::flags, crate, colour | (colour == crate::BLACK ? gives : 0));
    if (test.chance(20)) test.set32(BATTLE_RULES, rules ^ SMALL_PILES_OF_THEIR_OWN);
    test.argument(0, crate);
    test.argument(1, first_unit() + test.random(UNITS_ALWAYS_THERE) * unit::SIZE);
}

void a_crate_to_put_down(RoutineCase& test) {
    const std::vector<u32> crates = crates_in_battle();
    if (crates.empty()) {
        test.skip();
        return;
    }
    const u32 crate = test.pick(crates);
    const u32 pad = any_pad(test);
    const u32 place = first_unit() + unit::x.offset;
    const s32 beside = 300;
    const std::vector<u32> vehicles = vehicles_in_battle();
    if (test.chance(30)) {
        set_any_place(test, place);
    } else if (test.chance(20) && !vehicles.empty()) {
        const u32 in_the_way = test.pick(vehicles);
        set(test, position::x, place, (u32)(s32)thing::x(in_the_way));
        set(test, position::y, place, (u32)(s32)thing::y(in_the_way));
        set(test, position::z, place, (u32)(s32)thing::z(in_the_way));
        // what counts is where its body is, and that is where whoever carried it had it
        set(test, body::shape, crate + crate::BODY, body::PILLAR);
        set(test, position::x, crate + crate::BODY + body::POSITION, (u32)(s32)thing::x(in_the_way));
        set(test, position::y, crate + crate::BODY + body::POSITION, (u32)(s32)thing::y(in_the_way));
        set(test, position::z, crate + crate::BODY + body::POSITION, (u32)(s32)thing::z(in_the_way));
    } else {
        fill_squares(test, pad);
        set(test, position::x, place, (u32)(pad::x(pad) + test.random_between(-beside, pad::width(pad) + beside)));
        set(test, position::z, place, (u32)(pad::z(pad) + test.random_between(-beside, pad::depth(pad) + beside)));
    }
    set(test, crate::on_pad, crate, crate::NO_PAD);
    set(test, crate::state, crate, crate::CARRIED);
    test.argument(0, crate);
    test.argument(1, place);
}

void a_crate_to_throw(RoutineCase& test) {
    const u32 crate = a_crate_somewhere(test, 50);
    if (!crate) return;
    if (test.chance(10)) set(test, crate::state, crate, crate::IN_VEHICLE);
    if (test.chance(30)) set(test, crate::holder, crate, first_unit() + test.random(UNITS_ALWAYS_THERE) * unit::SIZE);
    test.argument(0, crate);
    test.argument(1, test.random(65536));
    test.argument(2, test.random(400));
    test.argument(3, (u32)test.random_between(-400, 100));
}

// Its type is made harder or softer for the case.
void a_crate_and_a_vehicle(RoutineCase& test) {
    const u32 crate = a_crate_somewhere(test, 30);
    const std::vector<u32> vehicles = vehicles_in_battle();
    if (!crate || vehicles.empty()) {
        test.skip();
        return;
    }
    const u32 vehicle = test.pick(vehicles);
    set(test, crate::sides, crate, crate::SINGLE);
    set(test, vehicle::ramming, vehicle, test.pick({0u, vehicle::RAMS, vehicle::RAMS_HARD}));
    set(test, vehicle_type::ram_force, vehicle::type(vehicle), test.random(40));
    set(test, crate::x, crate, (u32)(thing::x(vehicle) + test.random_between(-300, 300)));
    set(test, crate::z, crate, (u32)(thing::z(vehicle) + test.random_between(-300, 300)));
    test.argument(0, crate);
    test.argument(1, vehicle);
}

// What hits it is a vehicle, another crate, or one that is made to look like a shot: only the table of its routines
// and a few of its fields count.
void a_crate_and_what_hits_it(RoutineCase& test) {
    if (test.chance(20)) {
        a_crate_and_a_vehicle(test);
        return;
    }
    const u32 crate = a_crate_somewhere(test, 60);
    const std::vector<u32> crates = crates_in_battle();
    if (!crate || crates.size() < 2) {
        test.skip();
        return;
    }
    u32 hitter = test.pick(crates);
    while (hitter == crate) hitter = test.pick(crates);
    const u32 owner = first_unit() + test.random(UNITS_ALWAYS_THERE) * unit::SIZE;
    const u32 kind = test.random(4);
    const u32 made_up_type = crates_at() + (crates_most() - 1) * crate::SIZE;   // the last place of the list is free
    const u32 kind_of_shot = test.pick({shot_type::RAY, shot_type::STRAIGHT});
    if (kind == 0) {
        set(test, crate::flags, hitter, test.pick({0u, crate::STAYS}));
    } else {
        set(test, shot::routines, hitter, test.pick({SHOT_ROUTINES, BLOW_ROUTINES, SECOND_BLOW_ROUTINES}));
        set(test, shot::type, hitter, made_up_type);
        test.set16(made_up_type + shot_type::kind.offset - 1, kind_of_shot << 8 | test.random(256));   // a byte, the second of two
        test.set16(made_up_type + shot_type::damage.offset, test.random(65536));
        set(test, shot_type::push, made_up_type, test.random(30));
        set(test, shot_type::reach, made_up_type, test.random(200));
        set(test, shot::owner, hitter, test.chance(70) ? owner : 0);
        set(test, shot::state, hitter, test.random(32));
    }
    set(test, crate::x, hitter, (u32)(crate::x(crate) + test.random_between(-300, 300)));
    set(test, crate::z, hitter, (u32)(crate::z(crate) + test.random_between(-300, 300)));
    if (test.chance(5)) set(test, crate::state, crate, crate::CARRIED);
    test.argument(0, crate);
    test.argument(1, hitter);
}

void a_pile_to_break(RoutineCase& test) {
    const std::vector<u32> crates = stack_crates(test, any_pad(test), 2);
    if (crates.empty()) {
        test.skip();
        return;
    }
    const u32 pile = test.pick(crates);
    set(test, crate::flags, pile, test.pick({0u, crate::GIVES_NOTHING}));
    if (test.chance(30)) set(test, game_list::used, LIST, crates_dropped_most());   // hidden toys come out instead
    test.argument(0, pile);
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

// A single crate beside, over or inside something it can fly into: another crate, now and then on a pad, a unit, a vehicle.
void beside_something(RoutineCase& test, u32 crate) {
    const std::vector<u32> pad_crates = stack_crates(test, any_pad(test), 2);
    const std::vector<u32> vehicles = vehicles_in_battle();
    std::vector<u32> things = crates_in_battle();
    for (u32 i = 0; i < UNITS_ALWAYS_THERE; i++) things.push_back(first_unit() + i * unit::SIZE);
    if (test.chance(50) && !pad_crates.empty()) things = pad_crates;
    else if (test.chance(30) && !vehicles.empty()) things = vehicles;
    const u32 thing = test.pick(things);
    if (thing == crate) return;
    if (things == vehicles && test.chance(30)) set(test, vehicle::number, thing, vehicle::FLINGS_CRATES);
    const s32 near = test.pick({60, 350});
    const s32 x = thing::x(thing) + test.random_between(-near, near);
    const s32 y = thing::y(thing) + test.random_between(-500, 60);
    const s32 z = thing::z(thing) + test.random_between(-near, near);
    set_place(test, crate, x, y, z);
    if (test.chance(50)) set(test, crate::speed_y, thing, (u32)test.random_between(-12000, 100));
}

void a_crate_and_its_step(RoutineCase& test) {
    if (test.chance(15)) {
        a_crate_of_a_row(test);
        return;
    }
    if (test.chance(10)) {
        a_crate_under_parachute(test);
        return;
    }
    const std::vector<u32> crates = crates_in_battle();
    if (crates.empty()) {
        test.skip();
        return;
    }
    const u32 crate = test.pick(crates);
    any_motion(test, crate);
    beside_something(test, crate);
    const u32 flags = test.pick({0u, crate::TUMBLES, crate::TUMBLES, crate::REFUSED, crate::GIVES_NOTHING, crate::MEETS_ONLY_CRATES});
    const u32 colour = test.pick({0u, crate::BLUE, crate::BLACK});
    const u32 state = test.pick({0u, crate::LOOSE, crate::LOOSE, crate::LOOSE, crate::CARRIED});
    set(test, crate::flags, crate, flags | colour);
    set(test, crate::state, crate, state);
    set(test, crate::holder, crate, state == crate::CARRIED ? first_unit() + test.random(UNITS_ALWAYS_THERE) * unit::SIZE : 0);
    set(test, crate::sides, crate, crate::SINGLE);
    set(test, crate::on_pad, crate, crate::NO_PAD);
    set(test, body::shape, crate + crate::BODY, test.pick({body::BALL, body::BALL, body::PILLAR, body::NONE}));
    test.argument(0, crate);
}

void a_crate_that_lands(RoutineCase& test) {
    const u32 pad = any_pad(test);
    const u32 crate = a_crate_somewhere(test, 0);
    if (!crate) return;
    const s32 beside = 300;
    any_motion(test, crate);
    if (test.chance(50)) {
        fill_squares(test, pad);
        const s32 x = pad::x(pad) + test.random_between(-beside, pad::width(pad) + beside);
        const s32 z = pad::z(pad) + test.random_between(-beside, pad::depth(pad) + beside);
        set_place(test, crate, x, crate::y(crate), z);
    }
    const u32 colour = test.pick({0u, crate::BLUE, crate::BLACK});
    const u32 flags = test.pick({0u, crate::REFUSED, crate::TUMBLES, crate::PARACHUTE, crate::MEETS_ONLY_CRATES});
    set(test, crate::flags, crate, colour | flags);
    set(test, crate::on_pad, crate, crate::NO_PAD);
    set(test, crate::sides, crate, test.chance(70) ? crate::SINGLE : sides_of(1 + test.random(3), 1 + test.random(3), 1 + test.random(3)));
    test.argument(0, crate);
    test.argument(1, test.random(2) * test.random(60));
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
    const u32 answer_at = PADS;                     // anywhere the comparison looks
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

// Few crates, so that now and then they stand as the order says.
void a_pad_of_the_tutorial(RoutineCase& test) {
    const u32 pad = any_pad(test);
    const u32 filled = test.pick({15u, 30u, 60u, 100u});
    const u32 blue_ones = test.pick({0u, 20u, 100u});
    for (u32 i = 0; i < pad::SQUARES; i++) set(test, pad::places, pad, i, test.chance(filled) ? any_crate(test) : 0);
    for (u32 i = 0; i < crates_most(); i++)
        set(test, crate::flags, crates_at() + i * crate::SIZE, test.chance(blue_ones) ? crate::BLUE : test.pick({0u, crate::BLACK}));
    test.argument(0, pad);
    test.argument(1, test.random(PILE_ORDERS));
    test.argument(2, test.random(2));
    test.argument(3, test.random(2));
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

// The bases of the battle are free again now and then, as they are before the pads are laid out.
void a_level_with_bases(RoutineCase& test) {
    const u32 first = mem_read32(ra(0x800BB40Cu));
    const u32 count = mem_read16(ra(0x800BE000u));
    const u32 tutorial = test.chance(20);
    set(test, setup::tutorial, ra(0x8004B394u), tutorial);
    for (u32 i = 0; i < count; i++) {
        const u32 scenery = first + i * scenery::SIZE;
        if (test.chance(90)) set(test, scenery::base, scenery, 0);
        if (test.chance(5)) set(test, scenery::flags, scenery, scenery::flags(scenery) | test.pick({scenery::BASE, scenery::BASE_SIGN, 0x4000u, 0x400u}));
    }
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
    {"crate_put_on_pad", ra(0x800E5AD4u), ANSWERS, a_crate_coming_down},
    {"crate_join_neighbours", ra(0x800E5EB4u), ANSWERS, a_crate_among_others},
    {"crate_join_two", ra(0x800E62F4u), ANSWERS, two_piles},
    {"crate_scatter_above", ra(0x800E96E4u), NO_ANSWER, a_pile_and_its_pad},
    {"crate_pad_destroyed", ra(0x800E98ACu), NO_ANSWER, a_full_pad},
    {"crate_put_down", ra(0x800E69D0u), ANSWERS, a_crate_to_put_down},
    {"crate_open", ra(0x800E6CB4u), NO_ANSWER, a_crate_to_open},
    {"crate_throw", ra(0x800E8694u), NO_ANSWER, a_crate_to_throw},
    {"crate_hit", ra(0x800E8798u), NO_ANSWER, a_crate_and_what_hits_it},
    {"crate_break_up", ra(0x800E8C24u), NO_ANSWER, a_pile_to_break},
    {"crate_follow_vehicle", ra(0x800E7008u), NO_ANSWER, a_crate_of_a_row},
    {"crate_come_to_rest", ra(0x800E75A4u), NO_ANSWER, a_crate_that_lands},
    {"crate_swing_down", ra(0x800E78D8u), NO_ANSWER, a_crate_under_parachute},
    {"crate_move", ra(0x800E7A4Cu), NO_ANSWER, a_crate_and_its_step},
    {"crate_stop_at", ra(0x800E8EDCu), NO_ANSWER, two_crates_of_a_row},
    {"crate_make_blue", ra(0x800E6C94u), NO_ANSWER, a_crate_with_ties},
    {"crate_list_begin", ra(0x800E449Cu), NO_ANSWER, nothing_to_draw},
    {"crate_sky_begin", ra(0x800E44C4u), NO_ANSWER, nothing_to_draw},
    {"crate_take_place", ra(0x800E2280u), ANSWERS, a_list_with_room},
    {"crate_give_back_place", ra(0x800E47B0u), NO_ANSWER, a_crate_of_the_list},
    {"crate_step_all", ra(0x800E47D8u), NO_ANSWER, a_step_of_all},
    {"crate_remove_all", ra(0x800E490Cu), NO_ANSWER, all_crates_to_remove},
    {"crate_step_sky", ra(0x800E49E8u), NO_ANSWER, a_black_crate_due},
    {"crate_nearest", ra(0x800E4CA8u), ANSWERS, a_place_among_crates},
    {"crate_black_opened", ra(0x800E4FA8u), ANSWERS, nothing_to_draw},
    {"crate_drop_pile", ra(0x800E500Cu), ANSWERS, a_pile_to_drop},
    {"crate_records", ra(0x800E52E8u), NO_ANSWER, records_of_the_program},
    {"crate_pads_begin", ra(0x800E53F0u), NO_ANSWER, a_level_with_bases},
    {"crate_pad_records", ra(0x800E65D8u), NO_ANSWER, records_of_the_program},
    {"crate_record_begin", ra(0x800E66C0u), ANSWERS, a_crate_of_the_list},
    {"crate_thing_gone", ra(0x800E85F8u), NO_ANSWER, a_crate_and_what_is_gone},
    {"crate_pad_record_begin", ra(0x800E9288u), ANSWERS, a_pad_to_begin},
    {"crate_pad_end", ra(0x800E9374u), NO_ANSWER, a_pad_to_end},
    {"crate_pad_follows_order", ra(0x800E94C4u), ANSWERS, a_pad_of_the_tutorial},
    {"crate_zone_end", ra(0x800E9D30u), NO_ANSWER, a_zone_to_end},
    {"crate_zone_lost_one", ra(0x800EA0C8u), NO_ANSWER, a_zone_and_its_crate},
    {"crate_toys_begin", ra(0x800EA2DCu), NO_ANSWER, a_set_of_toys},
    {"crate_any_toy", ra(0x800EA584u), ANSWERS, a_kind_of_toy},
    {"crate_kind", ra(0x800E68F4u), ANSWERS, nothing_to_draw},
    {"crate_sort", ra(0x800E68FCu), ANSWERS, nothing_to_draw},
    {"crate_says_no", ra(0x800E8C1Cu), ANSWERS, nothing_to_draw},
    {"crate_pad_kind", ra(0x800E9C04u), ANSWERS, nothing_to_draw},
    {"crate_pad_sort", ra(0x800E9C0Cu), ANSWERS, nothing_to_draw},
    {"crate_pad_says_no", ra(0x800E9D28u), ANSWERS, nothing_to_draw},
});
} // namespace
