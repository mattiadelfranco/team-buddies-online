// team_lists.cpp - the rewrite's teams family: a team's record as a battle starts, who joins it and leaves it, its
// enemies and its allies, its points.
//
// A team keeps three lists of the same make, each a fixed row of places and the chain of those in use (game_records.h,
// namespace game_list): its members, the teams against it and the teams on its side. A level's group of placed units is
// a team too.
#include "game/battle/memory/game_records.h"
#include "teams.h"
#include "game/battle/memory/lists.h"
#include "game/battle/buddies/units.h"
#include "shared/team_colours.h"

namespace {

// ---------------------------------------------------------------- the game's routines and places used here
const u32 ROUTINE_COLOUR_PAD = ra(0x800A7AB0u);      // (a pad, a colour): the ground under it is drawn in it
const u32 ROUTINE_SQUARE_MIDDLE = ra(0x800E939Cu);   // (a pad, where to write the place, the square)
const u32 ROUTINE_GROUND_HEIGHT = ra(0x800AB6B0u);   // (-> a place)
const u32 ROUTINE_NEW_EFFECT = ra(0x80084314u);      // () -> the record of a new effect
const u32 ROUTINE_SHOW_ICON = ra(0x80086228u);       // (an effect, -> a place, 0, its kind, size, icon, colour, 0)
const u32 TEAM_ROUTINES = ra(0x800536D8u);           // the game's table of a team's routines

constexpr u32 NO_SQUARE = ~0u;
constexpr s16 NO_FACING = -4096;
constexpr s16 GHOSTS_FOR_EVER = -1, LAST_BOAST_AT_START = 32000;

void give_pad(CPU* c, u32 a_team, u32 a_pad) {
    pad::team.set(a_pad, a_team);
    call_game(c, ROUTINE_COLOUR_PAD, a_pad, team::colour(a_team));
}

// Puts another team in a list of teams. -> false: there is no place
bool add_team(u32 a_team, const TeamList& list, u32 other) {
    const u32 place = lists::take(a_team + list.places_in_use);
    if (place == game_list::END) return false;
    list.row.set(a_team, place, other);
    return true;
}

void nobodys_enemy_any_more(u32 a_team) {
    for (u32 i = 0; i < mem_read32(GROUP_COUNT); i++) teams::remove_enemy(team_at(i), a_team);
}

// An icon rises over the team's pad: from now on it builds what it likes
void show_free_build(CPU* c, u32 a_pad) {
    constexpr u32 PAD_MIDDLE = 4, HEIGHT = 256, RISING = 11, SIZE = 512, ICON = 41, GREY = 0x808080;
    const StackRoom room(c, position::SIZE);
    const u32 place = room.address();
    call_game(c, ROUTINE_SQUARE_MIDDLE, a_pad, place, PAD_MIDDLE);
    position::y.set(place, (s16)(call_game(c, ROUTINE_GROUND_HEIGHT, place) - HEIGHT));
    position::half_6.set(place, 0);                          // no one reads it; the game copied along what lay there
    const u32 effect = call_game(c, ROUTINE_NEW_EFFECT);
    call_game(c, ROUTINE_SHOW_ICON, {effect, place, 0, RISING, SIZE, ICON, GREY, 0});
}

}  // namespace

// ---------------------------------------------------------------- its record

u32 team_first() { return team_at(0); }

u32 team_colour_in_game(u32 place) {
    const u32 DISC_TABLE = ra(0x800BCAA8u);        // a word for each colour of the disc
    const int colour = (int)((place - DISC_TABLE) / 4);
    return team_colours::is_of_port(colour) ? team_colours::as_in_game(team_colours::of(colour).plain) : mem_read32(place);
}

