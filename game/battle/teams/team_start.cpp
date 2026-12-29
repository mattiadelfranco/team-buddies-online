// team_start.cpp - the rewrite's teams family: who is in a battle as it begins. Each team gets its pad and its first
// units, the groups of units a level places become teams of their own, and who is whose enemy is settled.
#include "game/battle/memory/battle_storage.h"
#include "game/battle/memory/game_records.h"
#include "game/battle/maths/random_numbers.h"
#include "teams.h"
#include "game/battle/buddies/units.h"

namespace {

// ---------------------------------------------------------------- the game's routines and places used here
const u32 ROUTINE_LEVEL_PART = ra(0x800ABD04u);      // (part) -> what the level says there
const u32 LEVEL_UNITS = 24;                          // the number of the part with the units it places (placed_units)
const u32 ROUTINE_LOAD_FILE = ra(0x8003D234u);       // (which of the disc's files, at which end of the memory) -> where it will be
const u32 ROUTINE_END_LOADING = ra(0x8003D084u);     // (): waits until it is there
const u32 FILE_FIRST_UNITS = 957;                    // namespace first_units
const u32 ROUTINE_ADD_ENEMY = ra(0x80078F20u), ROUTINE_ADD_ALLY = ra(0x80079004u);   // (a team, another)
const u32 ROUTINE_REMOVE_ENEMY = ra(0x80078F7Cu);
const u32 ROUTINE_ADD_MEMBER = ra(0x80078D34u);      // (a team, a unit)
const u32 ROUTINE_SET_PAD = ra(0x80078B4Cu);         // (a team, a pad or 0)
const u32 ROUTINE_TAKE_PAD = ra(0x80078AF8u);        // (a team, a pad's number)
const u32 ROUTINE_MEMBER_IN_VIEW = ra(0x80079E54u);  // (a team) -> its unit that a view follows, 0 none
const u32 ROUTINE_SET_TEAM = ra(0x8005469Cu);        // (a unit, a team): it is that team's, and stands on its pad
const u32 ROUTINE_NEW_BUDDY = ra(0x80070E48u);       // (a type) -> a new unit of the teams
const u32 ROUTINE_NEW_PLACED_UNIT = ra(0x80071440u); // (a type) -> a new unit of the level's own
const u32 ROUTINE_ROUTE_OF_NUMBER = ra(0x80082054u); // (which) -> a round (route), 0 none
const u32 ROUTINE_NEAREST_ROUTE = ra(0x80082088u);   // (-> a place) -> the round that begins nearest to it
const u32 ROUTINE_GROUND_HEIGHT = ra(0x800AB6B0u);   // (-> a place)
const u32 ROUTINE_EQUIP = ra(0x8005B490u);           // (a unit): what its type comes with
const u32 ROUTINE_GIVE_WEAPON = ra(0x80077C00u);     // (a unit, the weapon's number, not 0: a used one, 1: the one it has just goes)
const u32 ROUTINE_NEW_VEHICLE = ra(0x800F23F4u);     // (its number, -> a place) -> a vehicle that stands there
const u32 ROUTINE_GET_IN = ra(0x80057CC0u);          // (a unit, a vehicle, a seat)
const u32 ROUTINE_GET_OUT = ra(0x80057D94u);         // (a unit)
const u32 ROUTINE_PLACE_FOR_CRATE = ra(0x800E4744u); // () -> a free place in the list of crates, 0 none
const u32 ROUTINE_NEW_CRATE = ra(0x800E6708u);       // (its place, 1) -> the crate
const u32 ROUTINE_TAKE_CRATE = ra(0x800E6904u);      // (the crate, a unit)
const u32 ROUTINE_WATCH = ra(0x80074B30u);           // (a unit, a thing): it learns when that is gone
const u32 ROUTINE_DROP_RECIPE = ra(0x800E500Cu);     // (a pad, which recipe, 0): the crates for it come down there
const u32 ROUTINE_TAKE_PADS = ra(0x80071078u);       // this and the next two: below
const u32 ROUTINE_FILL = ra(0x80079F40u);
const u32 ROUTINE_ADD_FIRST_UNIT = ra(0x80070970u);
const u32 ROUTINE_SET_CAMERA_MODE = ra(0x800A1F9Cu); // (a camera, camera::mode)
const u32 ROUTINE_FIND_TOY = ra(0x80074584u);        // (toy::kind, which of that kind) -> the toy (toy), 0 none
const u32 LIST_OF_CRATES = ra(0x8011603Cu);          // namespace game_list
const u32 UNIT_TYPES = ra(0x80119B00u);              // -> the numbers of each type (unit_type)
const u32 STATE_TABLES = ra(0x80119968u);            // for each type of mind, -> its states
const u32 GHOSTS_OF_BATTLE = ra(0x8004AA6Cu);        // how many ghosts a team has, as the menus set it
const u32 ORDERS_OF_FOUR = ra(0x800B580Cu), ORDERS_OF_TWO = ra(0x800B586Cu);   // which team gets which pad: four bytes for each order
const u32 TOYS_OF_PILES = ra(0x8011A328u);           // -> the toy (toy) each pile gives, by the pile's number

constexpr u32 BY_THE_CONSOLE = 0xFFFF;               // it counts teams and units in 16 bits

// the piles that give a weapon and Buddies
constexpr u32 FIRST_WEAPON = 0, BUDDY = 2, OTHER_BUDDY = 6, STRONG_BUDDY = 9, OTHER_STRONG_BUDDY = 13;

// Three missions that have something of their own
constexpr u32 MAP_OF_LONE_TEAM = 14, MAP_OF_THREE_TEAMS = 22, MAP_OF_VEHICLE = 30;

u32 toy_of_pile(u32 pile) { return mem_read32(TOYS_OF_PILES + 4 * pile); }
u32 all_groups() { return mem_read32(GROUP_COUNT); }
u32 map_number() { return setup::map(MATCH_SETUP); }

void add_enemy(CPU* c, u32 a_team, u32 other) { call_game(c, ROUTINE_ADD_ENEMY, a_team, other); }
void set_number(u32 a_team, u32 number) { mem_write32(team::number.at(a_team), number); }

void give_weapon(CPU* c, u32 one, u32 number) {
    if (unit::in_hand(one)) call_own(c, unit::in_hand(one), own_routine::END, FREE_ITS_PLACE);
    c->r[6] = 0;
    c->r[7] = 1;
    call_game(c, ROUTINE_GIVE_WEAPON, one, number & 0xFF);
}

// ---------------------------------------------------------------- the units a level places

// Three more teams, on the same side against player 1
void three_teams_against_one(CPU* c, u32 first) {
    for (u32 i = first; i < all_groups(); i++) {
        add_enemy(c, team_at(i), team_at(0));
        for (u32 other = first; other < all_groups(); other++)
            if (other != i) call_game(c, ROUTINE_ADD_ALLY, team_at(i), team_at(other));
    }
}

void begin_groups(CPU* c, u32 placed) {
    const u32 teams = teams_in_battle();
    for (u32 i = 0; i < placed_units::groups(placed); i++) {
        const u32 number = FIRST_GROUP + i;
        for (u32 other = 0; other < teams; other++) add_enemy(c, team_at(number), team_at(other));
        set_number(team_at(number), number);
    }
}

void begin_mind(u32 one, u32 type) {
    const u32 its_mind = one + unit::MIND;
    mind::type.set(its_mind, (u16)type);
    mind::state_row.set(its_mind, mem_read32(STATE_TABLES + 4 * type));
}

void go_round(u32 one, u32 its_route) {
    unit::route.set(one, its_route);
    unit::route_place.set(one, 0);
}

void put_at_its_place(CPU* c, u32 one, u32 row) {
    const u32 place = one + thing::POSITION, came_from = one + unit::PLACED_AT;
    position::x.set(place, (s16)placed_unit::x(row));
    position::z.set(place, (s16)placed_unit::z(row));
    position::y.set(place, (s16)call_game(c, ROUTINE_GROUND_HEIGHT, place));
    position::first_half.set(came_from, position::first_half(place));
    position::second_half.set(came_from, position::second_half(place));
}

// The type keeps where its units are placed; beyond the eighth the game wrote over what comes after
void note_place(u32 numbers, u32 one) {
    const u32 count = unit_type::placed(numbers);
    if (count >= unit_type::MOST_PLACED) return;
    const u32 place = one + thing::POSITION, noted = numbers + unit_type::PLACED_AT + position::SIZE * count;
    position::first_half.set(noted, position::first_half(place));
    position::second_half.set(noted, position::second_half(place));
    unit_type::placed.set(numbers, (u16)(count + 1));
}

void place_unit(CPU* c, u32 row) {
    const u32 type = placed_unit::type(row), group = team_at(FIRST_GROUP + placed_unit::group(row));
    const u32 one = call_game(c, ROUTINE_NEW_PLACED_UNIT, type);
    go_round(one, call_game(c, ROUTINE_ROUTE_OF_NUMBER, placed_unit::route(row)));
    call_game(c, ROUTINE_SET_PAD, group, 0);
    join_team(c, group, one);
    put_at_its_place(c, one, row);
    call_own(c, one, own_routine::NEW_PICTURE);
    call_game(c, ROUTINE_EQUIP, one);
    begin_mind(one, type);
    note_place(mem_read32(UNIT_TYPES + 4 * type), one);
}

// The type keeps which groups have units of it: the first four, that is what it has room for
void note_group(u32 numbers, u32 group) {
    const u32 count = unit_type::group_count(numbers);
    for (u32 i = 0; i < count; i++)
        if (unit_type::groups(numbers, i) == group) return;
    if (count == unit_type::groups.count) return;
    unit_type::group_count.set(numbers, (u16)(count + 1));
    unit_type::groups.set(numbers, count, (u16)group);
}

// A level lists units of these four types, but they come in another way: here they are only noted
bool comes_another_way(u32 type) { return type == 30 || type == 35 || type == 44 || type == 49; }

void place_or_note_unit(CPU* c, u32 row) {
    const u32 type = placed_unit::type(row), group = placed_unit::group(row);
    if (!comes_another_way(type)) {
        const bool has_captives = setup::has(MATCH_SETUP, battle_trait::CAPTIVES);
        if (has_captives && group >= mem_read32(PLAYING_TEAMS)) return;
        if (unit_pools_full(type)) return;                   // six.cpp: the game itself did not look
        place_unit(c, row);
    }
    note_group(mem_read32(UNIT_TYPES + 4 * type), FIRST_GROUP + group);
}

// The three teams share the second pad and player 1's colour
void end_three_teams(CPU* c) {
    const u32 count = all_groups();
    for (u32 i = count - 3; i < count; i++) set_number(team_at(i), i);
    for (u32 i = count - 3; i < count; i++) call_game(c, ROUTINE_SET_PAD, team_at(i), pad_at(1));
    for (u32 i = count - 3; i < count; i++) team::colour.set(team_at(i), 0);
}

// A team of one unit of its own, at the second pad
void begin_lone_team(CPU* c) {
    constexpr u32 ITS_TYPE = 57;
    const u32 number = all_groups() - 1, lone = team_at(number);
    set_number(lone, number);
    call_game(c, ROUTINE_TAKE_PAD, lone, 1);
    team::colour.set(lone, setup::colours(MATCH_SETUP, 1));
    const u32 one = call_game(c, ROUTINE_NEW_PLACED_UNIT, ITS_TYPE);
    call_game(c, ROUTINE_SET_TEAM, one, lone);
    const u32 place = one + thing::POSITION, middle = team::pad(lone) + pad::POSITION;
    position::first_half.set(place, position::first_half(middle));
    position::second_half.set(place, position::second_half(middle));
    call_own(c, one, own_routine::NEW_PICTURE);
    call_game(c, ROUTINE_EQUIP, one);
    begin_mind(one, ITS_TYPE);
    go_round(one, call_game(c, ROUTINE_NEAREST_ROUTE, place));
    call_game(c, ROUTINE_ADD_MEMBER, lone, one);
}

// ---------------------------------------------------------------- the pads

// Death Match and Domination draw which team gets which pad. -> a byte for each team, 0 none: each its own
u32 draw_order() {
    if (!setup::has(MATCH_SETUP, battle_trait::SHUFFLED_TEAMS)) return 0;
    const u32 drawn = maths::random_number();
    if (pads_in_battle() < 4) return ORDERS_OF_TWO + 4 * (drawn & 1);
    return ORDERS_OF_FOUR + 4 * (u32)((s32)drawn % 24);
}

// A battle with fewer than four pads draws for two teams, and the order says nothing of a third: it keeps the pad of its number.
// The game read a 0 there, and the third team took the first pad from the one that had drawn it
u32 number_of_pad(u32 order, u32 team_number) {
    constexpr u32 ORDERS = 2, BYTES = 4, DRAWN = 2;
    const bool is_of_two = order - ORDERS_OF_TWO < ORDERS * BYTES;
    if (!order || (is_of_two && team_number >= DRAWN)) return team_number;
    return mem_read8(order + team_number);
}

// six.cpp: with more than four teams none is drawn here, and online every machine draws the same one, or the level's own
u32 order_of_pads(CPU* c) {
    const u32 S5 = 21, before = c->r[S5];                    // where those routines look for it, and leave it
    c->r[S5] = draw_order();
    if (g_six) six_perm(c);
    if (netplay_active() || pack_fixed_starts()) bases_online(c);
    const u32 order = c->r[S5];
    c->r[S5] = before;
    return order;
}

void show_team_at_base(u32 a_pad, s16 colour) {
    for (const u32 scenery : {pad::base_thing(a_pad), pad::base_sign(a_pad)}) {
        scenery::own_colour.set(scenery, colour);
        scenery::shown_colour.set(scenery, colour);
    }
}

// ---------------------------------------------------------------- the first units

// A mission says of what type the units are; on four maps of the story those of player 1's enemies are of another type.
// Everywhere else they are the Buddies that the battle's piles give
u32 type_of_first(u32 row, u32 team_number) {
    const bool as_level_says = setup::word_12(MATCH_SETUP) == setup::NONE && setup::players(MATCH_SETUP) < 2;
    if (!as_level_says) return (u16)toy::number(toy_of_pile(BUDDY));
    constexpr u32 FIRST_MAP = 28, MAPS = 4, ITS_TYPE = 52;
    const bool another = setup::story(MATCH_SETUP) && map_number() - FIRST_MAP < MAPS && team_number != 0;
    return another ? ITS_TYPE : first_unit::type(row);
}

// The units of a team stand round the middle of its pad. By a mistake of the game the fourth stands where the second does
void step_aside(u32 one, u32 which, bool has_vehicle) {
    const s16 distance = has_vehicle ? 1024 : 256;
    if (which == 0) thing::z.set(one, (s16)(thing::z(one) - distance));
    else if (which == 2) thing::x.set(one, (s16)(thing::x(one) - distance));
    else if (which == 1 || which == 3) thing::z.set(one, (s16)(thing::z(one) + distance));
}

void show_in_view(CPU* c, u32 one, u32 its_view) {
    follow_in_view(c, its_view, one);
    unit::view.set(one, its_view);
}

// At the start of a mission the camera looks at a unit that greets
void look_at_who_greets(CPU* c, u32 one) {
    const u32 type = unit::type(one);
    if (!(unit_type::flags_68(type) & unit_type::GREETS) || !setup::has(MATCH_SETUP, battle_trait::IS_MISSION)) return;
    call_game(c, ROUTINE_SET_CAMERA_MODE, view::camera(unit::view(one)), camera::LOOKS_AT_FACE);
    follow_in_view(c, unit::view(one), one);
    call_game(c, ROUTINE_FIND_TOY, toy::BUDDY, unit_type::number(type));   // what it finds is not used
}

void give_vehicle(CPU* c, u32 one, u32 number) {
    if (const u32 old = unit::vehicle(one)) {
        call_game(c, ROUTINE_GET_OUT, one);
        call_own(c, old, own_routine::END, FREE_ITS_PLACE);
    }
    const u32 its_vehicle = call_game(c, ROUTINE_NEW_VEHICLE, number, one + thing::POSITION);
    c->r[6] = 0;
    call_game(c, ROUTINE_GET_IN, one, its_vehicle);
}

void give_crate(CPU* c, u32 one) {
    if (game_list::used(LIST_OF_CRATES) >= crates_dropped_most()) return;
    const u32 its_crate = call_game(c, ROUTINE_NEW_CRATE, call_game(c, ROUTINE_PLACE_FOR_CRATE), 1);
    if (!its_crate) return;
    unit::carries.set(one, its_crate);
    call_game(c, ROUTINE_TAKE_CRATE, its_crate, one);
    call_game(c, ROUTINE_WATCH, one, its_crate);
}

// A slot of the file says how many units a team begins with; only a player alone gets more than one. Two types of battle
// have a number of their own
void begin_team(CPU* c, u32 number, u32 slot, u32 units) {
    constexpr u32 BALL_UNITS = 3, CAPTURE_UNITS = 2;
    const bool ball = setup::has(MATCH_SETUP, battle_trait::BALL), captives = setup::has(MATCH_SETUP, battle_trait::CAPTIVES);
    if (ball || captives) {
        c->r[6] = number < setup::players(MATCH_SETUP);
        c->r[7] = number < setup::views(MATCH_SETUP);
        call_game(c, ROUTINE_FILL, team_at(number), ball ? BALL_UNITS : CAPTURE_UNITS);
        return;
    }
    const u32 first = units + first_run::first(slot) * first_unit::SIZE;
    const u32 count = setup::players(MATCH_SETUP) == 1 ? first_run::count(slot) & BY_THE_CONSOLE : 1;
    for (u32 which = 0; which < count; which++) {
        c->r[6] = which;
        call_game(c, ROUTINE_ADD_FIRST_UNIT, first + which * first_unit::SIZE, number);
    }
}

// ---------------------------------------------------------------- a team filled up during the battle

// How many of its members are of the types that two kinds of piles give, those of the first and those of the second
struct Kinds { u32 usual = 0, other = 0; };

Kinds kinds_of_members(u32 a_team) {
    Kinds kinds;
    const auto is_of = [](u32 type, u32 pile) { return type == toy::number(toy_of_pile(pile)); };
    place_where(a_team, MEMBERS, [&](u32 one) {
        const u32 type = unit_type::number(unit::type(one));
        if (is_of(type, BUDDY) || is_of(type, STRONG_BUDDY)) kinds.usual++;
        else if (is_of(type, OTHER_BUDDY) || is_of(type, OTHER_STRONG_BUDDY)) kinds.other++;
        return false;
    });
    return kinds;
}

// These two begin without a weapon in their hands
bool goes_unarmed(u32 type) { return type == 5 || type == 39; }

}  // namespace

