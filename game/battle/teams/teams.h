// teams.h - shared by the files of the teams family (team_*.cpp): the battle's teams and the three lists each keeps.
#pragma once
#include "game/battle/memory/game_records.h"
#include "game/console/psx.h"
#include "game/recompiled/region.h"
#include "game/battle/buddies/units.h"
#include "game/battle/memory/stack_room.h"
#include "game/battle/memory/pad_table.h"
#include "game/battle/memory/team_table.h"
#include "team_routines.h"

const u32 GROUP_COUNT = ra(0x800C04B8u);             // how many teams there are and groups of the level's units
const u32 TEAM_COUNT = ra(0x800BDFBCu);              // how many teams this battle has, without the groups
const u32 PLAYING_TEAMS = ra(0x800BE814u);           // of those, the ones that have units from the start, and points
const u32 MATCH_SETUP = ra(0x8004B394u);             // how the match was set up in the menus (namespace setup)

// Where a team can lose all its units and still play
inline bool plays_on_without_members() {
    return setup::has(MATCH_SETUP, battle_trait::NEVER_BEATEN) || setup::map(MATCH_SETUP) == setup::MAP_EMPTY_TEAM_STAYS;
}

inline u32 teams_in_battle() { return mem_read32(TEAM_COUNT); }

// The views of the players, elsewhere in a battle of more than four teams (six.cpp)
inline u32 view_at(u32 number) { return (g_six ? 0x8000A400u : ra(0x800BA764u)) + number * view::SIZE; }

inline u32 view_link_at(u32 number) { return (g_six ? 0x8000B000u : ra(0x800BB37Cu)) + number * view_link::SIZE; }

constexpr u32 FREE_ITS_PLACE = 3;                    // own_routine::END's argument: end it and free its place

// ---------------------------------------------------------------- what a team is asked and told
//
// A function with a CPU* still calls a routine of the game by its address. It loses it with the last of those.
namespace teams {

// ---- its record, who joins it and who leaves it (team_lists.cpp)
void make(u32 a_team);                                // the battle's code is loaded: its record is made
void make_all();                                      // that of every team, and the links of the views, which show nothing yet
void begin(u32 a_team, u32 number);                   // a battle starts: it is empty and without points
void set_pad(CPU* c, u32 a_team, u32 a_pad);          // the pad becomes the team's; 0 for a team that has none
void add_points(u32 a_team, u32 points, bool by_rule);   // without a rule of the level only a battle for points gives them
void set_free_build(CPU* c, u32 a_team, bool wanted);    // it builds freely, or no more. An icon over its pad says that it does
bool add_member(u32 a_team, u32 unit);                // as the first in its list. -> false: the team is full
bool remove_member(u32 a_team, u32 unit);             // -> false: it was no member
bool add_enemy(u32 a_team, u32 other);                // for this team, not for the other. -> false: no place, or the same team
bool remove_enemy(u32 a_team, u32 other);             // -> false: it was no enemy
bool add_ally(u32 a_team, u32 other);                 // -> false: no place

// ---- its members (team_questions.cpp). A unit is 0 where there is none
u32 first_member(u32 a_team);
u32 next_member(u32 a_team, u32 unit);                // the first after the last; for a unit of another team itself
u32 place_of_member(u32 a_team, u32 unit);            // game_list::END: it is not in it
u32 member_of_computer(u32 a_team, u32 not_this);     // another that the computer steers
u32 member_of_player(u32 a_team);
u32 member_in_view(u32 a_team);                       // that a part of the screen follows
u32 member_bound_for(u32 a_team, u32 place, u32 not_this);   // another whose mind is walking to that very place (position)
u32 first_of_its_group(u32 a_team);                   // the first unit of the group that goes with it

// ---- whose something is: a unit, a vehicle (its driver's), a base (a thing that stands on the map); the same file
bool has_unit(u32 a_team, u32 unit);
bool unit_is_enemy(u32 a_team, u32 unit);
bool unit_is_ally(u32 a_team, u32 unit);
bool has_vehicle(u32 a_team, u32 a_vehicle);
bool vehicle_is_enemy(u32 a_team, u32 a_vehicle);
bool vehicle_is_ally(u32 a_team, u32 a_vehicle);
bool has_base(u32 a_team, u32 thing);
bool base_is_enemy(u32 a_team, u32 thing);
bool base_is_ally(u32 a_team, u32 thing);
u32 in_the_lead();                                    // -> the team with the most points, the first of those that have as many

// ---- a battle begins (team_start.cpp)
void place_level_units(CPU* c);                       // the units the level places, each in its group, and the groups against every team
void begin_battle(CPU* c, u32 row_number);            // the teams and their units. A row of first_units: how many teams the level is for, less one
void add_first_unit(CPU* c, u32 row, u32 number, u32 which);   // a first_unit, the team's number, which of its units: made, it stands at its pad
void take_pads(CPU* c);                               // every team gets its pad, with the house and the sign beside it in its colour
void all_against_all();                               // a team the level gave neither enemies nor allies is against all the others
void carry_out_order(CPU* c, u32 script);             // -> where the level's script is read, before a team_order: enemies and allies, and for a
                                                      // team that plays its camera, what it builds first and the crates over its pad
void give_unit(CPU* c, u32 one, u32 number);          // to a team or group: it is one of them, and gets what its type has: a round, a weapon, a mind
void fill(CPU* c, u32 a_team, u32 wanted, bool to_steer, bool to_show);   // units come until it has so many; its player steers the first of
                                                      // them, a view follows it

// ---- whom the players' views follow (team_views.cpp)
void views_leave(CPU* c, u32 gone);                   // each view that followed that unit goes to another, or shows no one
void step_views(CPU* c);                              // once a step: a player who asked, or whose unit is dying, goes on to the next one

// ---- what is counted for the results (team_counts.cpp). A team may be 0: nothing is counted
void begin_counts();
void count_death(CPU* c, u32 dead, u32 killer);       // for the unit's own team, and for the one that hit it last what it has killed
void count_wreck(u32 a_team, u32 wrecked);            // the team that wrecked it, a piece of scenery
void count_up(u32 a_team, u32 what, u32 how_many);    // team_count::Counted. How long a member has lived is not added: the longest counts
void count_order(u32 a_team, u32 its_sound);          // the sound of an order its player gave
void give_awards(u32 how_many_teams);                 // the battle is over: each team's awards; a mission has none

// ---- a battle ends (team_end.cpp)
void look_at_bonus_goals(CPU* c);                     // the mission's, a last time
void gather_units(CPU* c);                            // those that are left stand in a circle where the end is seen
void end_battle(CPU* c, u32 some_ending);             // an ending whose conditions hold
void show_lost(CPU* c, u32 some_ending, u32 number);  // the number of a team that has lost
void play_end_music(u32 named);                       // a bit for each team the ending names: one song if a player is among them, another if not
void see_the_winner(CPU* c, u32 losers);              // a bit for each: the views of players whose team is gone get something to look at
void keep_progress(CPU* c, u32 some_ending);          // of a mission: if the player has won, that is kept with what it opens
void open(CPU* c, u32 some_ending, u32 its_progress);   // its texts for the results, and what it opens once the missions it asks for are won
void keep_result(CPU* c);                             // what the mission's result is made of, kept if it is the best so far
bool no_player_left();                                // none of the teams that players steer has a member left in the battle

}  // namespace teams