namespace teams {

void make(u32 a_team) {
    team::routines.set(a_team, TEAM_ROUTINES);
    for (const u32 list : {team::members.offset, team::ENEMY_LIST, team::ALLY_LIST}) lists::forget_rows_of(a_team + list);
    team::ghosts_left.set(a_team, GHOSTS_FOR_EVER);
    team::last_boast.set(a_team, LAST_BOAST_AT_START);
}

void make_all() {
    constexpr u32 VIEW_LINKS_BY_GAME = 5;
    for (u32 number = 0; number < TEAM_PLACES; number++) make(team_at(number));
    for (u32 i = 0; i < (g_six ? MOST_PLAYERS + 1 : VIEW_LINKS_BY_GAME); i++)
        for (const auto& word : {view_link::picture, view_link::camera, view_link::view}) word.set(view_link_at(i), 0);
}

void begin(u32 a_team, u32 number) {
    mem_write32(team::number.at(a_team), number);            // the game writes the two bytes after it as well
    lists::lay_out_list(team::members.at(a_team), team::UNIT_PLACES);
    lists::lay_out_list(a_team + team::ENEMY_LIST, team::ALLY_PLACES);
    lists::lay_out_list(a_team + team::ALLY_LIST, team::ALLY_PLACES);
    team::empty_square.set(a_team, NO_SQUARE);
    team::build_item.set(a_team, 0);
    team::captain.set(a_team, 0);
    team::lost.set(a_team, 0);
    for (const auto& word : {team::word_20, team::word_24, team::order_mark, team::steered}) word.set(a_team, 0);
    team::points.set(a_team, 0);
    team::facing_at_first.set(a_team, NO_FACING);
    team::free_build.set(a_team, 0);
}

void set_pad(CPU* c, u32 a_team, u32 a_pad) {
    team::pad.set(a_team, a_pad);
    if (a_pad) give_pad(c, a_team, a_pad);
}

void add_points(u32 a_team, u32 points, bool by_rule) {
    if (by_rule || setup::all_points(MATCH_SETUP)) team::points.set(a_team, (s32)((u32)team::points(a_team) + points));
}

void set_free_build(CPU* c, u32 a_team, bool wanted) {
    if (team::free_build(a_team) == wanted) return;
    team::free_build.set(a_team, wanted);
    if (wanted && !pad::off(team::pad(a_team))) show_free_build(c, team::pad(a_team));
}

// ---------------------------------------------------------------- who joins and who leaves

bool add_member(u32 a_team, u32 unit) {
    if (group_full(a_team)) return false;                    // battle_lists.cpp: the game itself did not look
    const u32 place = lists::take(team::members.at(a_team));
    const bool joined = place != game_list::END;
    if (joined) team::units.set(a_team, place, unit);
    return joined;
}

// With its last member a team stops being an enemy to the others, unless it plays on without; so does one that is out of
// the battle at any member it loses
bool remove_member(u32 a_team, u32 unit) {
    if (team::captain(a_team) == unit) team::captain.set(a_team, 0);
    const u32 place = place_in(a_team, MEMBERS, unit);
    if (place == game_list::END) return false;
    team::units.set(a_team, place, 0);
    lists::give_back(team::members.at(a_team), place);
    const bool empty = group_count(a_team) == 0;             // battle_lists.cpp: one that waited may have come in
    if (empty || team::lost(a_team)) {
        if (!plays_on_without_members()) nobodys_enemy_any_more(a_team);
        if (!team::lost(a_team)) team::steered.set(a_team, 0);
    }
    return true;
}

bool add_enemy(u32 a_team, u32 other) { return other != a_team && add_team(a_team, ENEMIES, other); }

bool remove_enemy(u32 a_team, u32 other) {
    const u32 place = place_in(a_team, ENEMIES, other);
    if (place == game_list::END) return false;
    team::enemies.set(a_team, place, 0);
    lists::give_back(a_team + team::ENEMY_LIST, place);
    return true;
}

bool add_ally(u32 a_team, u32 other) { return add_team(a_team, ALLIES, other); }

}  // namespace teams

// ---------------------------------------------------------------- still called by their addresses (recomp/teams.inc)
u32 team_make(CPU* c) { return teams::make(c->r[4]), c->r[4]; }                         // ENG 80078BB8
void team_make_all(CPU* c) { if (c->r[4] == 1 && c->r[5] == 0xFFFF) teams::make_all(); }   // ENG 800A722C: 1 made, or 0 ended, and 0xFFFF for the battle
void team_begin(CPU* c) { teams::begin(c->r[4], c->r[5]); }                             // ENG 80078A7C
void team_take_pad(CPU* c) { teams::set_pad(c, c->r[4], pad_at(c->r[5])); }             // ENG 80078AF8
void team_set_pad(CPU* c) { teams::set_pad(c, c->r[4], c->r[5]); }                      // ENG 80078B4C
void team_add_points(CPU* c) { teams::add_points(c->r[4], c->r[5], c->r[6] != 0); }     // ENG 80078B84
void team_set_free_build(CPU* c) { teams::set_free_build(c, c->r[4], c->r[5] != 0); }   // ENG 80079CC0
u32 team_add_member(CPU* c) { return teams::add_member(c->r[4], c->r[5]); }             // ENG 80078D34
u32 team_remove_member(CPU* c) { return teams::remove_member(c->r[4], c->r[5]); }       // ENG 80078D8C
u32 team_add_enemy(CPU* c) { return teams::add_enemy(c->r[4], c->r[5]); }               // ENG 80078F20
u32 team_remove_enemy(CPU* c) { return teams::remove_enemy(c->r[4], c->r[5]); }         // ENG 80078F7C
u32 team_add_ally(CPU* c) { return teams::add_ally(c->r[4], c->r[5]); }                 // ENG 80079004