void join_team(CPU* c, u32 a_team, u32 one) {
    call_game(c, ROUTINE_ADD_MEMBER, a_team, one);
    call_game(c, ROUTINE_SET_TEAM, one, a_team);
}

void show_colour_of(u32 one, u32 a_team) {
    unit::colour.set(one, (u16)team::colour(a_team));
    unit::own_colour.set(one, (u16)team::colour(a_team));
}

// ---------------------------------------------------------------- the routines

// ENG 8006F5E4 (): the units the level places, each in its group, and the groups against every team
bool team_place_level_units(CPU* c) {
    const u32 placed = call_game(c, ROUTINE_LEVEL_PART, LEVEL_UNITS), map = map_number();
    const u32 first_after = FIRST_GROUP + placed_units::groups(placed);
    mem_write32(GROUP_COUNT, first_after);
    if (map == MAP_OF_THREE_TEAMS) {
        mem_write32(GROUP_COUNT, first_after + 3);
        three_teams_against_one(c, first_after);
    } else if (map == MAP_OF_LONE_TEAM) {
        mem_write32(GROUP_COUNT, first_after + 1);
        add_enemy(c, team_at(first_after), team_at(0));
    } else if (map == MAP_OF_VEHICLE) {
        constexpr u32 ITS_NUMBER = 81;
        call_game(c, ROUTINE_NEW_VEHICLE, ITS_NUMBER, pad_at(1) + pad::POSITION);
    }
    begin_groups(c, placed);
    const u32 units = placed_units::units(placed);
    for (u32 i = 0; i < units; i++) place_or_note_unit(c, placed + placed_units::FIRST + i * placed_unit::SIZE);
    if (map_number() == MAP_OF_THREE_TEAMS) end_three_teams(c);
    else if (map_number() == MAP_OF_LONE_TEAM) begin_lone_team(c);
    return true;
}