void join_team(CPU* c, u32 a_team, u32 one);          // team_start.cpp: it is one of that team's from now on
void show_colour_of(u32 one, u32 a_team);             // the same file

// The same as teams::fill, for those who do not ask it by that name yet
inline void fill_team(CPU* c, u32 a_team, u32 least, bool steered, bool seen) { teams::fill(c, a_team, least, steered, seen); }

bool is_shown_as_winner(u32 number);                 // team_end.cpp: the results name this team among the winners

// While a routine that the match loop calls runs. rt_call (cpu.cpp) knows the loop's own calls, each of which begins a step,
// by their return address: here, as in the game, the calls inside the step have another
class InsideTheStep {
public:
    InsideTheStep(CPU* c, u32 return_address) : cpu_(c), match_loop_(c->r[31]) { c->r[31] = return_address; }
    ~InsideTheStep() { cpu_->r[31] = match_loop_; }
    InsideTheStep(const InsideTheStep&) = delete;
    InsideTheStep& operator=(const InsideTheStep&) = delete;

private:
    CPU* cpu_;
    u32 match_loop_;
};

const u32 ROUTINE_SET_CONTROL = ra(0x80057FB4u);     // (a unit, unit::BY_PLAYER or BY_COMPUTER, 0)
inline void set_control(CPU* c, u32 one, u32 by) {
    call_game(c, ROUTINE_SET_CONTROL, one, by);
}

// Port change: the setup has colours for four teams, and the game would take the fifth's from what follows them, the first
// one's stars. A team the menus did not set up has its colour in its own record (six.cpp)
inline u32 colour_of_team(u32 number) {
    return number < TEAMS_BY_GAME ? setup::colours(MATCH_SETUP, number) : team::colour(team_at(number));
}

// One of a team's lists: the row that holds the units or teams, and where in the record the list of its places is
struct TeamList {
    Fields<u32> row;
    u32 places_in_use;
};
inline constexpr TeamList MEMBERS{team::units, team::members.offset};
inline constexpr TeamList ENEMIES{team::enemies, team::ENEMY_LIST};
inline constexpr TeamList ALLIES{team::allies, team::ALLY_LIST};

// The first in a list, in the list's own order, of which `is_it` says yes. -> its place, game_list::END: none
template <class Question> u32 place_where(u32 a_team, const TeamList& list, Question is_it) {
    const u32 places = a_team + list.places_in_use;
    u32 place = game_list::first(places);
    while (place != game_list::END && !is_it(list.row(a_team, place))) place = game_list::next(places, place);
    return place;
}

inline u32 place_in(u32 a_team, const TeamList& list, u32 one) {
    return place_where(a_team, list, [one](u32 other) { return other == one; });
}
