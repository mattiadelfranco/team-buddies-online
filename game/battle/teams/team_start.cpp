// team_start.cpp - who is in a battle as it begins. Each team gets its pad and its first
// units, the groups of units a level places become teams of their own, and who is whose enemy is settled.
#include "game/battle/memory/battle_storage.h"
#include "game/data/custom_level_routines.h"
#include "game/data/disc_files.h"
#include "game/data/team_numbers.h"
#include "game/battle/memory/game_records.h"
#include "game/battle/maths/random_numbers.h"
#include "teams.h"
#include "order_of_bases.h"
#include "game/battle/buddies/species.h"
#include "game/battle/camera/view_camera.h"
#include "game/battle/crates/crates.h"
#include "game/battle/map/level.h"
#include "game/battle/memory/lists.h"
#include "game/battle/physics/bodies.h"
#include "game/battle/vehicles/vehicles.h"
#include "game/battle/weapons/weapon_routines.h"
#include "game/battle/buddies/units.h"
#include <algorithm>

namespace {

// ---------------------------------------------------------------- the game's places used here
const u32 FILE_FIRST_UNITS = 957;                    // namespace first_units
const u32 LIST_OF_CRATES = ra(0x8011603Cu);          // namespace game_list
const u32 UNIT_TYPES = ra(0x80119B00u);              // -> the numbers of each type (unit_type)
const u32 STATE_TABLES = ra(0x80119968u);            // for each type of mind, -> its states
const u32 GHOSTS_OF_BATTLE = ra(0x8004AA6Cu);        // how many ghosts a team has, as the menus set it
const u32 TOYS_OF_PILES = ra(0x8011A328u);           // -> the toy (toy) each pile gives, by the pile's number

constexpr u32 BY_THE_CONSOLE = 0xFFFF;               // it counts teams and units in 16 bits

// the piles that give a weapon and Buddies
constexpr u32 FIRST_WEAPON = 0, BUDDY = 2, OTHER_BUDDY = 6, STRONG_BUDDY = 9, OTHER_STRONG_BUDDY = 13;

// Three missions that have something of their own
constexpr u32 MAP_OF_LONE_TEAM = 14, MAP_OF_THREE_TEAMS = 22, MAP_OF_VEHICLE = 30;

u32 toy_of_pile(u32 pile) { return mem_read32(TOYS_OF_PILES + 4 * pile); }

// The number of what the pile gives, if it is of that toy::kind. In the game these piles always are; a level's own recipes can
// give anything there, a turret too, whose number is that of something else
constexpr u32 GIVES_NONE = ~0u;
u32 number_given(u32 pile, u32 kind) {
    const u32 its_toy = toy_of_pile(pile);
    return its_toy && toy::kind(its_toy) == kind ? toy::number(its_toy) : GIVES_NONE;
}

// The type of the Buddies a team begins with: those the pile gives, or else the plain ones, which every battle has
u32 type_to_begin_with(u32 pile) {
    const u32 type = number_given(pile, toy::BUDDY);
    return type == GIVES_NONE ? unit_type::BUDDY : type;
}

// The weapon they begin with: the one the pile gives, or else the one it would give without the player's set
u32 weapon_to_begin_with() {
    const u32 weapon = number_given(FIRST_WEAPON, toy::WEAPON), without_set = weapon_set_first_weapon();
    return weapon == GIVES_NONE && without_set ? toy::number(without_set) : weapon;
}

u32 all_groups() { return mem_read32(GROUP_COUNT); }
u32 map_number() { return setup::map(MATCH_SETUP); }

void set_number(u32 a_team, u32 number) { mem_write32(team::number.at(a_team), number); }

void give_weapon(CPU* c, u32 one, u32 number) {
    if (unit::in_hand(one)) type_of_thing(unit::in_hand(one)).end(c, unit::in_hand(one), true);
    bodies::take_weapon(c, one, number & 0xFF, false, true);
}

// ---------------------------------------------------------------- the units a level places

// Three more teams, on the same side against player 1
void three_teams_against_one(u32 first) {
    for (u32 i = first; i < all_groups(); i++) {
        teams::add_enemy(team_at(i), team_at(0));
        for (u32 other = first; other < all_groups(); other++)
            if (other != i) teams::add_ally(team_at(i), team_at(other));
    }
}

void begin_groups(u32 placed) {
    const u32 teams = teams_in_battle();
    for (u32 i = 0; i < placed_units::groups(placed); i++) {
        const u32 number = FIRST_GROUP + i;
        for (u32 other = 0; other < teams; other++) teams::add_enemy(team_at(number), team_at(other));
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
    position::y.set(place, (s16)view_ours::height_under(shots::vector_at(place)));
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
    const u32 one = species::new_placed_unit(c, type);
    go_round(one, level::round_numbered(placed_unit::route(row) & 0xFF));
    teams::set_pad(c, group, 0);
    join_team(c, group, one);
    put_at_its_place(c, one, row);
    type_of_unit(one).new_picture(one);
    unit_equip(c, one);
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
        // The game itself asked neither: it put a unit that is none in the group
        if (!can_be_placed(type) || unit_pools_full(type)) return;
        place_unit(c, row);
    }
    note_group(mem_read32(UNIT_TYPES + 4 * type), FIRST_GROUP + group);
}

// The three teams share the second pad and player 1's colour
void end_three_teams(CPU* c) {
    const u32 count = all_groups();
    for (u32 i = count - 3; i < count; i++) set_number(team_at(i), i);
    for (u32 i = count - 3; i < count; i++) teams::set_pad(c, team_at(i), pad_at(1));
    for (u32 i = count - 3; i < count; i++) team::colour.set(team_at(i), 0);
}

// A team of one unit of its own, at the second pad
void begin_lone_team(CPU* c) {
    constexpr u32 ITS_TYPE = 57;
    const u32 number = all_groups() - 1, lone = team_at(number);
    set_number(lone, number);
    teams::set_pad(c, lone, pad_at(1));
    team::colour.set(lone, setup::colours(MATCH_SETUP, 1));
    const u32 one = species::new_placed_unit(c, ITS_TYPE);
    unit_set_team(one, lone);
    const u32 place = one + thing::POSITION, middle = team::pad(lone) + pad::POSITION;
    position::first_half.set(place, position::first_half(middle));
    position::second_half.set(place, position::second_half(middle));
    type_of_unit(one).new_picture(one);
    unit_equip(c, one);
    begin_mind(one, ITS_TYPE);
    go_round(one, level::nearest_round(shots::vector_at(place)));
    teams::add_member(lone, one);
}

// ---------------------------------------------------------------- the pads

// Death Match and Domination draw which team gets which pad; none elsewhere. A battle with fewer than four pads draws for two
// teams, and the order says nothing of a third: it keeps the pad of its number. The game read a 0 there, and the third team took
// the first pad from the one that had drawn it
std::optional<OrderOfBases> draw_order() {
    if (!setup::has(MATCH_SETUP, battle_trait::SHUFFLED_TEAMS)) return std::nullopt;
    const u32 drawn = maths::random_number();
    const bool for_four = pads_in_battle() >= 4;
    const u8* const row = for_four ? team_numbers().orders_of_four + TeamNumbers::IN_AN_ORDER * (drawn % TeamNumbers::OF_FOUR)
                                   : team_numbers().orders_of_two + TeamNumbers::IN_AN_ORDER * (drawn % TeamNumbers::OF_TWO);
    OrderOfBases order = each_its_own();
    std::copy_n(row, for_four ? 4 : 2, order.begin());
    return order;
}

// With more than four teams what is drawn here does not count: the game's orders know four. Online every machine draws the
// same one, or takes the level's own (six.cpp)
std::optional<OrderOfBases> order_of_pads() {
    std::optional<OrderOfBases> order = draw_order();
    if (g_six) order.reset();
    return netplay_active() || pack_fixed_starts() ? bases_online(order) : order;
}

void show_team_at_base(u32 a_pad, s16 colour) {
    for (const u32 scenery : {pad::base_thing(a_pad), pad::base_sign(a_pad)}) {
        if (!scenery) continue;                      // a level can leave out either
        scenery::own_colour.set(scenery, colour);
        scenery::shown_colour.set(scenery, colour);
    }
}

// ---------------------------------------------------------------- the first units

// A mission's level says of what type the units are, everywhere else they are the Buddies that the battle's piles give
u32 type_of_first(u32 row) {
    const bool as_level_says = setup::word_12(MATCH_SETUP) == setup::NONE && setup::players(MATCH_SETUP) < 2;
    return as_level_says ? first_unit::type(row) : (u16)type_to_begin_with(BUDDY);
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
    view_ours::set_mode(view::camera(unit::view(one)), camera::LOOKS_AT_FACE);
    follow_in_view(c, unit::view(one), one);
}

void give_vehicle(CPU* c, u32 one, u32 number) {
    constexpr u32 DRIVERS_SEAT = 0;
    if (const u32 old = unit::vehicle(one)) {
        unit_get_out(c, one);
        type_of_thing(old).end(c, old, true);
    }
    const u32 its_vehicle = vehicles_ours::create(c, number, one + thing::POSITION);
    unit_get_in(one, its_vehicle, DRIVERS_SEAT);
}

void give_crate(CPU* c, u32 one) {
    if (game_list::used(LIST_OF_CRATES) >= CRATES_DROPPED_MOST) return;
    const u32 its_crate = crates::begin(c, crates::take_place(c), true);
    if (!its_crate) return;
    unit::carries.set(one, its_crate);
    crates::picked_up(c, its_crate, one);
    lists::start_to_watch(one, its_crate);
}

// A slot of the file says how many units a team begins with; only a player alone gets more than one. Two types of battle
// have a number of their own
void begin_team(CPU* c, u32 number, u32 slot, u32 units) {
    constexpr u32 BALL_UNITS = 3, CAPTURE_UNITS = 2;
    const bool ball = setup::has(MATCH_SETUP, battle_trait::BALL), captives = setup::has(MATCH_SETUP, battle_trait::CAPTIVES);
    if (ball || captives) {
        teams::fill(c, team_at(number), ball ? BALL_UNITS : CAPTURE_UNITS, number < setup::players(MATCH_SETUP),
                  number < setup::views(MATCH_SETUP));
        return;
    }
    const u32 first = units + first_run::first(slot) * first_unit::SIZE;
    const u32 count = setup::players(MATCH_SETUP) == 1 ? first_run::count(slot) & BY_THE_CONSOLE : 1;
    for (u32 which = 0; which < count; which++) {
        teams::add_first_unit(c, first + which * first_unit::SIZE, number, which);
    }
}

// ---------------------------------------------------------------- a team filled up during the battle

// How many of its members are of the types that two kinds of piles give, those of the first and those of the second
struct Kinds { u32 usual = 0, other = 0; };

Kinds kinds_of_members(u32 a_team) {
    Kinds kinds;
    place_where(a_team, MEMBERS, [&](u32 one) {
        const u32 type = unit_type::number(unit::type(one));
        if (type == type_to_begin_with(BUDDY) || type == number_given(STRONG_BUDDY, toy::BUDDY)) kinds.usual++;
        else if (type == type_to_begin_with(OTHER_BUDDY) || type == number_given(OTHER_STRONG_BUDDY, toy::BUDDY)) kinds.other++;
        return false;
    });
    return kinds;
}

// These two begin without a weapon in their hands
bool goes_unarmed(u32 type) { return type == 5 || type == 39; }

// A level's script counts the groups on from the game's four teams: its number 4 is the first group, or the fifth team where
// so many play and the script does not say that it means a group
u32 team_of_script(u32 number, bool is_group) {
    if (number < TEAMS_BY_GAME || (!is_group && number < teams_in_battle())) return team_at(number);
    return team_at(FIRST_GROUP + number - TEAMS_BY_GAME);
}

}  // namespace