// ENG 80071078 (): every team gets its pad, with the house and the sign beside it in its colour
bool team_take_pads(CPU* c) {
    const u32 order = order_of_pads(c);
    for (u32 i = 0; i < teams_in_battle(); i++) {
        const u32 a_team = team_at(i);
        set_number(a_team, i);
        const u32 a_pad = pad_at(number_of_pad(order, i)), colour = team::colour(a_team);
        call_game(c, ROUTINE_SET_PAD, a_team, a_pad);
        if (order) show_team_at_base(a_pad, (s16)colour);
        team::ghosts_left.set(a_team, (s16)mem_read16(GHOSTS_OF_BATTLE));
        constexpr u32 COLOUR_OF_OTHERS = 7;
        if (map_number() == MAP_OF_VEHICLE && i != 0) team::colour.set(a_team, COLOUR_OF_OTHERS);
    }
    if (netplay_active()) bases_online_end(c);
    return true;
}

// ENG 8007075C (a row of the file of first units: how many teams the level is for, less one): the teams and their units
bool team_begin_battle(CPU* c) {
    u32 row_number = c->r[4] & BY_THE_CONSOLE;
    if (g_six) six_before_spawn(c);
    const battle_storage::ForAWhile memory;
    u32 file = call_game(c, ROUTINE_LOAD_FILE, FILE_FIRST_UNITS, battle_storage::ABOVE);
    call_game(c, ROUTINE_END_LOADING);
    if (g_six || six_hill()) {                               // it puts rows of its own in the place of the file's
        const u32 S0 = 16, S1 = 17, s0_before = c->r[S0], s1_before = c->r[S1];
        c->r[S0] = row_number;
        c->r[S1] = file;
        six_spawn(c);
        row_number = c->r[S0];
        file = c->r[S1];
        c->r[S0] = s0_before;
        c->r[S1] = s1_before;
    }
    const u32 rows = file + first_units::ROWS, slots = rows + first_units::rows(file) * first_run::SIZE;
    const u32 units = slots + first_units::slots(file) * first_run::SIZE, row = rows + row_number * first_run::SIZE;
    const u32 pads = pads_in_battle();
    if (first_run::count(row) > pads) first_run::count.set(row, pads);
    mem_write32(TEAM_COUNT, first_run::count(row));
    call_game(c, ROUTINE_TAKE_PADS);
    const u32 asked_for = setup::teams(MATCH_SETUP);
    const u32 playing = asked_for < first_run::count(row) ? asked_for : first_run::count(row) & BY_THE_CONSOLE;
    mem_write32(PLAYING_TEAMS, playing);
    for (u32 i = 0; i < playing; i++) begin_team(c, i, slots + (first_run::first(row) + i) * first_run::SIZE, units);
    return true;
}

