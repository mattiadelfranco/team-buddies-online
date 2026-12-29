// ai_test.cpp - test harness: the cases on which the routines of ai_senses.cpp, ai_questions.cpp and ai_mind.cpp are
// compared with the game's own (routine_test.h). Each takes a mind of the battle, gives it things of the battle to be
// after, and draws at random the numbers it and those things have.
//
// The questions have no routine of their own that can be called in both ways: they are asked through a vote, by a sense
// whose question is changed for the case.
#include "game/battle/ai/ai_routines.h"
#include "ai_test.h"

namespace {
using namespace ai_test;

constexpr u32 VOTE = ra(0x800C8C50u);               // sense's number, mind, points to beat
constexpr u32 SENSES = ra(0x8010E65Cu), SENSE_COUNT = ra(0x8010E660u);
constexpr u32 NO_POINT = ra(0x8010E674u);
constexpr u32 BASES_ARE_SAFE = ra(0x8004D8DCu);

// what a mind may have for its enemy
u32 any_enemy(RoutineCase& test, const std::vector<u32>& units) {
    const u32 of_what = test.random(10);
    if (of_what < 5) return one_or_none(test, units);
    if (of_what < 7) return one_or_none(test, vehicles_in_battle());
    if (of_what < 8) return one_or_none(test, ai_test::pads_in_battle());
    return one_or_none(test, of_what < 9 ? base_things_in_battle() : some_scenery(test));
}

// a moment not long ago, or never
u32 some_time_ago(RoutineCase& test) {
    const u32 LONGEST = 60000;
    return test.chance(20) ? 0 : ai::now() - test.random(LONGEST);
}

// ------------------------------------------------------------------ their numbers, drawn at random
void any_numbers_of_unit(RoutineCase& test, u32 buddy, const std::vector<u32>& units) {
    set(test, unit::ammo, buddy, test.random(200));
    set(test, unit::unseen_steps, buddy, test.chance(50) ? 0 : test.random(130));
    set(test, unit::swollen, buddy, test.chance(80) ? 0 : test.random(100));
    set(test, unit::warmth, buddy, (u32)test.random_between(-9000, 5000));
    set(test, unit::hurt, buddy, test.random((u32)unit::life(buddy) + 1));
    set(test, unit::buttons_held, buddy, test.random(65536));
    set(test, unit::ground, buddy, test.random(65536));
    set(test, unit::gait_number, buddy, test.random(3));
    set(test, unit::word_564, buddy, test.random(3));
    set(test, body::shape, buddy + unit::BODY, test.random(body::NONE + 1));
    set(test, unit::held_by, buddy, test.chance(40) ? test.pick(units) : 0);
    set(test, unit::control, buddy, test.pick({unit::BY_PLAYER, unit::BY_COMPUTER}));
    set(test, mind::attitude_given, buddy + unit::MIND, test.random(3));
    if (test.chance(30)) set(test, unit::in_hand, buddy, unit::in_hand(test.pick(units)));
    if (test.chance(30) && unit::in_hand(buddy)) {
        const u32 kind = weapon::type(unit::in_hand(buddy));
        any_distances_of_weapon(test, unit::in_hand(buddy));
        for (const Field<u16>& pause : {weapon_type::between_bursts, weapon_type::between_shots}) set(test, pause, kind, test.random(5));
        set(test, weapon_type::burst, kind, test.random(5));
    }
    if (test.chance(30)) set(test, unit::carries, buddy, test.random(2) * test.pick(units));
}

void any_numbers_of_vehicle(RoutineCase& test, u32 its_vehicle, u32 buddy, const std::vector<u32>& units) {
    set(test, vehicle::crates, its_vehicle, test.random(300));
    set(test, vehicle::time_left, its_vehicle, test.random(3000));
    set(test, vehicle::unmanned, its_vehicle, test.random(2));
    set(test, vehicle::pace, its_vehicle, test.random(3));
    set(test, vehicle::flags, its_vehicle, vehicle::flags(its_vehicle) ^ (test.chance(50) ? vehicle::TIMED : 0));
    set(test, vehicle::driver, its_vehicle, test.chance(40) ? buddy : 0);
    set(test, vehicle::gunner, its_vehicle, test.chance(40) ? buddy : 0);
    set(test, vehicle::weapon, its_vehicle, test.chance(50) ? unit::in_hand(test.pick(units)) : 0);
    const u32 another = test.pick(units);
    for (u32 seat = 0; seat < vehicle::seats.count; seat++)
        test.set32(its_vehicle + vehicle::seats.offset + 4 * seat, test.chance(20) ? another : 0);
    if (test.chance(20)) set(test, test.chance(50) ? vehicle::driver : vehicle::gunner, its_vehicle, another);
    set(test, unit::in_hand, its_vehicle, test.chance(50) ? unit::in_hand(test.pick(units)) : 0);
    set(test, boss::caught, its_vehicle, test.random(2));
    const u32 kind = vehicle::type(its_vehicle);
    set(test, vehicle_type::seats, kind, test.random(4));
    set(test, vehicle_type::gun_part, kind, (u32)test.random_between(-1, 1));
    set(test, vehicle_type::gunner_seat, kind, test.random(3));
    set(test, vehicle_type::most_crates, kind, test.chance(20) ? 0 : test.random(500));
}

void any_numbers_of_crate(RoutineCase& test, u32 its_crate, u32 buddy) {
    u32 flags = crate::flags(its_crate);
    for (const u32 flag : {crate::PARACHUTE, crate::BLUE, crate::BLACK})
        if (test.chance(30)) flags ^= flag;
    set(test, crate::flags, its_crate, flags);
    set(test, crate::holder, its_crate, test.chance(20) ? buddy : 0);
    set(test, crate::vehicle, its_crate, test.chance(20) ? buddy : 0);
    set(test, crate::state, its_crate, crate::state(its_crate) ^ (test.chance(20) ? crate::LOOSE : 0));
    if (test.chance(30)) set(test, crate::sides, its_crate, crate::SINGLE);
}

void any_numbers_of_team(RoutineCase& test, u32 of_team, const std::vector<u32>& units) {
    set(test, team::captain, of_team, test.chance(30) ? 0 : test.pick(units));
    set(test, team::free_build, of_team, test.random(2));
    if (test.chance(30)) set(test, team::build_item, of_team, 0);
    test.set32(BASES_ARE_SAFE, test.chance(20));
    const u32 its_pad = team::pad(of_team);
    if (!its_pad) return;
    if (test.chance(10)) set(test, team::pad, of_team, 0);
    set(test, pad::last_put, its_pad, some_time_ago(test));
    set(test, pad::event_at, its_pad, some_time_ago(test));
    set(test, pad::half_304, its_pad, test.random(65536));
}

void any_path(RoutineCase& test, u32 of_mind) {
    set(test, mind::path_top, of_mind, (u32)test.random_between(-1, (s32)mind::PATH_PLACES - 1));
}

void any_point(RoutineCase& test, u32 of_mind, u32 buddy) {
    const s32 AROUND = 6000;
    const u32 from = test.chance(20) ? NO_POINT : buddy + unit::POSITION, point = of_mind + mind::POINT;
    set(test, position::x, point, position::x(from) + (u32)test.random_between(-AROUND, AROUND));
    set(test, position::y, point, (u32)position::y(from));
    set(test, position::z, point, position::z(from) + (u32)test.random_between(-AROUND, AROUND));
}

// One of the level's areas is where this unit is, for some types of unit or all, a team's home or not
void any_area_here(RoutineCase& test, u32 who, u32 of_team) {
    const u32 AREAS = ra(0x8011A37Cu), AREA_COUNT = ra(0x801197BCu), CELL_SHIFT = 8, AROUND = 3;
    const s32 HALF_MAP = 16384;
    const u32 count = mem_read16(AREA_COUNT);
    if (!count) return;
    const u32 one = mem_read32(AREAS) + sensor::SIZE * test.random(count);
    const s32 across = (unit::x(who) + HALF_MAP) >> CELL_SHIFT, along = (unit::z(who) + HALF_MAP) >> CELL_SHIFT;
    test.set16(one + sensor::zone_left.offset, (u32)(across - (s32)test.random(AROUND)));
    test.set16(one + sensor::zone_right.offset, (u32)(across + (s32)test.random(AROUND)));
    test.set16(one + sensor::zone_top.offset, (u32)(along - (s32)test.random(AROUND)));
    test.set16(one + sensor::zone_bottom.offset, (u32)(along + (s32)test.random(AROUND)));
    set(test, sensor::zone_count, one, 1);
    set(test, sensor::on, one, (u32)test.random_between(-1, 1));
    set(test, sensor::types_listed, one, test.random(3));
    test.set16(one + sensor::types.offset, unit_type::number(unit::type(who)));
    set(test, area::kind, one, test.pick({area::TEAM_HOME, area::TEAM_HOME, 1u}));
    set(test, area::team, one, test.chance(70) ? team::number(of_team) : (u32)-1);
}

// What only missions have: a crate that goes away after some time, and a unit to bring home
void any_things_of_missions(RoutineCase& test, u32 of_team, const std::vector<u32>& units) {
    if (test.chance(50)) any_special_crate(test);
    const u32 treasured = test.chance(50) ? any_treasure(test, of_team, units) : 0;
    if (treasured && test.chance(70)) any_area_here(test, treasured, of_team);
}

// ------------------------------------------------------------------ the cases
// A mind of the battle, in a0, with everything it can be after and look at. 0 when there is none.
u32 any_mind(RoutineCase& test) {
    const std::vector<u32> units = units_in_battle();
    if (units.empty()) {
        test.skip();
        return 0;
    }
    const std::vector<u32> crates = crates_in_battle(), vehicles = vehicles_in_battle();
    const u32 buddy = test.pick(units), of_mind = buddy + unit::MIND;
    test.argument(0, of_mind);

    const u32 enemy = any_enemy(test, units), its_friend = one_or_none(test, units);
    const u32 its_crate = one_or_none(test, crates), wanted_vehicle = one_or_none(test, vehicles);
    set(test, mind::enemy, of_mind, enemy);
    set(test, mind::friend_unit, of_mind, its_friend);
    set(test, mind::crate, of_mind, its_crate);
    set(test, mind::vehicle, of_mind, wanted_vehicle);
    set(test, mind::item, of_mind, one_or_none(test, crates));
    set(test, mind::attacker, of_mind, one_or_none(test, units));
    set(test, mind::other_crate, of_mind, one_or_none(test, crates));
    set(test, mind::thing_244, of_mind, one_or_none(test, units));
    set(test, mind::thing_248, of_mind, one_or_none(test, units));
    set(test, mind::area, of_mind, test.chance(50) ? mem_read32(ra(0x8011A37Cu)) : 0);
    for (const Field<u32>& when : {mind::hurt_at, mind::time_28, mind::time_32, mind::time_36})
        set(test, when, of_mind, some_time_ago(test));
    set(test, mind::pain, of_mind, test.random(1000));
    any_path(test, of_mind);
    any_point(test, of_mind, buddy);

    for (const u32 other : units) any_numbers_of_unit(test, other, units);
    for (const u32 its_vehicle : vehicles) any_numbers_of_vehicle(test, its_vehicle, buddy, units);
    set(test, unit::vehicle, buddy, test.chance(50) ? one_or_none(test, vehicles) : 0);
    if (its_crate) any_numbers_of_crate(test, its_crate, buddy);
    any_numbers_of_team(test, unit::team(buddy), units);
    if (test.chance(30)) set(test, unit_type::number, unit::type(test.pick(units)), unit_type::BOSS);
    else if (test.chance(20)) make_ghost(test, test.chance(50) ? buddy : test.pick(units));
    if (test.chance(50)) any_area_here(test, buddy, unit::team(buddy));
    any_things_of_missions(test, unit::team(buddy), units);
    return of_mind;
}

void a_mind(RoutineCase& test) { any_mind(test); }

u32 sense_row(u32 number) { return mem_read32(SENSES) + sense::SIZE * number; }

void ask_in_a_vote(RoutineCase& test, u32 number, u32 of_mind) {
    const u32 ALWAYS_ASKED = 0;
    test.argument(0, number);
    test.argument(1, of_mind);
    test.argument(2, test.chance(80) ? ALWAYS_ASKED : test.random(100));
}

// A sense drawn at random asks this question. Half the times its points are the answer itself, up to a number that keeps
// the game's sums whole; the others it has its own line, which the large numbers (distances) need.
template <u32 ROUTINE> void question(RoutineCase& test) {
    const u32 of_mind = any_mind(test);
    if (test.skipped()) return;
    std::vector<u32> with_a_line;
    for (u32 number = 0; number < mem_read32(SENSE_COUNT); number++)
        if (sense::point_count(sense_row(number)) >= 2) with_a_line.push_back(number);
    const u32 number = test.pick(with_a_line), row = sense_row(number);
    set(test, sense::routine, row, ROUTINE);
    set(test, sense::part_count, row, 0);
    if (test.chance(50)) {
        const u32 HIGHEST = 32767;
        const u32 answers = sense::answers(row), points = sense::points(row), SECOND = 4;
        set(test, sense::point_count, row, 2);
        set(test, sense::most, row, HIGHEST);
        test.set32(answers, 0);
        test.set32(points, 0);
        test.set32(answers + SECOND, HIGHEST);
        test.set32(points + SECOND, HIGHEST);
    }
    ask_in_a_vote(test, number, of_mind);
}

// A sense that puts others together, this way: one of the game's own, or, one time in five or when it has none, another
// made to do it
template <u32 ROUTINE> void combination(RoutineCase& test) {
    const u32 of_mind = any_mind(test);
    if (test.skipped()) return;
    const u32 PARTS_OF_A_LEAD = 2;
    std::vector<u32> of_this_sort, of_any_sort;
    for (u32 number = 0; number < mem_read32(SENSE_COUNT); number++) {
        const u32 row = sense_row(number);
        if (sense::routine(row) == ROUTINE) of_this_sort.push_back(number);
        if (sense::part_count(row) == PARTS_OF_A_LEAD) of_any_sort.push_back(number);
    }
    const bool made = of_this_sort.empty() || test.chance(20);
    const u32 number = test.pick(made ? of_any_sort : of_this_sort);
    set(test, sense::routine, sense_row(number), ROUTINE);
    ask_in_a_vote(test, number, of_mind);
}

void a_sense_not_known(RoutineCase& test) {
    const u32 row = sense_row(test.random(mem_read32(SENSE_COUNT)));
    set(test, sense::most, row, sense::NOT_KNOWN);
    test.argument(0, row);
}

void any_order(RoutineCase& test, u32 of_mind) {
    const u32 state = mind::state_row(of_mind), NO_ORDER = 0xFFFF;
    const u32 ways = mind_state::ways(state);
    test.argument(1, ways && test.chance(90) ? ai::half_at(mind_state::orders(state), test.random(ways)) : NO_ORDER);
}

void mind_and_order(RoutineCase& test) {
    const u32 of_mind = any_mind(test);
    if (test.skipped()) return;
    any_order(test, of_mind);
    test.argument(2, test.random(100));
}

void mind_order_and_crate(RoutineCase& test) {
    const u32 of_mind = any_mind(test);
    const std::vector<u32> crates = crates_in_battle();
    if (crates.empty()) test.skip();
    if (test.skipped()) return;
    any_order(test, of_mind);
    test.argument(2, test.pick(crates));
    test.argument(3, test.random(100));
}

void mind_and_state(RoutineCase& test) {
    const u32 of_mind = any_mind(test);
    if (test.skipped()) return;
    const u32 ways = mind_state::ways(mind::state_row(of_mind));
    const u32 next_states = mind_state::next_states(mind::state_row(of_mind));
    test.argument(1, ways && test.chance(70) ? ai::half_at(next_states, test.random(ways)) : 0);
    test.argument(2, test.random(100));
}

void mind_and_flag(RoutineCase& test) {
    any_mind(test);
    test.argument(1, test.random(2));
}

void mind_and_thing(RoutineCase& test) {
    const u32 of_mind = any_mind(test);
    if (test.skipped()) return;
    const u32 watched_now = test.pick({mind::enemy(of_mind), mind::crate(of_mind), mind::friend_unit(of_mind)});
    test.argument(1, test.chance(50) ? watched_now : one_or_none(test, units_in_battle()));
}

void mind_and_unit(RoutineCase& test) {
    const u32 of_mind = any_mind(test);
    if (test.skipped()) return;
    const bool makes_root = test.chance(50);
    if (makes_root) set(test, mind::root_goal, of_mind, 0);
    test.argument(1, g_cpu.r[4] - unit::MIND);
    test.argument(2, makes_root ? mind::root_goal(of_mind) : 0);    // the one it had hangs from the new one
}

void mind_to_destroy(RoutineCase& test) {
    const u32 WITHOUT_FREEING_IT = 2;
    any_mind(test);
    test.argument(1, WITHOUT_FREEING_IT);
}

void mind_and_pain(RoutineCase& test) {
    any_mind(test);
    test.argument(1, test.random(500));
}

// a place: one of the path's, or another
void mind_and_place(RoutineCase& test) {
    const u32 of_mind = any_mind(test);
    if (test.skipped()) return;
    const u32 on_path = of_mind + mind::PATH + position::SIZE * test.random(mind::PATH_PLACES);
    test.argument(1, test.chance(50) ? on_path : of_mind + mind::POINT);
}

void place_to_write_and_mind(RoutineCase& test) {
    const u32 of_mind = any_mind(test);
    test.argument(0, of_mind + mind::POINT);
    test.argument(1, of_mind);
}

const RoutineTests tests("ai", {
    // the questions
    {"friend_weapon_number", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800C9AE8u)>},
    {"ammo", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800C9CFCu)>},
    {"health", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800C9D28u)>},
    {"damage_a_second", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800C9D64u)>},
    {"enemy_distance", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800C9E60u)>},
    {"base_distance", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800C9EE0u)>},
    {"has_ammo_for_a_shot", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800C9FF0u)>},
    {"crates_near", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CA054u)>},
    {"crates_around", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CA090u)>},
    {"time_since_hurt", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CA124u)>},
    {"word_564", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CA15Cu)>},
    {"attacker_distance", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CA188u)>},
    {"enemy_there", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CA1C4u)>},
    {"enemy_is_a_turret_564", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CA2ACu)>},
    {"point_near", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CA33Cu)>},
    {"crates_carried", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CA3B0u)>},
    {"drives", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CA400u)>},
    {"team_building", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CA44Cu)>},
    {"team_lacks_crates", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CA4B4u)>},
    {"crate_distance", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CA508u)>},
    {"time_since_28", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CA55Cu)>},
    {"time_since_32", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CA5A4u)>},
    {"time_since_36", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CA5ECu)>},
    {"pain_lately", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CA634u)>},
    {"weapon_number", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CA668u)>},
    {"is_captain", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CA6A4u)>},
    {"enemy_health_percent", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CA6FCu)>},
    {"base_health_percent", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CA748u)>},
    {"battle_seconds", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CA7D0u)>},
    {"time_since_crate_on_base", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CA808u)>},
    {"base_half_304", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CA860u)>},
    {"friend_health_percent", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CA89Cu)>},
    {"friend_weapon_number_again", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CA8E8u)>},
    {"item_distance", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CA92Cu)>},
    {"friend_distance", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CA970u)>},
    {"presses_button_5", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CA9D8u)>},
    {"presses_button_6", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CAA0Cu)>},
    {"enemy_sort", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CAA40u)>},
    {"enemy_of_an_enemy_team", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CAAA0u)>},
    {"enemy_of_an_allied_team", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CAB98u)>},
    {"enemy_of_own_team", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CAC90u)>},
    {"enemy_is_a_player", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CAD88u)>},
    {"wanted_vehicle_distance", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CAE14u)>},
    {"wanted_vehicle_undriven", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CAE58u)>},
    {"wanted_vehicle_empty_seats", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CAEACu)>},
    {"enemy_stunned_unseen", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CAEF8u)>},
    {"stunned_unseen", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CB010u)>},
    {"enemy_frozen", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CB0B8u)>},
    {"frozen", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CB148u)>},
    {"time_since_base_event", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CB264u)>},
    {"its_attitude", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CB354u)>},
    {"enemy_can_be_hit", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CB378u)>},
    {"mission_number", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CB3D0u)>},
    {"team_builds_freely", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CB3F8u)>},
    {"crate_situation", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CB42Cu)>},
    {"enemy_pad_crates", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CB550u)>},
    {"free_crates", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CB62Cu)>},
    {"crate_there", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CB65Cu)>},
    {"friend_there", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CB680u)>},
    {"thing_248_there", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CB6A4u)>},
    {"wanted_vehicle_there", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CB6C8u)>},
    {"word_80119C10", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CB6ECu)>},
    {"base_pad_has_a_special_crate", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CB714u)>},
    {"crate_colour", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CB758u)>},
    {"thing_244_there", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CB7B4u)>},
    {"thing_248_distance", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CB7D8u)>},
    {"point_distance", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CB820u)>},
    {"item_there", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CB848u)>},
    {"wanted_vehicle_speed", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CB86Cu)>},
    {"sits_at_the_gun", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CB8C0u)>},
    {"weapon_value", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CB950u)>},
    {"weapon_best_distance", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CB9C4u)>},
    {"luck", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CBA38u)>},
    {"room_for_crates", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CBA68u)>},
    {"vehicle_species", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CBAD8u)>},
    {"half_848", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CBB1Cu)>},
    {"point_there", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CBB48u)>},
    {"warmth", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CBB7Cu)>},
    {"ground_kind", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CBBFCu)>},
    {"enemy_warmth", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CBC28u)>},
    {"scenery_around", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CBCB4u)>},
    {"vehicle_company", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CBCF0u)>},
    {"in_area_for_its_type", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CBD84u)>},
    {"vehicle_time_left", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CBE58u)>},
    {"area_is_its_teams", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CBEA8u)>},
    {"crates_in_nearest_zone", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CBF04u)>},
    {"boss_about", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CBF54u)>},
    {"special_crate_time_left", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CBFE4u)>},
    {"marked_scenery_left", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CC04Cu)>},
    {"vehicle_health_percent", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CC080u)>},
    {"friend_held_by", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CC0D0u)>},
    {"treasured_unit_home", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CC150u)>},
    {"treasured_unit_held_by", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CC204u)>},
    {"vehicle_armed", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CC280u)>},
    {"vehicle_carries", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CC2C4u)>},
    {"wanted_vehicle_species", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CC320u)>},
    {"wanted_vehicle_stands_still", VOTE, ai_sense_vote, ANSWERS, question<ra(0x800CC35Cu)>},
    // the senses put together, and those that always say the same
    {"always_0", VOTE, ai_sense_vote, ANSWERS, combination<ra(0x800C9AD8u)>},
    {"always_0_again", VOTE, ai_sense_vote, ANSWERS, combination<ra(0x800C9AE0u)>},
    {"always_25", VOTE, ai_sense_vote, ANSWERS, combination<ra(0x800C9EC8u)>},
    {"always_50", VOTE, ai_sense_vote, ANSWERS, combination<ra(0x800C9ED0u)>},
    {"always_75", VOTE, ai_sense_vote, ANSWERS, combination<ra(0x800C9ED8u)>},
    {"always_100", VOTE, ai_sense_vote, ANSWERS, combination<ra(0x800C9CF4u)>},
    {"sense_most", ra(0x800C9950u), ai_sense_most, ANSWERS, a_sense_not_known},
    // the mind
    {"mind_construct_fresh", ra(0x800CCA4Cu), ai_mind_construct_fresh, ANSWERS, a_mind},
    {"mind_construct", ra(0x800CCF24u), ai_mind_construct, ANSWERS, a_mind},
    {"mind_start", ra(0x800CCA78u), ai_mind_start, NO_ANSWER, mind_and_unit},
    {"mind_attach", ra(0x800CD024u), ai_mind_attach, NO_ANSWER, mind_and_unit},
    {"mind_destroy", ra(0x800CCF9Cu), ai_mind_destroy, NO_ANSWER, mind_to_destroy},
    {"mind_forget_all", ra(0x800CD0E8u), ai_mind_forget_all, NO_ANSWER, a_mind},
    {"mind_enter_state", ra(0x800CCD58u), ai_mind_enter_state, NO_ANSWER, mind_and_state},
    {"mind_give_order", ra(0x800CCDB8u), ai_mind_give_order, NO_ANSWER, mind_and_order},
    {"mind_give_order_about", ra(0x800CCE40u), ai_mind_give_order_about, NO_ANSWER, mind_order_and_crate},
    {"mind_drop_order", ra(0x800CCED8u), ai_mind_drop_order, NO_ANSWER, mind_and_flag},
    {"mind_forget_thing", ra(0x800CD25Cu), ai_mind_forget_thing, NO_ANSWER, mind_and_thing},
    {"mind_release_pad", ra(0x800CD600u), ai_mind_release_pad, NO_ANSWER, a_mind},
    {"mind_reach", ra(0x800CD66Cu), ai_mind_reach, ANSWERS, a_mind},
    {"mind_blast_radius", ra(0x800CD6E4u), ai_mind_blast_radius, ANSWERS, a_mind},
    {"mind_weapon_word_184", ra(0x800CDBBCu), ai_mind_weapon_word_184, ANSWERS, a_mind},
    {"mind_path_next", ra(0x800CD72Cu), ai_mind_path_next, ANSWERS, a_mind},
    {"mind_path_take", ra(0x800CD758u), ai_mind_path_take, ANSWERS, place_to_write_and_mind},
    {"mind_path_add", ra(0x800CD7C8u), ai_mind_path_add, ANSWERS, mind_and_place},
    {"mind_path_clear", ra(0x800CD80Cu), ai_mind_path_clear, NO_ANSWER, a_mind},
    {"mind_path_goes_through", ra(0x800CD818u), ai_mind_path_goes_through, ANSWERS, mind_and_place},
    {"mind_pain_now", ra(0x800CD910u), ai_mind_pain_now, ANSWERS, a_mind},
    {"mind_feel_pain", ra(0x800CD96Cu), ai_mind_feel_pain, NO_ANSWER, mind_and_pain},
    {"mind_set_point", ra(0x800CDB50u), ai_mind_set_point, NO_ANSWER, mind_and_place},
    {"mind_watch_friend", ra(0x800CD380u), ai_mind_watch<AI_WATCH_FRIEND>, NO_ANSWER, mind_and_thing},
    {"mind_watch_crate", ra(0x800CD3D4u), ai_mind_watch<AI_WATCH_CRATE>, NO_ANSWER, mind_and_thing},
    {"mind_watch_enemy", ra(0x800CD8BCu), ai_mind_watch<AI_WATCH_ENEMY>, NO_ANSWER, mind_and_thing},
    {"mind_watch_item", ra(0x800CDA54u), ai_mind_watch<AI_WATCH_ITEM>, NO_ANSWER, mind_and_thing},
    {"mind_watch_attacker", ra(0x800CDAA8u), ai_mind_watch<AI_WATCH_ATTACKER>, NO_ANSWER, mind_and_thing},
    {"mind_watch_vehicle", ra(0x800CDA00u), ai_mind_watch<AI_WATCH_VEHICLE>, NO_ANSWER, mind_and_thing},
    {"mind_watch_other_crate", ra(0x800CDAFCu), ai_mind_watch<AI_WATCH_OTHER_CRATE>, NO_ANSWER, mind_and_thing},
    {"mind_watch_thing_244", ra(0x800CDB68u), ai_mind_watch<AI_WATCH_THING_244>, NO_ANSWER, mind_and_thing},
    {"mind_watch_thing_248", ra(0x800CD9ACu), ai_mind_watch<AI_WATCH_THING_248>, NO_ANSWER, mind_and_thing},
});

}  // namespace
