// scenery_test.cpp - test harness: the cases on which the routines of scenery_*.cpp and marks.cpp are compared with the game's
// own (routine_test.h). The things are those of the battle, some of them made to be of a kind it does not have: a beacon, a
// charger, a wreck. The marks are made up, in memory nothing uses.
#include "game/battle/effects/mark_routines.h"
#include "game/battle/map/scenery_routines.h"
#include "game/battle/effects/marks.h"
#include "routine_test.h"
#include "game/battle/map/scenery.h"

using namespace scenery_ours;

namespace {

const u32 FREE_MEMORY = PORT_RAM + 0x7A000;      // nothing uses it (0x6000 bytes)
const u32 A_MARK = FREE_MEMORY, A_PLACE = FREE_MEMORY + 0x100, ANOTHER_PLACE = FREE_MEMORY + 0x110, A_NUMBER = FREE_MEMORY + 0x120;
const u32 A_WAY = FREE_MEMORY + 0x140, A_FILE = FREE_MEMORY + 0x200, ITS_NAME = FREE_MEMORY + 0x800, A_SHOT = FREE_MEMORY + 0x1000;
const u32 EFFECT_LIST = ra(0x800BC240u), EFFECTS_AT = ra(0x800BFF00u);   // the list, and -> the first record
const u32 VIEW_NOW = ra(0x800C04B4u);
const u32 SHOT_ROUTINES = ra(0x800C7F44u), SHOT_TYPES = ra(0x8011A698u);   // -> the type of each row of PROJECTILES.BIN
constexpr u32 FULL_TURN = 4096;

template <class T> void set(RoutineCase& test, const Field<T>& field, u32 record, u32 value) {
    if constexpr (sizeof(T) == 1) {
        const u32 at = record + field.offset, even = at & ~1u, other = mem_read8(at ^ 1);
        test.set16(even, at & 1 ? value << 8 | other : other << 8 | (value & 0xFF));
    } else if constexpr (sizeof(T) == 2) test.set16(record + field.offset, value);
    else test.set32(record + field.offset, value);
}

template <class T> void set(RoutineCase& test, const Fields<T>& fields, u32 record, u32 index, u32 value) {
    set(test, Field<T>(fields.offset + index * fields.apart), record, value);
}

void set_place(RoutineCase& test, u32 at, const Vector& place) {
    test.set32(at, (u32)(u16)place.x | (u32)place.y << 16);
    test.set32(at + 4, (u16)place.z);
}

// ---------------------------------------------------------------- who and what
std::vector<u32> all_scenery() {
    std::vector<u32> all;
    for_each([&](u32 one) { all.push_back(one); });
    return all;
}

// One of these, 0 and the case is skipped when there is none
u32 one_of(RoutineCase& test, const std::vector<u32>& all) {
    if (all.empty()) test.skip();
    return all.empty() ? 0 : test.pick(all);
}

template <class Question> u32 one_where(RoutineCase& test, const std::vector<u32>& all, Question is_it) {
    std::vector<u32> those;
    for (const u32 one : all)
        if (is_it(one)) those.push_back(one);
    return one_of(test, those);
}

std::vector<u32> things_of_kind(u32 kind) {
    std::vector<u32> all;
    for (u32 number = 0; number < MAP_NS; number++)
        physics::for_each_in(physics::sector_numbered(number), 1u << kind, [&](u32 one) { all.push_back(one); });
    return all;
}

u32 a_buddy(RoutineCase& test) { return one_of(test, things_of_kind(KIND_UNIT)); }

u32 team_number(RoutineCase& test) { return test.random(teams_in_battle()); }

// The siren of a team whose base may be attacked: silent, or at any moment of it
void a_siren(RoutineCase& test, u32 its_team) {
    const u32 number = team::number(its_team), A_SOUND = FREE_MEMORY + 0x300;   // a made-up record of one that is played
    set(test, team::steered, its_team, test.random(2));
    if (test.chance(30)) return;
    test.set32(siren_sound_at(number), A_SOUND);
    test.set16(siren_steps_at(number), test.chance(20) ? 0 : test.random(672));
}

// Any thing of the scenery that is there, in any state: hurt, bent, falling, in a colour, some of them a base, a beacon ...
u32 a_thing(RoutineCase& test) {
    const u32 one = one_where(test, all_scenery(), [](u32 it) {
        return scenery::type(it) && !has(it, scenery::GRAVESTONE) && watcher::number(it) != watcher::NO_NUMBER;
    });
    if (!one) return 0;
    constexpr u32 ANY_OF_THESE[] = {scenery::LEANS_ALONG_X, scenery::LEANS_ALONG_Z, scenery::FALLS, scenery::STIFF, scenery::BLINKS,
                                    scenery::GENERATOR, scenery::SHOWS_COLOUR, scenery::SORT_13};
    u32 flags = scenery::flags(one) & ~(u32)scenery::HANGAR;
    for (const u32 flag : ANY_OF_THESE)
        if (test.chance(15)) flags ^= flag;
    if (test.chance(10)) flags |= scenery::WRECKED;
    if (test.chance(10)) flags ^= scenery::BASE_SIGN;
    if (test.chance(25)) {
        flags |= scenery::BASE;
        const u32 its_pad = pad_at(team_number(test));   // without a pad the game wrote at address 320
        set(test, scenery::base, one, its_pad);
        if (const u32 its_team = pad::team(its_pad)) a_siren(test, its_team);
        if (test.chance(10)) flags |= scenery::CHARGER;
    }
    set(test, scenery::flags, one, flags);
    const u32 life = 50 + test.random(400), hurt = test.chance(20) ? life + test.random(20) : test.random(life);
    set(test, thing::life, one, life);
    set(test, thing::hurt, one, hurt);
    set(test, scenery::smoke_steps, one, test.random(200));
    set(test, scenery::speed_y, one, (u32)test.random_between(-300, 300));
    set(test, scenery::blink_steps, one, test.random(20));
    set(test, scenery::hidden_crates, one, test.chance(60) ? 0 : test.random(4));
    for (u32 axis = 0; axis < scenery::AXES; axis++) {
        const s32 most = test.pick({40, 400, 3000});
        set(test, scenery::bend, one, axis, test.chance(10) ? 0 : (u32)test.random_between(-most, most));
        set(test, scenery::lean, one, axis, (u32)test.random_between(-most, most));
    }
    if (test.chance(30)) set(test, thing::warmth, one, (u32)test.random_between(-8000, 8000));
    if (test.chance(20)) set(test, thing::body_flags, one, thing::body_flags(one) | scenery::SQUASHED);
    if (test.chance(10)) set(test, thing::y, one, (u32)(thing::y(one) - test.random_between(-200, 600)));
    const u32 type = scenery::type(one), type_flag = test.random(6);
    if (test.chance(50)) set(test, scenery_type::flags, type, scenery_type::flags(type) ^ 1u << type_flag);
    set(test, scenery_type::gives_chance, type, test.pick({0u, 2000u, 4096u}));
    return one;
}

void one_thing(RoutineCase& test) { test.argument(0, a_thing(test)); }

void all_that_step(RoutineCase& test) {
    test.set32(LOOKED_AT, test.random(count()));
    for (u32 i = 0; i < 3; i++) {
        const u32 one = a_thing(test);
        if (one && !scenery::next_moving(one) && !scenery::previous_moving(one) && mem_read32(FIRST_MOVING) != one && i == 0) {
            test.set32(FIRST_MOVING, one);       // alone, or before those that move already
            set(test, scenery::next_moving, one, mem_read32(FIRST_MOVING));
            if (mem_read32(FIRST_MOVING)) set(test, scenery::previous_moving, mem_read32(FIRST_MOVING), one);
        }
    }
}

void one_in_chain_or_not(RoutineCase& test) {
    const std::vector<u32> all = all_scenery();
    const u32 one = one_of(test, all);
    if (!one) return;
    test.argument(0, one);
    if (test.chance(30)) return;
    u32 previous = 0;                            // a chain of three, with or without it
    std::vector<u32> chain = {test.pick(all), test.pick(all), one};
    if (chain[0] == chain[1] || chain[0] == one || chain[1] == one) return test.skip();
    std::swap(chain[2], chain[test.random(3)]);
    if (test.chance(30)) chain.erase(std::find(chain.begin(), chain.end(), one));
    set(test, scenery::previous_moving, one, 0);
    set(test, scenery::next_moving, one, 0);
    test.set32(FIRST_MOVING, chain[0]);
    for (size_t i = 0; i < chain.size(); i++) {
        set(test, scenery::previous_moving, chain[i], previous);
        set(test, scenery::next_moving, chain[i], i + 1 < chain.size() ? chain[i + 1] : 0);
        previous = chain[i];
    }
}

void one_axis(RoutineCase& test) {
    test.argument(0, a_thing(test));
    test.argument(1, test.random(scenery::AXES));
}

// ---------------------------------------------------------------- a blow
// Only what the scenery asks of a shot is made up: it is a copy of one that is in the battle, or there is none
void hit_by_anything(RoutineCase& test) {
    const u32 one = a_thing(test);
    if (!one) return;
    test.argument(0, one);
    if (test.chance(15)) set(test, scenery::attacker, one, 0);
    const u32 kind = test.pick({KIND_SHOT, KIND_SHOT, KIND_SHOT, KIND_VEHICLE, KIND_CRATE, KIND_UNIT});
    if (kind != KIND_SHOT) {
        const u32 what = one_of(test, things_of_kind(kind));
        if (!what) return;
        test.argument(1, what);
        if (kind == KIND_VEHICLE) set(test, vehicle::ramming, what, test.random(3));
        if (kind == KIND_CRATE && test.chance(50)) set(test, crate::flags, what, crate::flags(what) | crate::BALL);
        return;
    }
    constexpr u32 FIRST_ROWS = 20;
    const u32 type = mem_read32(SHOT_TYPES + 4 * test.random(FIRST_ROWS)), riding = test.random(100);
    const std::vector<u32> vehicles = things_of_kind(KIND_VEHICLE);
    u32 owner = 0;
    if (riding < 60 || (riding < 80 && vehicles.empty())) owner = a_buddy(test);
    else if (riding < 80) {
        owner = test.pick(vehicles);
        if (test.chance(50)) set(test, vehicle::gunner, owner, a_buddy(test));
    }
    if (!type) test.skip();
    if (test.skipped()) return;
    for (u32 at = 0; at < shot::SIZE; at += 4) test.set32(A_SHOT + at, 0);
    set(test, shot::routines, A_SHOT, SHOT_ROUTINES);
    set(test, shot::type, A_SHOT, type);
    set(test, shot::owner, A_SHOT, owner);
    set(test, shot_type::temperature, type, (u32)test.random_between(-100, 200));
    set(test, shot::state, A_SHOT, test.random(64));
    set(test, shot::age, A_SHOT, test.random(40));
    set_place(test, A_SHOT + thing::POSITION, {thing::x(one) + test.random_between(-900, 900), thing::y(one), thing::z(one) + test.random_between(-900, 900)});
    if (riding < 60 && test.chance(30)) set(test, unit::goal_unit, owner, one);
    test.argument(1, A_SHOT);
}

// ---------------------------------------------------------------- loading
void no_argument(RoutineCase&) {}

void thing_and_type(RoutineCase& test) {
    const u32 one = one_of(test, all_scenery());
    if (!one) return;
    const u32 NAMES[] = {ra(0x80053DC4u), ra(0x80053DCCu), ra(0x80053DD8u), ra(0x80053DECu), ra(0x80053E00u), ra(0x80053E08u), ra(0x80053E18u)};
    test.argument(0, one);
    test.argument(1, test.random(mem_read32(TYPE_COUNT)));
    if (test.chance(30)) return;
    const u32 name = NAMES[test.random((u32)std::size(NAMES))], its_name = figure::model(thing::skeleton(one)) + model::NAME;
    for (u32 at = 0; at < 20; at += 4) test.set32(its_name + at, mem_read32(name + at));
}

void thing_to_measure(RoutineCase& test) {
    const u32 one = one_where(test, all_scenery(), [](u32 it) { return scenery::type(it) != 0; });
    if (!one) return;
    test.argument(0, one);
    set(test, scenery::flags, one, scenery::flags(one) ^ (test.chance(30) ? test.pick({scenery::GRAVESTONE, scenery::WRECKED, scenery::BODY_OF_PARTS}) : 0));
}

void file_of_types(RoutineCase& test) {
    constexpr u32 TYPES_IN_IT = 3, GIFTS_IN_IT = 4;
    const u32 rows = A_FILE + scenery_file::ROWS, gifts = rows + TYPES_IN_IT * scenery_file::ROW_BYTES;
    test.argument(0, A_FILE);
    set(test, scenery_file::count, A_FILE, test.random(TYPES_IN_IT + 1));
    const u32 used_gifts = rows + mem_read32(A_FILE + 4) * scenery_file::ROW_BYTES;
    for (u32 at = rows; at < gifts + GIFTS_IN_IT * 8; at += 4) test.set32(at, test.random(3));
    for (u32 at = used_gifts; at < used_gifts + 8 * GIFTS_IN_IT; at += 8) test.set32(at, test.random(80));
}

void battle_with_goals(RoutineCase& test) {
    set(test, setup::teams, MATCH_SETUP, test.pick({2u, 2u, 4u}));
    set(test, setup::views, MATCH_SETUP, 1 + test.random(2));
    for (const u32 one : all_scenery())
        if (test.chance(8)) set(test, scenery::flags, one, scenery::flags(one) ^ test.pick({scenery::ON_SHARED_MAP, scenery::BASE, scenery::BASE_SIGN}));
}

void gifts_of_types(RoutineCase& test) { set(test, setup::battle_type, MATCH_SETUP, test.random(4)); }

// ---------------------------------------------------------------- what is asked
void a_charger_among_others(RoutineCase& test) {
    const u32 one = a_thing(test);
    test.argument(0, one);
    for (const u32 other : all_scenery()) {
        if ((other != one && !test.chance(5)) || !scenery::type(other)) continue;
        set(test, scenery::flags, other, scenery::flags(other) | scenery::CHARGER | scenery::BASE);
        set(test, scenery::base, other, pad_at(team_number(test)));
    }
}

void place_and_flags(RoutineCase& test) {
    const u32 one = one_of(test, all_scenery());
    if (!one) return;
    set_place(test, A_PLACE, {thing::x(one) + test.random_between(-3000, 3000), thing::y(one), thing::z(one) + test.random_between(-3000, 3000)});
    test.argument(0, A_PLACE);
    test.argument(1, 1u << test.random(18));
    test.argument(2, test.chance(50) ? one : 0);
    test.argument(3, test.random(2));
    for (const u32 other : all_scenery())
        if (test.chance(20)) set(test, scenery::flags, other, scenery::flags(other) | 1u << test.random(18));
}

void line_through_special(RoutineCase& test) {
    const std::vector<u32> all = all_scenery();
    const u32 some = test.random(10);
    for (u32 i = 0; i < some; i++) test.set32(SPECIAL + 4 * i, test.pick(all));
    test.set32(SPECIAL_COUNT, some);
    const u32 one = one_of(test, all);
    if (!one) return;
    const auto near = [&] { return Vector{thing::x(one) + test.random_between(-1500, 1500), thing::y(one), thing::z(one) + test.random_between(-1500, 1500)}; };
    set_place(test, A_PLACE, near());
    set_place(test, ANOTHER_PLACE, near());
    test.set32(A_NUMBER, test.pick({~0u, 1000000u}));
    test.argument(0, test.chance(20) ? test.pick(all) : 0);
    test.argument(1, A_PLACE);
    test.argument(2, ANOTHER_PLACE);
    test.argument(3, A_NUMBER);
    test.argument(4, test.chance(20) ? one : 0);
    test.argument(5, (u32)test.random_between(-200, 0));
}

void someone_on_top(RoutineCase& test) {
    const u32 one = a_thing(test);
    const auto any = [&] { return Vector{test.random_between(-900, 900), test.random_between(-900, 900), test.random_between(-900, 900)}; };
    test.argument(0, one);
    test.argument(1, A_PLACE);
    test.argument(2, ANOTHER_PLACE);
    test.argument(3, A_WAY);
    if (!one) return;
    set_place(test, A_PLACE, {thing::x(one), thing::y(one) - test.random_between(-100, 700), thing::z(one)});
    set_place(test, ANOTHER_PLACE, any());
    set_place(test, A_WAY, test.chance(20) ? Vector{0, 0, 0} : any());
}

void thing_and_gone(RoutineCase& test) {
    const u32 one = a_thing(test), gone = a_buddy(test);
    if (!gone || !one) return;
    if (test.chance(40)) set(test, scenery::falling_pile, one, gone);
    if (test.chance(40)) set(test, scenery::inhabitant, one, gone);
    test.argument(0, one);
    test.argument(1, gone);
}

void thing_and_order(RoutineCase& test) {
    test.argument(0, a_thing(test));
    test.argument(1, test.pick({261u, 263u, 267u, 269u, 271u, 573u, 262u, 700u}));
    test.argument(2, test.random(60));
}

void new_record(RoutineCase& test) {
    test.argument(0, one_of(test, all_scenery()));
    test.argument(1, 0);
}

// ---------------------------------------------------------------- the hangar
u32 a_hangar(RoutineCase& test) {
    const u32 one = one_where(test, all_scenery(), [](u32 it) { return has(it, scenery::HANGAR); });
    if (!one) return 0;
    const u32 life = 100 + test.random(200);
    set(test, thing::life, one, life);
    set(test, thing::hurt, one, test.random(life));
    set(test, scenery::last_pile, one, mem_read32(BATTLE_CLOCK) - test.random(60));
    set(test, scenery::door_open, one, test.random(600));
    set(test, scenery::shutter_open, one, test.random(257));
    for (u32 from_the_end = 1; from_the_end < 3; from_the_end++)
        set(test, team::alive, team_at(mem_read32(GROUP_COUNT) - from_the_end), test.random(6));
    const std::vector<u32> crates = things_of_kind(KIND_CRATE);
    set(test, scenery::falling_pile, one, crates.empty() || test.chance(50) ? 0 : test.pick(crates));
    if (const u32 its_pad = scenery::base(one); its_pad && test.chance(60))
        for (u32 square = 0; square < 8; square++)
            if (!crates.empty() && test.chance(98)) set(test, pad::places, its_pad, square, crates[0]);
    test.set32(HOLE_COUNT, test.random(MOST_HOLES + 1));
    for (u32 i = 0; i < MOST_HOLES; i++)
        set_place(test, HOLES + i * position::SIZE, {thing::x(one) + test.random_between(-900, 900), thing::y(one), thing::z(one) + test.random_between(-900, 900)});
    return one;
}

void one_hangar(RoutineCase& test) { test.argument(0, a_hangar(test)); }

void hangar_and_wreck(RoutineCase& test) {
    test.argument(0, a_hangar(test));
    test.argument(1, one_of(test, all_scenery()));
    test.set32(HOLE_COUNT, test.random(MOST_HOLES));
}

void unit_and_beacon(RoutineCase& test) {
    const u32 one = a_thing(test), buddy = a_buddy(test);
    if (!one || !buddy) return;
    const std::vector<u32> vehicles = things_of_kind(KIND_VEHICLE);
    if (!vehicles.empty() && test.chance(50)) set(test, unit::vehicle, buddy, test.pick(vehicles));
    for (const u32 other : vehicles)
        if (test.chance(40)) {
            set(test, vehicle_type::species, vehicle::type(other), vehicle::TRACKS);
            set(test, vehicle_type::wheels, vehicle::type(other), test.random(5));
        }
    set(test, unit::goal_unit, buddy, a_buddy(test));   // without one the game turned the wheels by a sine it had left over
    test.argument(0, one);
    test.argument(1, buddy);
}

// ---------------------------------------------------------------- marks
void whole_mark(RoutineCase& test) {
    for (u32 at = 0; at < 64; at += 4) test.set32(A_MARK + at, test.random(0x10000) << 16 | test.random(0x10000));
}

u32 followed(RoutineCase& test) {
    std::vector<u32> all = things_of_kind(KIND_UNIT);
    for (const u32 kind : {KIND_CRATE, KIND_VEHICLE, KIND_SCENERY})
        for (const u32 one : things_of_kind(kind)) if (test.chance(30)) all.push_back(one);
    const u32 whom = one_of(test, all);
    if (whom && test.chance(8)) set(test, watcher::number, whom, watcher::NO_NUMBER);
    return whom;
}

// -> the mark
u32 mark_with_flags(RoutineCase& test) {
    whole_mark(test);
    const bool gives_back = game_list::used(EFFECT_LIST) && test.chance(50);
    const u32 mark = gives_back ? mem_read32(EFFECTS_AT) + 64 * game_list::first(EFFECT_LIST) : A_MARK;
    test.argument(0, mark);
    test.argument(1, gives_back ? 1 + 2 * test.random(2) : 2 * test.random(2));
    return mark;
}
void mark_and_flags(RoutineCase& test) { mark_with_flags(test); }

void puff_to_begin(RoutineCase& test) {
    whole_mark(test);
    test.argument(0, A_MARK);
    test.argument(1, followed(test));
    test.argument(2, test.random(5));
    test.argument(3, test.random(100));
}

void puff_to_step(RoutineCase& test) {
    whole_mark(test);
    test.argument(0, A_MARK);
    set(test, puff::whom, A_MARK, followed(test));
    set(test, puff::steps, A_MARK, test.random(20));
    set(test, puff::grows, A_MARK, test.random(60));
    set(test, seen_effect::size, A_MARK, test.random(300));
}

void star_to_begin(RoutineCase& test) {
    whole_mark(test);
    test.argument(0, A_MARK);
    test.argument(1, a_buddy(test));
    test.argument(2, test.random(FULL_TURN));
}

void star_to_step(RoutineCase& test) {
    whole_mark(test);
    test.argument(0, A_MARK);
    const u32 whom = a_buddy(test);
    if (!whom) return;
    set(test, star::whom, A_MARK, whom);
    set(test, star::steps, A_MARK, test.random(20));
    set(test, star::angle, A_MARK, test.random(FULL_TURN));
    set(test, star::away, A_MARK, test.random(400));
    set(test, seen_effect::size, A_MARK, test.random(100));
    if (test.chance(30)) set(test, unit::held_by, whom, a_buddy(test));
    if (test.chance(10)) set(test, watcher::number, whom, watcher::NO_NUMBER);
}

void seat_to_mark(RoutineCase& test) {
    whole_mark(test);
    const u32 the_vehicle = one_of(test, things_of_kind(KIND_VEHICLE)), buddy = a_buddy(test), seat = test.random(3);
    if (!the_vehicle || !buddy) return;
    set(test, unit::view, buddy, test.chance(80) ? view_at(0) : 0);
    test.argument(0, A_MARK);
    test.argument(1, the_vehicle);
    test.argument(2, buddy);
    test.argument(3, seat);
}

void seat_mark_to_step(RoutineCase& test) {
    seat_to_mark(test);
    if (test.skipped()) return;
    const u32 the_vehicle = one_of(test, things_of_kind(KIND_VEHICLE)), buddy = a_buddy(test), seat = test.random(3);
    set(test, seat_mark::vehicle, A_MARK, the_vehicle);
    set(test, seat_mark::unit, A_MARK, buddy);
    set(test, seat_mark::seat, A_MARK, seat);
    set(test, seat_mark::height, A_MARK, 60 * test.random(6));
    set(test, seat_mark::rises, A_MARK, test.random(2));
    test.set32(VIEW_NOW, view_at(0));
    set(test, view::unit, view_at(0), test.chance(90) ? buddy : 0);
    set(test, vehicle::seats, the_vehicle, seat, test.chance(90) ? 0 : buddy);
    set(test, unit::near_vehicle, buddy, test.chance(90) ? the_vehicle : 0);
    set(test, unit::near_seat, buddy, test.chance(90) ? seat : 0);
}

void mark_over_head_to_begin(RoutineCase& test) {
    whole_mark(test);
    const u32 whom = followed(test);
    if (!whom) return;
    test.argument(0, A_MARK);
    test.argument(1, test.chance(50) ? team_at(0) : 0);
    test.argument(2, whom + thing::POSITION);
    test.argument(3, (u32)test.random_between(-2, 3));
    test.argument(4, whom);
    test.argument(5, test.random(400));
    test.argument(6, test.chance(50) ? test.random_between(258, 272) : test.chance(20) ? 573u : ~test.random(40));
}

void mark_over_head(RoutineCase& test) {
    const u32 mark = mark_with_flags(test);
    set(test, over_head_mark::whom, mark, test.chance(90) ? followed(test) : 0);
    set(test, over_head_mark::team, mark, test.chance(50) ? team_at(0) : 0);
    set(test, over_head_mark::says, mark, test.chance(50) ? over_head_mark::SAYS_NOTHING : test.random(40));
}

void mark_over_head_to_step(RoutineCase& test) {
    whole_mark(test);
    test.argument(0, A_MARK);
    set(test, over_head_mark::whom, A_MARK, followed(test));
    set(test, over_head_mark::says, A_MARK, test.chance(70) ? over_head_mark::SAYS_NOTHING : test.random(40));
    set(test, over_head_mark::steps, A_MARK, test.random(100));
    set(test, over_head_mark::swing, A_MARK, (u32)test.random_between(-32, 300));
    set(test, over_head_mark::highest, A_MARK, 256);
    set(test, over_head_mark::rises, A_MARK, test.random(2));
}

void glow_to_begin(RoutineCase& test) {
    whole_mark(test);
    const u32 whom = test.chance(80) ? followed(test) : 0, first = test.random(60);
    set_place(test, A_PLACE, {test.random_between(-500, 500), test.random_between(-500, 500), test.random_between(-500, 500)});
    test.argument(0, A_MARK);
    test.argument(1, whom);
    test.argument(2, first);
    test.argument(3, test.random(0x808080));
    test.argument(4, test.random(400));
    test.argument(5, (u32)test.random_between(-1, 3));
    test.argument(6, test.random(100));
    test.argument(7, first + test.random(8));
    test.argument(8, test.random(6));
    test.argument(9, test.random(2));
}

void glow_to_step(RoutineCase& test) {
    whole_mark(test);
    const u32 whom = test.chance(80) ? followed(test) : 0, first = test.random(60);
    test.argument(0, A_MARK);
    set(test, glow::whom, A_MARK, whom);
    set(test, glow::first_look, A_MARK, first);
    set(test, glow::last_look, A_MARK, first + test.random(4));
    set(test, seen_effect::look, A_MARK, first + test.random(4));
    set(test, glow::steps_a_look, A_MARK, 3);
    set(test, glow::look_steps, A_MARK, test.random(4));
    set(test, glow::lasts, A_MARK, test.chance(30) ? 0 : test.random(40));
    set(test, glow::age, A_MARK, test.random(40));
    if (whom && kind_of(&g_cpu, whom) == KIND_UNIT && test.chance(10))
        set(test, unit::state_flags, whom, unit::state_flags(whom) | unit::DYING);
}

void who_comes_or_goes(RoutineCase& test) {
    const u32 one = a_thing(test), who = a_buddy(test), other = a_buddy(test);
    test.argument(0, one);
    test.argument(1, test.chance(20) ? 0 : who);
    if (test.chance(80)) set(test, scenery::inhabitant, one, test.chance(75) ? who : other);
}

void flags_to_count(RoutineCase& test) {
    a_thing(test);
    test.argument(0, test.chance(50) ? 1u << test.random(16) : test.random(0x10000) | test.random(4) << 16);
}

const RoutineTests tests("scenery", {
    {"comes_in", ra(0x80091FC4u), scenery_ours::comes_in, NO_ANSWER, who_comes_or_goes},
    {"goes_out", ra(0x80091FECu), scenery_ours::goes_out, NO_ANSWER, who_comes_or_goes},
    {"count_with", ra(0x80093158u), scenery_ours::count_with, ANSWERS, flags_to_count},
    {"begin_puff", ra(0x8008D1DCu), marks::begin_puff, ANSWERS, puff_to_begin},
    {"step_puff", ra(0x8008D374u), marks::step_puff, ANSWERS, puff_to_step},
    {"end_mark", ra(0x8008D320u), marks::end_mark, NO_ANSWER, mark_and_flags},
    {"end_mark (a glow's)", ra(0x8008E384u), marks::end_mark, NO_ANSWER, mark_and_flags},
    {"end_mark (any)", ra(0x8008E7ACu), marks::end_mark, NO_ANSWER, mark_and_flags},
    {"end_star", ra(0x8008D454u), marks::end_star, NO_ANSWER, mark_and_flags},
    {"begin_star", ra(0x8008D4ACu), marks::begin_star, ANSWERS, star_to_begin},
    {"step_star", ra(0x8008D7E8u), marks::step_star, ANSWERS, star_to_step},
    {"begin_star_round_head", ra(0x8008DAC0u), marks::begin_star_round_head, ANSWERS, star_to_begin},
    {"step_star_round_head", ra(0x8008DD2Cu), marks::step_star_round_head, ANSWERS, star_to_step},
    {"begin_seat_mark", ra(0x8008DF68u), marks::begin_seat_mark, ANSWERS, seat_to_mark},
    {"step_seat_mark", ra(0x8008E040u), marks::step_seat_mark, ANSWERS, seat_mark_to_step},
    {"begin_over_head", ra(0x8008C87Cu), marks::begin_over_head, ANSWERS, mark_over_head_to_begin},
    {"end_over_head", ra(0x8008C7B4u), marks::end_over_head, NO_ANSWER, mark_over_head},
    {"step_over_head", ra(0x8008CAC0u), marks::step_over_head, ANSWERS, mark_over_head_to_step},
    {"make_glow", ra(0x8008E3D8u), marks::make_glow, ANSWERS, glow_to_begin},
    {"step_glow", ra(0x8008E604u), marks::step_glow, ANSWERS, glow_to_step},
    {"make", ra(0x8008F8A8u), scenery_ours::make, ANSWERS, new_record},
    {"end", ra(0x8008F954u), scenery_ours::end, NO_ANSWER, one_thing},
    {"tell_sort", ra(0x8008F9A8u), scenery_ours::tell_sort, ANSWERS, one_thing},
    {"leave", ra(0x8008F9DCu), scenery_ours::leave, NO_ANSWER, one_thing},
    {"tell_warmth_kept", ra(0x80091DDCu), scenery_ours::tell_warmth_kept, ANSWERS, one_thing},
    {"forget", ra(0x80091DF0u), scenery_ours::forget, NO_ANSWER, thing_and_gone},
    {"is_ordered_about", ra(0x80092030u), scenery_ours::is_ordered_about, NO_ANSWER, thing_and_order},
    {"begin_level", ra(0x800907FCu), scenery_ours::begin_level, NO_ANSWER, no_argument},
    {"read_types", ra(0x80093A44u), scenery_ours::read_types, NO_ANSWER, file_of_types},
    {"set_type", ra(0x8008FA7Cu), scenery_ours::set_type, NO_ANSWER, thing_and_type},
    {"measure", ra(0x8008FC98u), scenery_ours::measure, NO_ANSWER, thing_to_measure},
    {"ruin_bases", ra(0x80092CB4u), scenery_ours::ruin_bases, NO_ANSWER, battle_with_goals},
    {"choose_gifts", ra(0x800935D0u), scenery_ours::choose_gifts, NO_ANSWER, gifts_of_types},
    {"moves", ra(0x80091A50u), scenery_ours::moves, NO_ANSWER, one_in_chain_or_not},
    {"moves_no_more", ra(0x80091AA8u), scenery_ours::moves_no_more, NO_ANSWER, one_in_chain_or_not},
    {"step_all", ra(0x80091B0Cu), scenery_ours::step_all, NO_ANSWER, all_that_step},
    {"step_one", ra(0x8008FF44u), scenery_ours::step_one, ANSWERS, one_thing},
    {"swing_one", ra(0x800938B4u), scenery_ours::swing_one, NO_ANSWER, one_axis},
    {"spring_one", ra(0x80093840u), scenery_ours::spring_one, ANSWERS, one_thing},
    {"is_hit", ra(0x80091130u), scenery_ours::is_hit, NO_ANSWER, hit_by_anything},
    {"breaks (a hangar)", ra(0x80090820u), scenery_ours::breaks, NO_ANSWER, one_hangar},
    {"lets_crates_out", ra(0x80091E38u), scenery_ours::lets_crates_out, NO_ANSWER, one_thing},
    {"chargers_warned", ra(0x8009355Cu), scenery_ours::chargers_warned, NO_ANSWER, a_charger_among_others},
    {"becomes_hangar", ra(0x80092150u), scenery_ours::becomes_hangar, NO_ANSWER, one_hangar},
    {"mount_turrets", ra(0x8009226Cu), scenery_ours::mount_turrets, NO_ANSWER, one_hangar},
    {"leave_hole", ra(0x80092978u), scenery_ours::leave_hole, NO_ANSWER, hangar_and_wreck},
    {"hangar_steps", ra(0x80092418u), scenery_ours::hangar_steps, NO_ANSWER, one_hangar},
    {"holes_step", ra(0x800929D4u), scenery_ours::holes_step, NO_ANSWER, one_hangar},
    {"bring_beside", ra(0x800931C8u), scenery_ours::bring_beside, NO_ANSWER, unit_and_beacon},
    {"find_with", ra(0x80093038u), scenery_ours::find_with, ANSWERS, place_and_flags},
    {"first_met", ra(0x80091C64u), scenery_ours::first_met, ANSWERS, line_through_special},
    {"push_off", ra(0x8009205Cu), scenery_ours::push_off, NO_ANSWER, someone_on_top},
});

} // namespace