// GAME 800E31FC (a unit, the number of a team or group): it is one of them from now on, and gets what its type has: a
// round, a weapon, a mind
bool team_give_unit(CPU* c) {
    const u32 one = c->r[4], a_team = team_at(c->r[5] & BY_THE_CONSOLE), numbers = unit::type(one);
    unit::route.set(one, call_game(c, ROUTINE_ROUTE_OF_NUMBER, unit_type::route(numbers)));
    call_game(c, ROUTINE_SET_PAD, a_team, 0);
    join_team(c, a_team, one);
    call_own(c, one, own_routine::NEW_PICTURE);
    call_game(c, ROUTINE_EQUIP, one);
    begin_mind(one, unit_type::number(numbers));
    return true;
}

// ENG 80070970 (a first_unit, the team's number, which of its units this is): the unit is made and stands at its pad
bool team_add_first_unit(CPU* c) {
    const u32 row = c->r[4], number = c->r[5] & BY_THE_CONSOLE, which = c->r[6] & BY_THE_CONSOLE, a_team = team_at(number);
    const u32 one = call_game(c, ROUTINE_NEW_BUDDY, type_of_first(row, number));
    join_team(c, a_team, one);
    show_colour_of(one, a_team);
    step_aside(one, which, first_unit::vehicle(row) != first_unit::NONE);
    if (which == 0 && number < setup::views(MATCH_SETUP)) {
        show_in_view(c, one, view_at(number & 0xFF));
        look_at_who_greets(c, one);
    }
    const bool steered = which == 0 && number < setup::players(MATCH_SETUP);
    set_control(c, one, steered ? unit::BY_PLAYER : unit::BY_COMPUTER);
    if (steered) team::steered.set(a_team, one);
    if (setup::word_12(MATCH_SETUP) == setup::NONE && setup::players(MATCH_SETUP) == 1) {
        if (first_unit::weapon(row) != first_unit::NONE) give_weapon(c, one, first_unit::weapon(row));
        if (first_unit::vehicle(row) != first_unit::NONE) give_vehicle(c, one, first_unit::vehicle(row));
    }
    if (first_unit::has_crate(row)) give_crate(c, one);
    return true;
}