void join_team(CPU* c, u32 a_team, u32 one) {
    teams::add_member(a_team, one);
    unit_set_team(one, a_team);
}

void show_colour_of(u32 one, u32 a_team) {
    unit::colour.set(one, (u16)team::colour(a_team));
    unit::own_colour.set(one, (u16)team::colour(a_team));
}

namespace teams {

void place_level_units(CPU* c) {
    const u32 placed = part_of_level(level_part::PLACED_UNITS), map = map_number();
    const u32 first_after = FIRST_GROUP + placed_units::groups(placed);
    mem_write32(GROUP_COUNT, first_after);
    if (map == MAP_OF_THREE_TEAMS) {
        mem_write32(GROUP_COUNT, first_after + 3);
        three_teams_against_one(first_after);
    } else if (map == MAP_OF_LONE_TEAM) {
        mem_write32(GROUP_COUNT, first_after + 1);
        add_enemy(team_at(first_after), team_at(0));
    } else if (map == MAP_OF_VEHICLE) {
        constexpr u32 ITS_NUMBER = 81;
        vehicles_ours::create(c, ITS_NUMBER, pad_at(1) + pad::POSITION);
    }
    begin_groups(placed);
    const u32 units = placed_units::units(placed);
    for (u32 i = 0; i < units; i++) place_or_note_unit(c, placed + placed_units::FIRST + i * placed_unit::SIZE);
    if (map_number() == MAP_OF_THREE_TEAMS) end_three_teams(c);
    else if (map_number() == MAP_OF_LONE_TEAM) begin_lone_team(c);
}

void take_pads(CPU* c) {
    const std::optional<OrderOfBases> order = order_of_pads();
    for (u32 i = 0; i < teams_in_battle(); i++) {
        const u32 a_team = team_at(i);
        set_number(a_team, i);
        const u32 a_pad = pad_at(order ? (*order)[i] : i), colour = team::colour(a_team);
        set_pad(c, a_team, a_pad);
        if (order) show_team_at_base(a_pad, (s16)colour);
        team::ghosts_left.set(a_team, (s16)mem_read16(GHOSTS_OF_BATTLE));
        constexpr u32 COLOUR_OF_OTHERS = 7;
        if (map_number() == MAP_OF_VEHICLE && i != 0) team::colour.set(a_team, COLOUR_OF_OTHERS);
    }
}

void begin_battle(CPU* c, u32 row_number) {
    if (g_six) six_before_spawn();
    const battle_storage::ForAWhile memory;
    u32 file = load_disc_file(FILE_FIRST_UNITS, battle_storage::ABOVE);
    if (g_six || six_hill()) {                               // it puts rows of its own in the place of the file's
        file = six_first_units(file, row_number);
        row_number = 0;
    }
    const u32 rows = file + first_units::ROWS, slots = rows + first_units::rows(file) * first_run::SIZE;
    const u32 units = slots + first_units::slots(file) * first_run::SIZE, row = rows + row_number * first_run::SIZE;
    const u32 pads = pads_in_battle();
    if (first_run::count(row) > pads) first_run::count.set(row, pads);
    mem_write32(TEAM_COUNT, first_run::count(row));
    take_pads(c);
    const u32 asked_for = setup::teams(MATCH_SETUP);
    const u32 playing = asked_for < first_run::count(row) ? asked_for : first_run::count(row) & BY_THE_CONSOLE;
    mem_write32(PLAYING_TEAMS, playing);
    for (u32 i = 0; i < playing; i++) begin_team(c, i, slots + (first_run::first(row) + i) * first_run::SIZE, units);
}

void give_unit(CPU* c, u32 one, u32 number) {
    const u32 a_team = team_at(number), numbers = unit::type(one);
    unit::route.set(one, level::round_numbered(unit_type::route(numbers) & 0xFF));
    set_pad(c, a_team, 0);
    join_team(c, a_team, one);
    type_of_unit(one).new_picture(one);
    unit_equip(c, one);
    begin_mind(one, unit_type::number(numbers));
}

void add_first_unit(CPU* c, u32 row, u32 number, u32 which) {
    const u32 a_team = team_at(number);
    const u32 one = species::new_buddy(c, type_of_first(row));
    join_team(c, a_team, one);
    show_colour_of(one, a_team);
    step_aside(one, which, first_unit::vehicle(row) != first_unit::NONE);
    if (which == 0 && number < setup::views(MATCH_SETUP)) {
        show_in_view(c, one, view_at(number & 0xFF));
        look_at_who_greets(c, one);
    }
    const bool steered = which == 0 && number < setup::players(MATCH_SETUP);
    unit_set_control(c, one, steered ? unit::BY_PLAYER : unit::BY_COMPUTER);
    if (steered) team::steered.set(a_team, one);
    if (setup::word_12(MATCH_SETUP) == setup::NONE && setup::players(MATCH_SETUP) == 1) {
        if (first_unit::weapon(row) != first_unit::NONE) give_weapon(c, one, first_unit::weapon(row));
        if (first_unit::vehicle(row) != first_unit::NONE) give_vehicle(c, one, first_unit::vehicle(row));
    }
    if (first_unit::has_crate(row)) give_crate(c, one);
}

// Two of the usual Buddies come first and then one of the other
void fill(CPU* c, u32 a_team, u32 wanted, bool to_steer, bool to_show) {
    if ((team::alive(a_team) & BY_THE_CONSOLE) >= wanted) return;
    Kinds kinds = kinds_of_members(a_team);
    u32 one = 0;
    while (kinds.usual + kinds.other < wanted) {
        const bool usual = kinds.usual < 2;
        if (usual || !kinds.other) {
            one = species::new_buddy(c, (u16)type_to_begin_with(usual ? BUDDY : OTHER_BUDDY));
            (usual ? kinds.usual : kinds.other)++;
        }
        join_team(c, a_team, one);
        show_colour_of(one, a_team);
        const bool steered = to_steer && !team::steered(a_team);
        unit_set_control(c, one, steered ? unit::BY_PLAYER : unit::BY_COMPUTER);
        if (steered) {
            team::steered.set(a_team, one);
            to_steer = false;
        }
        const u32 number = team::number(a_team) & 0xFF;
        if (to_show && number < MOST_PLAYERS) show_in_view(c, one, view_at(number));   // no team after those has a view
        to_show = false;
        const u32 weapon = weapon_to_begin_with();
        if (weapon != GIVES_NONE && !goes_unarmed(unit_type::number(unit::type(one)))) give_weapon(c, one, weapon);
    }
}

void all_against_all() {
    for (u32 i = 0; i < teams_in_battle(); i++) {
        const u32 a_team = team_at(i);
        if (game_list::used(a_team + team::ENEMY_LIST) || game_list::used(a_team + team::ALLY_LIST)) continue;
        for (u32 other = 0; other < teams_in_battle(); other++)
            if (other != i) add_enemy(a_team, team_at(other));
    }
}

u32 carry_out_order(CPU* c, u32 order) {
    const u32 number = team_order::number(order);
    const s32 angle = team_order::angle(order);
    const bool is_group = angle & 1;
    const u32 a_team = team_of_script(number, is_group);
    const u32 who = is_group ? number - 1 + teams_in_battle() : number;   // the team itself goes by the number as it is
    if (who >= teams_in_battle())                            // the groups were made enemies of all
        for (u32 i = teams_in_battle(); i-- > 0;) remove_enemy(a_team, team_at(i));
    u32 names = order + team_order::SIZE;                    // of its enemies, then of its allies
    const auto next_team = [&names] {
        const u32 one = team_of_script(mem_read32(names), false);
        names += 4;
        return one;
    };
    for (s32 i = 0; i < team_order::enemies(order); i++) add_enemy(a_team, next_team());
    for (s32 i = 0; i < team_order::allies(order); i++) add_ally(a_team, next_team());
    if (who >= teams_in_battle()) return names;
    const u32 seen = member_in_view(a_team);
    if (seen && angle != team_order::NO_ANGLE && angle != -team_order::NO_ANGLE)
        camera::angle.set(view::camera(unit::view(seen)), (u32)(angle >> 9) & (camera::VIEWS - 1));
    if (const u32 item = team_order::build_item(order)) {
        team::build_item.set(a_team, item);
        team::captain.set(a_team, team::units(a_team, 0));
    }
    if (const u32 recipe = team_order::recipe(order)) {
        crates::drop_pile(c, team::pad(a_team), recipe, false);
    }
    return names;
}

}  // namespace teams

// ---------------------------------------------------------------- as the game called them, with their arguments in the registers (game/tests)
void team_place_level_units(CPU* c) { teams::place_level_units(c); }                                       // ENG 8006F5E4
void team_begin_battle(CPU* c) { teams::begin_battle(c, c->r[4] & BY_THE_CONSOLE); }                       // ENG 8007075C
void team_add_first_unit(CPU* c) { teams::add_first_unit(c, c->r[4], c->r[5] & BY_THE_CONSOLE, c->r[6] & BY_THE_CONSOLE); }   // ENG 80070970
void team_take_pads(CPU* c) { teams::take_pads(c); }                                                       // ENG 80071078
void team_all_against_all(CPU*) { teams::all_against_all(); }                                              // ENG 800712A4
void team_fill(CPU* c) { teams::fill(c, c->r[4], c->r[5], c->r[6] != 0, c->r[7] != 0); }                   // ENG 80079F40
void team_give_unit(CPU* c) { teams::give_unit(c, c->r[4], c->r[5] & BY_THE_CONSOLE); }                    // GAME 800E31FC
