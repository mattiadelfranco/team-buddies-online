// team_lists.cpp - the rewrite's teams family: a team's record as a battle starts, who joins it and leaves it, its
// enemies and its allies, its points.
//
// A team keeps three lists of the same make, each a fixed row of places and the chain of those in use (game_records.h,
// namespace game_list): its members, the teams against it and the teams on its side. A level's group of placed units is
// a team too.
#include "game/battle/memory/game_records.h"
#include "teams.h"
#include "game/battle/buddies/units.h"
#include "shared/team_colours.h"

namespace {

// ---------------------------------------------------------------- the game's routines and places used here
const u32 ROUTINE_LAY_OUT_LIST = ra(0x8007490Cu);    // (a list, how many places): empty, its rows out of the battle's store
const u32 ROUTINE_FORGET_ROWS = ra(0x80074834u);     // (a list): it has no rows yet
const u32 ROUTINE_TAKE_PLACE = ra(0x800749C4u);      // (a list) -> the place taken, put first; the list must have a free one
const u32 ROUTINE_FREE_PLACE = ra(0x80074A34u);      // (a list, the place)
const u32 ROUTINE_COLOUR_PAD = ra(0x800A7AB0u);      // (a pad, a colour): the ground under it is drawn in it
const u32 ROUTINE_SQUARE_MIDDLE = ra(0x800E939Cu);   // (a pad, where to write the place, the square)
const u32 ROUTINE_GROUND_HEIGHT = ra(0x800AB6B0u);   // (-> a place)
const u32 ROUTINE_NEW_EFFECT = ra(0x80084314u);      // () -> the record of a new effect
const u32 ROUTINE_SHOW_ICON = ra(0x80086228u);       // (an effect, -> a place, 0, its kind, size, icon, colour, 0)
const u32 TEAM_ROUTINES = ra(0x800536D8u);           // the game's table of a team's routines
const u32 ROUTINE_MAKE_TEAM = ra(0x80078BB8u);       // (the record of a team): below

constexpr u32 NO_SQUARE = ~0u;
constexpr s16 NO_FACING = -4096;
constexpr s16 GHOSTS_FOR_EVER = -1, LAST_BOAST_AT_START = 32000;

void give_pad(CPU* c, u32 a_team, u32 a_pad) {
    pad::team.set(a_pad, a_team);
    call_game(c, ROUTINE_COLOUR_PAD, a_pad, team::colour(a_team));
}

// Puts another team in a list of teams. -> 0: there is no place
u32 add_team(CPU* c, u32 a_team, const TeamList& list, u32 other) {
    const u32 place = call_game(c, ROUTINE_TAKE_PLACE, a_team + list.places_in_use);
    if (place == game_list::END) return 0;
    list.row.set(a_team, place, other);
    return 1;
}

// -> 0: it was no enemy
u32 remove_enemy(CPU* c, u32 a_team, u32 other) {
    const u32 place = place_in(a_team, ENEMIES, other);
    if (place == game_list::END) return 0;
    team::enemies.set(a_team, place, 0);
    call_game(c, ROUTINE_FREE_PLACE, a_team + team::ENEMY_LIST, place);
    return 1;
}

void nobodys_enemy_any_more(CPU* c, u32 a_team) {
    for (u32 i = 0; i < mem_read32(GROUP_COUNT); i++) remove_enemy(c, team_at(i), a_team);
}

// An icon rises over the team's pad: from now on it builds what it likes
void show_free_build(CPU* c, u32 a_pad) {
    constexpr u32 STACK = 48, PLACE = 32;                    // the console's layout: arguments 5 to 8, then the place
    constexpr u32 PAD_MIDDLE = 4, HEIGHT = 256, RISING = 11, SIZE = 512, ICON = 41, GREY = 0x808080;
    c->r[29] -= STACK;
    const u32 stack = c->r[29], place = stack + PLACE;
    const auto call = [c](u32 routine, u32 first, u32 second = 0, u32 third = 0, u32 fourth = 0) {
        c->r[4] = first;
        c->r[5] = second;
        c->r[6] = third;
        c->r[7] = fourth;
        rt_call(c, routine);
        return c->r[2];
    };
    call(ROUTINE_SQUARE_MIDDLE, a_pad, place, PAD_MIDDLE);
    position::y.set(place, (s16)(call(ROUTINE_GROUND_HEIGHT, place) - HEIGHT));
    position::half_6.set(place, 0);                          // no one reads it; the game copied along what lay there
    const u32 effect = call(ROUTINE_NEW_EFFECT, 0);
    mem_write32(stack + 16, SIZE);
    mem_write32(stack + 20, ICON);
    mem_write32(stack + 24, GREY);
    mem_write32(stack + 28, 0);
    call(ROUTINE_SHOW_ICON, effect, place, 0, RISING);
    c->r[29] += STACK;
}

}  // namespace

// ---------------------------------------------------------------- its record

u32 team_first() { return team_at(0); }

u32 team_colour_in_game(u32 place) {
    const u32 DISC_TABLE = ra(0x800BCAA8u);        // a word for each colour of the disc
    const int colour = (int)((place - DISC_TABLE) / 4);
    return team_colours::is_of_port(colour) ? team_colours::as_in_game(team_colours::of(colour).plain) : mem_read32(place);
}

// ENG 80078BB8 (the record) -> the record: it is made, when the battle's code is loaded
u32 team_make(CPU* c) {
    const u32 a_team = c->r[4];
    team::routines.set(a_team, TEAM_ROUTINES);
    for (const u32 list : {team::members.offset, team::ENEMY_LIST, team::ALLY_LIST}) call_game(c, ROUTINE_FORGET_ROWS, a_team + list);
    team::ghosts_left.set(a_team, GHOSTS_FOR_EVER);
    team::last_boast.set(a_team, LAST_BOAST_AT_START);
    return a_team;
}