// ENG 80079F40 (the team, how many units, 1: its player steers the first of the new ones, 1: a view follows that one):
// the team gets units until it has so many, two of the usual Buddies first and then one of the other
bool team_fill(CPU* c) {
    const u32 a_team = c->r[4], wanted = c->r[5];
    bool to_steer = c->r[6] != 0, to_show = c->r[7] != 0;
    if ((team::alive(a_team) & BY_THE_CONSOLE) >= wanted) return true;
    Kinds kinds = kinds_of_members(a_team);
    u32 one = 0;
    while (kinds.usual + kinds.other < wanted) {
        const bool usual = kinds.usual < 2;
        if (usual || !kinds.other) {
            one = call_game(c, ROUTINE_NEW_BUDDY, (u16)toy::number(toy_of_pile(usual ? BUDDY : OTHER_BUDDY)));
            (usual ? kinds.usual : kinds.other)++;
        }
        join_team(c, a_team, one);
        show_colour_of(one, a_team);
        const bool steered = to_steer && !team::steered(a_team);
        set_control(c, one, steered ? unit::BY_PLAYER : unit::BY_COMPUTER);
        if (steered) {
            team::steered.set(a_team, one);
            to_steer = false;
        }
        const u32 number = team::number(a_team) & 0xFF;
        if (to_show && number < MOST_PLAYERS) show_in_view(c, one, view_at(number));   // no team after those has a view
        to_show = false;
        if (!goes_unarmed(unit_type::number(unit::type(one)))) give_weapon(c, one, toy::number(toy_of_pile(FIRST_WEAPON)));
    }
    return true;
}

