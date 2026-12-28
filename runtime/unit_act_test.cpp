// unit_act_test.cpp - test harness: the cases on which the routines with which a unit does something to a crate or to
// another unit, takes a power-up, calls out, arrives in the battle or leaves it are compared with the game's own
// (routine_test.h): unit_crates.cpp, unit_rob.cpp, unit_powerup.cpp, unit_arrive.cpp, unit_outcome.cpp, unit_burst.cpp,
// the calls of unit_voice.cpp, and those of unit_carry.cpp, unit_strike.cpp and unit_hold.cpp that came with them.
#include "ai_test.h"
#include "units.h"
#include <algorithm>

namespace {

using ai_test::set;

const u32 SPARE_MEMORY = PORT_RAM + 0xFE000;          // nothing is kept there
const u32 ALL_TOYS = ra(0x800BE820u);                // -> the toys the game has (toy)
const u32 STEPS_NOW = ra(0x800BDF98u);
const u32 LIST_OF_SHOTS = ra(0x801198F8u);

u32 any_unit(RoutineCase& test) {
    const std::vector<u32> units = ai_test::units_in_battle();
    if (units.empty()) {
        test.skip();
        return 0;
    }
    const u32 buddy = test.pick(units);
    test.argument(0, buddy);
    return buddy;
}

u32 any_other(RoutineCase& test, u32 buddy) {
    std::vector<u32> others;
    for (const u32 one : ai_test::units_in_battle())
        if (one != buddy) others.push_back(one);
    if (others.empty()) test.skip();
    return others.empty() ? 0 : test.pick(others);
}

// Looks at `x`, `z` from `far` away
void put_before(RoutineCase& test, u32 buddy, s32 x, s32 z, s32 far) {
    const u32 angle = test.random(4096);
    const Flat ahead = direction_at(angle);
    for (const u32 place : {buddy + unit::POSITION, buddy + unit::BODY + body::POSITION}) {
        set(test, position::x, place, (u32)(x - (ahead.x * far >> 12)));
        set(test, position::z, place, (u32)(z - (ahead.z * far >> 12)));
    }
    set(test, unit::facing, buddy, angle);
    set(test, unit::facing_sine, buddy, (u32)ahead.x);
    set(test, unit::facing_cosine, buddy, (u32)ahead.z);
}

// ---------------------------------------------------------------- crates
void unit_by_a_crate(RoutineCase& test) {
    constexpr s32 WITHIN_REACH = 700;
    const u32 buddy = any_unit(test);
    const std::vector<u32> crates = ai_test::crates_in_battle();
    if (test.skipped() || crates.empty()) return;
    const u32 one = test.pick(crates);
    put_before(test, buddy, crate::x(one), crate::z(one), (s32)test.random(WITHIN_REACH));
    const s32 height = test.chance(80) ? test.random_between(-300, 300) : test.random_between(-900, 900);
    set(test, body::y, buddy + unit::BODY, (u32)(body::y(one + crate::BODY) + height));
    if (test.chance(60)) set(test, crate::sides, one, crate::SINGLE);
    set(test, crate::state, one, crate::state(one) & ~crate::LOOSE);
    if (test.chance(15)) set(test, crate::state, one, crate::state(one) | crate::LOOSE);
    const u32 colour = test.chance(80) ? 0 : test.pick({crate::BLUE, crate::BLACK}), falls = test.chance(8) ? crate::PARACHUTE : 0;
    set(test, crate::flags, one, colour | falls | (test.chance(35) ? crate::STAYS : 0));
    set(test, unit::carries, buddy, 0);
}

void unit_that_opens(RoutineCase& test) {
    unit_by_a_crate(test);
    if (test.skipped()) return;
    const u32 buddy = g_cpu.r[4];
    set(test, unit::body_flags, buddy, unit::body_flags(buddy) & ~(unit::IN_AIR | unit::JUMPED));
    if (test.chance(10)) set(test, unit::body_flags, buddy, unit::body_flags(buddy) | test.pick({unit::IN_AIR, unit::JUMPED}));
    for (const u32 one : ai_test::crates_in_battle()) {
        if (test.chance(50)) set(test, crate::on_pad, one, test.chance(30) ? crate::NO_PAD : test.random(4));
        if (test.chance(10)) set(test, crate::holder, one, buddy);
        if (test.chance(10)) set(test, crate::flags, one, crate::flags(one) | crate::PARACHUTE);
    }
}

u32 unit_with_a_crate_on_it(RoutineCase& test) {
    const u32 buddy = any_unit(test);
    const std::vector<u32> crates = ai_test::crates_in_battle();
    if (test.skipped() || crates.empty()) {
        test.skip();
        return 0;
    }
    const u32 load = test.pick(crates);
    set(test, unit::carries, buddy, load);
    set(test, unit::holds_up, buddy, 1);
    test.set32(buddy + unit::CARRIED_AT, test.random(65536));
    set(test, crate::state, load, crate::CARRIED);
    set(test, crate::on_pad, load, crate::NO_PAD);
    set(test, unit::facing, buddy, test.random(4096));
    return buddy;
}

void unit_with_a_crate(RoutineCase& test) { unit_with_a_crate_on_it(test); }

// ---------------------------------------------------------------- a unit held up
void unit_that_holds(RoutineCase& test) {
    constexpr s32 SPEED = 9000;
    const u32 buddy = any_unit(test);
    if (test.skipped()) return;
    const u32 held = any_other(test, buddy);
    if (test.skipped()) return;
    set(test, unit::grabbed, buddy, test.chance(95) ? held : 0);
    set(test, unit::state_flags, held, (unit::state_flags(held) & ~unit::GONE) | (test.chance(10) ? unit::DYING : 0));
    set(test, unit::facing, buddy, test.random(4096));
    test.set32(unit::busy.at(buddy, unit::UPPER), test.chance(50) ? 0 : activity::BLOW_1);
    const auto near_edge = [&](const Field<s16>& along) {
        const s32 least = along(MAP_LEAST - unit::POSITION), most = along(MAP_MOST - unit::POSITION);
        return (u32)(test.chance(40) ? test.random_between(least, most) : (test.chance(50) ? least : most) + test.random_between(-600, 600));
    };
    set(test, unit::x, buddy, near_edge(unit::x));
    set(test, unit::z, buddy, near_edge(unit::z));
    set(test, unit::speed_x, buddy, (u32)test.random_between(-SPEED, SPEED));
    set(test, unit::speed_z, buddy, (u32)test.random_between(-SPEED, SPEED));
}

// ---------------------------------------------------------------- blows
void unit_that_strikes(RoutineCase& test) {
    constexpr u32 KICKS_AT_MOST = 1;                 // with more the game takes bones of what lies in memory
    const u32 buddy = any_unit(test);
    if (test.skipped()) return;
    test.set32(unit::held_since.at(buddy), mem_read32(STEPS_NOW) - test.random(160));
    test.set16(moveset::clips.at(unit_type::moves(unit::type(buddy)), moveset::KICK), test.chance(70) ? 3 : test.random(3 * KICKS_AT_MOST + 1));
    set(test, unit::next_blow, buddy, test.random(3));
    set(test, unit::state_flags, buddy, test.chance(25) ? unit::TARGET_STUNNED : 0);
    const bool no_room = test.chance(15);
    if (no_room) test.set32(game_list::used.at(LIST_OF_SHOTS), shots_most() - test.random(2));
    set(test, unit::powerup, buddy, !no_room && test.chance(40) ? toy::GUN_FRENZY : 0xFFFF);
    if (test.chance(20)) set(test, unit::in_hand, buddy, 0);
}

// ---------------------------------------------------------------- thieves
// Of a type that is nothing but its number, all that a robbery asks for
void set_type_number(RoutineCase& test, u32 buddy, u32 spare_type, u32 number) {
    set(test, unit::type, buddy, spare_type);
    set(test, unit_type::number, spare_type, number);
}

void unit_that_a_thief_strikes(RoutineCase& test) {
    const u32 buddy = any_unit(test);
    if (test.skipped()) return;
    const u32 thief = any_other(test, buddy);
    if (test.skipped()) return;
    test.argument(1, thief);
    set_type_number(test, buddy, SPARE_MEMORY, test.pick({0u, 1u, 2u, 5u, 39u}));
    set_type_number(test, thief, SPARE_MEMORY + 64, test.pick({4u, 40u, 4u, 40u, 0u}));
    set(test, unit::robbed_by, buddy, test.chance(40) ? 0 : test.pick(ai_test::units_in_battle()));
}

void unit_that_is_robbed(RoutineCase& test) {
    constexpr s32 AROUND = 700;
    const u32 buddy = any_unit(test);
    if (test.skipped()) return;
    const u32 thief = any_other(test, buddy);
    if (test.skipped()) return;
    set(test, unit::robbed_by, buddy, thief);
    set(test, unit::robbed_since, buddy, mem_read32(STEPS_NOW) - 1 - test.random(12));
    put_before(test, thief, unit::x(buddy), unit::z(buddy), (s32)test.random(AROUND));
    if (test.chance(30)) set(test, unit::facing, thief, test.random(4096));
    set(test, unit::y, thief, (u32)(unit::y(buddy) + test.random_between(-200, 200)));
    set(test, unit::ammo, buddy, test.random(50));
    for (const u32 one : {buddy, thief}) {
        const u32 in_hand = unit::in_hand(one);
        if (in_hand && test.chance(70)) set(test, weapon::game_number, in_hand, test.random(9));
        if (in_hand && test.chance(10) && one == thief) set(test, unit::in_hand, one, 0);
    }
}

// ---------------------------------------------------------------- power-ups
constexpr u32 POWERUPS = toy::BELL - toy::FIRST_POWERUP + 1;   // with the bell, all that unit_take_powerup knows

void unit_with_powerup(RoutineCase& test) {
    const u32 buddy = any_unit(test);
    if (test.skipped()) return;
    const u32 sound = unit::said(any_other(test, buddy));
    set(test, unit::powerup, buddy, test.chance(40) ? 0xFFFF : toy::FIRST_POWERUP + test.random(POWERUPS));
    set(test, unit::shield_sound, buddy, test.chance(50) ? sound : 0);
    set(test, unit::control, buddy, test.chance(50) ? unit::BY_PLAYER : unit::BY_COMPUTER);
    test.argument(1, toy::FIRST_POWERUP + test.random(POWERUPS));
    test.argument(2, test.random(1000));
}

void unit_and_powerup_item(RoutineCase& test) {
    unit_with_powerup(test);
    if (test.skipped()) return;
    const u32 buddy = g_cpu.r[4], lying = SPARE_MEMORY;
    test.argument(1, lying);
    set(test, item::type, lying, mem_read32(ALL_TOYS) + (toy::FIRST_POWERUP + test.random(POWERUPS)) * toy::SIZE);
    set(test, item::flags, lying, test.random(4) << 8);
    const std::vector<u32> crates = ai_test::crates_in_battle();
    set(test, unit::carries, buddy, test.chance(50) && !crates.empty() ? test.pick(crates) : 0);
    set(test, unit::swollen, buddy, test.random(5000));
    set(test, unit::hurt, buddy, test.random(80));
    set(test, unit::ammo, buddy, test.random(500));
}

// ---------------------------------------------------------------- calls
void unit_that_calls(RoutineCase& test) {
    constexpr u32 TEAMS = 4, CALLS = 5;
    const u32 CALLS_DRAWN = ra(0x8004A634u), CALL_BAGS = ra(0x8004A644u), LAST_CALL = ra(0x8004A67Cu), LAST_CALL_WHICH = ra(0x8004A66Cu);
    const u32 buddy = any_unit(test);
    if (test.skipped()) return;
    const u32 its_team = unit::team(buddy);
    set(test, team::number, its_team, test.random(TEAMS));
    set(test, team::last_boast, its_team, (mem_read32(STEPS_NOW) >> 5) - test.random(40));
    set(test, unit::said, buddy, test.chance(60) ? 0 : unit::said(buddy));
    test.set32(CALLS_DRAWN, test.random(CALLS) * 0x01010101u);
    for (u32 i = 0; i < TEAMS * CALLS; i += 4)       // any calls: that a bag has each of them once is not asked
        test.set32(CALL_BAGS + i, test.random(CALLS) | test.random(CALLS) << 8 | test.random(CALLS) << 16 | test.random(CALLS) << 24);
    const u32 last = test.chance(40) ? unit::said(any_other(test, buddy)) : 0;
    test.set32(LAST_CALL, last);
    test.set16(LAST_CALL_WHICH, last ? (u16)played_sound::serial(last) + test.random(2) : 0);
    test.argument(1, test.random(8));
    test.argument(2, test.random(16));
}

// With what it carries or without, anywhere on the map or by its team's pad, where the place goes to that pad's squares
void unit_that_would_put_down(RoutineCase& test) {
    const u32 buddy = unit_with_a_crate_on_it(test);
    if (test.skipped()) return;
    const u32 its_pad = team::pad(unit::team(buddy));
    const auto beside = [&](s32 begins, s32 size) { return (u32)(begins + test.random_between(-700, size + 700)); };
    if (its_pad && test.chance(70)) {
        set(test, unit::x, buddy, beside(pad::x(its_pad), pad::width(its_pad)));
        set(test, unit::z, buddy, beside(pad::z(its_pad), pad::depth(its_pad)));
    } else if (test.chance(50)) {
        set(test, unit::x, buddy, (u32)test.random_between(-(s32)MAP_HX, (s32)MAP_HX));
        set(test, unit::z, buddy, (u32)test.random_between(-(s32)MAP_HZ, (s32)MAP_HZ));
    }
    test.argument(1, buddy + unit::CARRIED_AT);
}

// ---------------------------------------------------------------- into the battle and out of it
// `share` of the time in one of the moves of this category
void in_a_move_of(RoutineCase& test, u32 buddy, u32 category, u32 share) {
    if (!test.chance(share)) return;
    const u32 the_clip = find_clip(unit_type::moves(unit::type(buddy)), test.random(3), category);
    for (u32 part = 0; the_clip && part < unit::PARTS; part++) {
        const s16 first = clip::first(the_clip), last = clip::last(the_clip);
        test.set32(unit::clip.at(buddy, part), the_clip);
        test.set16(unit::frame_last.at(buddy, part), (u16)last);
        test.set16(unit::frame.at(buddy, part), (u16)(test.chance(40) ? last : first + (s32)test.random((u32)std::max(last - first + 1, 1))));
    }
}

void unit_that_arrives(RoutineCase& test) {
    const u32 buddy = any_unit(test);
    if (test.skipped()) return;
    const u32 type = unit::type(buddy), CLOCK = ra(0x800C048Cu), SETUP = ra(0x8004B394u);
    set(test, unit_type::flags_68, type, test.chance(85) ? unit_type::GREETS : 0);
    if (test.chance(10)) test.set32(setup::tutorial.at(SETUP), 1);
    if (test.chance(10)) test.set16(setup::players.at(SETUP), 0);
    set(test, unit::state_flags, buddy, unit::state_flags(buddy) | unit::JUST_BORN | (test.chance(75) ? unit::HELPLESS : 0));
    set(test, unit::vehicle, buddy, 0);
    set(test, unit::has_shouted, buddy, test.random(2));
    set(test, unit::speed_y, buddy, (u32)(test.chance(80) ? test.random(500) : -(s32)test.random(500)));
    if (test.chance(80)) set(test, unit::y, buddy, 200);          // under the ground, so it has come down
    set(test, mind::dances_until, buddy + unit::MIND, test.chance(40) ? 0 : mem_read32(CLOCK) + test.random(20) - 10);
    set(test, team::facing_at_first, unit::team(buddy), test.chance(50) ? 0xF000 : test.random(4096));
    in_a_move_of(test, buddy, moveset::CELEBRATE, 80);
    if (test.chance(5)) test.set32(moveset::chain.at(unit_type::moves(type), moveset::CELEBRATE), 0);
    if (test.chance(5))
        for (const u32 category : {moveset::CELEBRATE, moveset::IDLE}) test.set32(moveset::chain.at(unit_type::moves(type), category), 0);
    for (const u32 one : ai_test::units_in_battle()) {
        set(test, unit::buttons_pressed, one, test.chance(30) ? test.pick({0x0001u, 0x2000u}) : 0);
        set(test, unit::walk_x, one, test.chance(20) ? 100 : 0);
        set(test, unit::walk_z, one, test.chance(20) ? 100 : 0);
        if (unit::view(one) && test.chance(20)) set(test, view::unit, unit::view(one), 0);
    }
}

void unit_after_the_battle(RoutineCase& test) {
    constexpr u32 TEAMS = 4;
    const u32 buddy = any_unit(test);
    if (test.skipped()) return;
    const u32 BATTLE_END = ra(0x800C0468u), SETUP = ra(0x8004B394u), its_mind = buddy + unit::MIND;
    const u32 winners = test.random(3);
    set(test, battle_end::state, BATTLE_END, battle_end::OVER | winners);
    for (u32 i = 0; i < winners; i++) test.set16(shown_winner_place(BATTLE_END, 2 * i), test.random(TEAMS));
    set(test, mind::attitude_given, its_mind, test.chance(25) ? test.random(4) : test.pick({1u, 4u}));
    if (test.chance(10)) test.set16(setup::players.at(SETUP), 0);
    if (test.chance(5)) test.set16(setup::map.at(SETUP), 4);
    if (test.chance(50)) set(test, unit::state_flags, buddy, unit::state_flags(buddy) | unit::HELPLESS);
    in_a_move_of(test, buddy, test.chance(50) ? moveset::VICTORY : moveset::DEFEAT, 70);
    if (test.chance(5)) test.set16(moveset::clips.at(unit_type::moves(unit::type(buddy)), moveset::VICTORY), 0);
    const std::vector<u32> crates = ai_test::crates_in_battle();
    if (test.chance(30) && !crates.empty()) set(test, unit::carries, buddy, test.pick(crates));
    if (test.chance(20)) set(test, unit_type::sneaks, unit::type(buddy), 1);
    const std::vector<u32> vehicles = ai_test::vehicles_in_battle();
    if (test.chance(20) && !vehicles.empty()) set(test, unit::vehicle, buddy, test.pick(vehicles));
    const auto far_along = [&] { return (u32)(test.random_between(8000, 14000) * (test.chance(50) ? 1 : -1)); };
    // The next place of its path, if any, is one that a player sees: from any other the game goes on for ever, unless the
    // unit has the orders to go there. Whole battles that end show those.
    u32 seen = 0;
    for (const u32 one : ai_test::units_in_battle()) if (unit::view(one)) seen = one;
    set(test, mind::path_top, its_mind, seen && test.chance(50) ? 0 : ~0u);
    set(test, position::x, its_mind + mind::PATH, (u32)unit::x(seen));
    set(test, position::y, its_mind + mind::PATH, (u32)unit::y(seen));
    set(test, position::z, its_mind + mind::PATH, (u32)unit::z(seen));
    if (test.chance(40)) {                           // far from where anyone looks
        set(test, unit::x, buddy, far_along());
        set(test, unit::z, buddy, far_along());
    }
    if (const u32 its_view = unit::view(buddy); its_view && test.chance(50)) set(test, camera::mode, view::camera(its_view), camera::LOOKS_AT_FACE);
    if (test.chance(30)) {                           // with a house right before it
        if (const std::vector<u32> houses = ai_test::some_scenery(test); !houses.empty()) {
            const u32 house = test.pick(houses);
            for (const u32 place : {buddy + unit::POSITION, buddy + unit::BODY + body::POSITION}) {
                set(test, position::x, place, (u32)(thing::x(house) + test.random_between(-900, 900)));
                set(test, position::z, place, (u32)(thing::z(house) + test.random_between(-900, 900)));
            }
        }
    }
}

void unit_that_bursts(RoutineCase& test) {
    const u32 buddy = any_unit(test);
    if (test.skipped()) return;
    set(test, unit::effect_flags, buddy, test.random(4) << 16);
    set(test, unit::facing, buddy, test.random(4096));
    if (test.chance(50)) test.set32(unit::busy.at(buddy, unit::UPPER), 0);
    const std::vector<u32> crates = ai_test::crates_in_battle();
    if (test.chance(40) && !crates.empty()) set(test, unit::carries, buddy, test.pick(crates));
    if (test.chance(15)) test.set32(game_list::used.at(LIST_OF_SHOTS), shots_most() - test.random(2));
}

void unit_that_falls(RoutineCase& test) {
    unit_that_bursts(test);
    if (test.skipped()) return;
    const u32 buddy = g_cpu.r[4];
    set(test, unit::state_flags, buddy, unit::state_flags(buddy) | unit::DYING);
    set(test, body::shape, buddy + unit::BODY, test.random(5));
    const u32 moves = unit_type::moves(unit::type(buddy));
    if (test.chance(15)) return;
    test.set32(moveset::chain.at(moves, moveset::DEATH), moveset::chain(moves, moveset::IDLE));   // a Buddy has no such move
    in_a_move_of(test, buddy, moveset::IDLE, 85);
}

void unit_that_is_pulled(RoutineCase& test) {
    const u32 buddy = any_unit(test);
    if (test.skipped()) return;
    set(test, position::x, SPARE_MEMORY, (u32)(unit::x(buddy) + test.random_between(-3000, 3000)));
    set(test, position::y, SPARE_MEMORY, (u32)(unit::y(buddy) + test.random_between(-500, 500)));
    set(test, position::z, SPARE_MEMORY, (u32)(unit::z(buddy) + test.random_between(-3000, 3000)));
    test.argument(1, SPARE_MEMORY);
    test.argument(2, test.chance(50) ? test.random(3801) : 3801 + test.random(9000));
}

const RoutineTests tests(OURS_UNITS, {
    {"unit_place_to_put_down", ra(0x800ABA10u), NO_ANSWER, unit_that_would_put_down},
    {"unit_lift_crate", ra(0x80061064u), ANSWERS, unit_by_a_crate},
    {"unit_put_down", ra(0x800611FCu), ANSWERS, unit_with_a_crate},
    {"unit_open_crate", ra(0x80061280u), ANSWERS, unit_that_opens},
    {"unit_hold_up", ra(0x8006319Cu), NO_ANSWER, unit_that_holds},
    {"unit_strike_in_turn", ra(0x800627E0u), ANSWERS, unit_that_strikes},
    {"unit_hop", ra(0x80064658u), ANSWERS, [](RoutineCase& test) { any_unit(test); }},
    {"unit_begin_robbery", ra(0x80064DE8u), NO_ANSWER, unit_that_a_thief_strikes},
    {"unit_rob", ra(0x80064E94u), NO_ANSWER, unit_that_is_robbed},
    {"unit_robbery_step", ra(0x80065088u), NO_ANSWER, unit_that_is_robbed},
    {"unit_take_powerup", ra(0x80060760u), ANSWERS, unit_and_powerup_item},
    {"unit_begin_powerup", ra(0x80060EF0u), NO_ANSWER, unit_with_powerup},
    {"unit_end_powerup", ra(0x80061020u), NO_ANSWER, unit_with_powerup},
    {"unit_taunt", ra(0x8005EAC8u), NO_ANSWER, unit_that_calls},
    {"unit_boast", ra(0x8006173Cu), NO_ANSWER, unit_that_calls},
    {"unit_boast_of_death", ra(0x80061B20u), NO_ANSWER, unit_that_calls},
    {"unit_arrive", ra(0x800636ACu), ANSWERS, unit_that_arrives},
    {"unit_show_outcome", ra(0x80063E3Cu), NO_ANSWER, unit_after_the_battle},
    {"unit_burst", ra(0x80064678u), NO_ANSWER, unit_that_bursts},
    {"unit_fall_step", ra(0x8005CD88u), NO_ANSWER, unit_that_falls},
    {"unit_pull", ra(0x8005E780u), NO_ANSWER, unit_that_is_pulled},
});

}  // namespace