// ENG 800A722C (1: made, 0: ended, whose records): what the program keeps for good is made as the battle's code is
// loaded: the records of the teams, and the links of the views, which show nothing yet. Its end leaves nothing to do
void team_make_all(CPU* c) {
    constexpr u32 MADE = 1, OF_THE_BATTLE = 0xFFFF, VIEW_LINKS_BY_GAME = 5;
    if (c->r[4] != MADE || c->r[5] != OF_THE_BATTLE) return;
    for (u32 number = 0; number < TEAM_PLACES; number++) call_game(c, ROUTINE_MAKE_TEAM, team_at(number));
    for (u32 i = 0; i < (g_six ? MOST_PLAYERS + 1 : VIEW_LINKS_BY_GAME); i++)
        for (const auto& word : {view_link::picture, view_link::camera, view_link::view}) word.set(view_link_at(i), 0);
}

// ENG 80078A7C (the team, its number): a battle starts, it is empty and without points
void team_begin(CPU* c) {
    const u32 a_team = c->r[4], number = c->r[5];
    mem_write32(team::number.at(a_team), number);            // the game writes the two bytes after it as well
    call_game(c, ROUTINE_LAY_OUT_LIST, team::members.at(a_team), team::UNIT_PLACES);
    call_game(c, ROUTINE_LAY_OUT_LIST, a_team + team::ENEMY_LIST, team::ALLY_PLACES);
    call_game(c, ROUTINE_LAY_OUT_LIST, a_team + team::ALLY_LIST, team::ALLY_PLACES);
    team::empty_square.set(a_team, NO_SQUARE);
    team::build_item.set(a_team, 0);
    team::captain.set(a_team, 0);
    team::lost.set(a_team, 0);
    for (const auto& word : {team::word_20, team::word_24, team::order_mark, team::steered}) word.set(a_team, 0);
    team::points.set(a_team, 0);
    team::facing_at_first.set(a_team, NO_FACING);
    team::free_build.set(a_team, 0);
}

// ENG 80078AF8 (the team, the number of a pad): the pad becomes the team's
void team_take_pad(CPU* c) {
    const u32 a_team = c->r[4], a_pad = pad_at(c->r[5]);
    team::pad.set(a_team, a_pad);
    give_pad(c, a_team, a_pad);
}

// ENG 80078B4C (the team, a pad): the same with the pad itself, 0 for a team that has none
void team_set_pad(CPU* c) {
    const u32 a_team = c->r[4], a_pad = c->r[5];
    team::pad.set(a_team, a_pad);
    if (a_pad) give_pad(c, a_team, a_pad);
}

// ENG 80078B84 (the team, points, whether a rule of the level gives them)
void team_add_points(CPU* c) {
    const u32 a_team = c->r[4], points = c->r[5], by_rule = c->r[6];
    if (by_rule || setup::all_points(MATCH_SETUP)) team::points.set(a_team, (s32)((u32)team::points(a_team) + points));
}

// ENG 80079CC0 (the team, 1 or 0): from now on it builds freely, or no more. An icon over its pad says that it does
void team_set_free_build(CPU* c) {
    const u32 a_team = c->r[4], wanted = c->r[5];
    if (team::free_build(a_team) == wanted) return;
    team::free_build.set(a_team, wanted);
    if (wanted && !pad::off(team::pad(a_team))) show_free_build(c, team::pad(a_team));
}

// ---------------------------------------------------------------- who joins and who leaves

// ENG 80078D34 (the team, a unit) -> 1, or 0 when the team is full. The new member comes first in the list
u32 team_add_member(CPU* c) {
    const u32 a_team = c->r[4], unit = c->r[5];
    if (group_full(a_team)) return 0;                        // battle_lists.cpp: the game itself did not look
    const u32 place = call_game(c, ROUTINE_TAKE_PLACE, team::members.at(a_team));
    const bool joined = place != game_list::END;
    if (joined) team::units.set(a_team, place, unit);
    return joined;
}

// ENG 80078D8C (the team, a unit) -> 0: it was no member. With its last member a team stops being an enemy to the others,
// unless it plays on without; so does one that is out of the battle at any member it loses
u32 team_remove_member(CPU* c) {
    const u32 a_team = c->r[4], unit = c->r[5];
    if (team::captain(a_team) == unit) team::captain.set(a_team, 0);
    const u32 place = place_in(a_team, MEMBERS, unit);
    if (place == game_list::END) {
        return 0;
    }
    team::units.set(a_team, place, 0);
    call_game(c, ROUTINE_FREE_PLACE, team::members.at(a_team), place);
    const bool empty = group_count(a_team) == 0;             // battle_lists.cpp: one that waited may have come in
    if (empty || team::lost(a_team)) {
        if (!plays_on_without_members()) nobodys_enemy_any_more(c, a_team);
        if (!team::lost(a_team)) team::steered.set(a_team, 0);
    }
    return 1;
}

// ENG 80078F20 (the team, another) -> 1: they are enemies now, for this team; 0: no place, or it is the same team
u32 team_add_enemy(CPU* c) {
    const u32 a_team = c->r[4], other = c->r[5];
    return other == a_team ? 0 : add_team(c, a_team, ENEMIES, other);
}

// ENG 80078F7C (the team, another) -> 1: the other is no enemy any more, 0: it was none
u32 team_remove_enemy(CPU* c) {
    return remove_enemy(c, c->r[4], c->r[5]);
}

// ENG 80079004 (the team, another) -> 1: the other is on its side now, 0: no place
u32 team_add_ally(CPU* c) {
    return add_team(c, c->r[4], ALLIES, c->r[5]);
}