// ENG 800712A4 (): a team the level gave neither enemies nor allies is against all the others
bool team_all_against_all(CPU* c) {
    for (u32 i = 0; i < teams_in_battle(); i++) {
        const u32 a_team = team_at(i);
        if (game_list::used(a_team + team::ENEMY_LIST) || game_list::used(a_team + team::ALLY_LIST)) continue;
        for (u32 other = 0; other < teams_in_battle(); other++)
            if (other != i) add_enemy(c, a_team, team_at(other));
    }
    return true;
}

// A level's script counts the groups on from the game's four teams: its number 4 is the first group, or the fifth team where
// so many play and the script does not say that it means a group
static u32 team_of_script(u32 number, bool is_group) {
    if (number < TEAMS_BY_GAME || (!is_group && number < teams_in_battle())) return team_at(number);
    return team_at(FIRST_GROUP + number - TEAMS_BY_GAME);
}

// ENG 80071C8C (-> where the level's script is read, before a team_order): a team's enemies and allies, and for one that
// plays its camera, what it builds first and the crates that come down over its pad. The script goes on after them
bool team_carry_out_order(CPU* c) {
    const u32 script = c->r[4], order = mem_read32(script) + 4;
    const u32 number = team_order::number(order);
    const s32 angle = team_order::angle(order);
    const bool is_group = angle & 1;
    const u32 a_team = team_of_script(number, is_group);
    const u32 who = is_group ? number - 1 + teams_in_battle() : number;   // the team itself goes by the number as it is
    mem_write32(script, order + team_order::SIZE);
    if (who >= teams_in_battle())                            // the groups were made enemies of all
        for (u32 i = teams_in_battle(); i-- > 0;) call_game(c, ROUTINE_REMOVE_ENEMY, a_team, team_at(i));
    const auto next_team = [script] {
        const u32 at = mem_read32(script);
        mem_write32(script, at + 4);
        return team_of_script(mem_read32(at), false);
    };
    for (s32 i = 0; i < team_order::enemies(order); i++) add_enemy(c, a_team, next_team());
    for (s32 i = 0; i < team_order::allies(order); i++) call_game(c, ROUTINE_ADD_ALLY, a_team, next_team());
    if (who >= teams_in_battle()) return true;
    const u32 seen = call_game(c, ROUTINE_MEMBER_IN_VIEW, a_team);
    if (seen && angle != team_order::NO_ANGLE && angle != -team_order::NO_ANGLE)
        camera::angle.set(view::camera(unit::view(seen)), (u32)(angle >> 9) & (camera::VIEWS - 1));
    if (const u32 item = team_order::build_item(order)) {
        team::build_item.set(a_team, item);
        team::captain.set(a_team, team::units(a_team, 0));
    }
    if (const u32 recipe = team_order::recipe(order)) {
        c->r[6] = 0;
        call_game(c, ROUTINE_DROP_RECIPE, team::pad(a_team), recipe);
    }
    return true;
}
