// teams.h - shared by the files of the teams family (team_*.cpp): the battle's teams and the three lists each keeps.
#pragma once
#include "game_records.h"
#include "psx.h"
#include "region.h"
#include "units.h"

const u32 TEAMS = ra(0x800BAC58u);                   // the teams first, then the level's groups of units
const u32 GROUP_COUNT = ra(0x800C04B8u);             // how many there are of both
const u32 TEAM_COUNT = ra(0x800BDFBCu);              // how many teams this battle has, without the groups
const u32 PLAYING_TEAMS = ra(0x800BE814u);           // of those, the ones that have units from the start, and points
const u32 PADS = ra(0x801166A0u);
const u32 MATCH_SETUP = ra(0x8004B394u);             // how the match was set up in the menus (namespace setup)

// Where a team can lose all its units and still play
inline bool plays_on_without_members() {
    return setup::has(MATCH_SETUP, battle_trait::NEVER_BEATEN) || setup::map(MATCH_SETUP) == setup::MAP_EMPTY_TEAM_STAYS;
}

inline u32 teams_in_battle() { return mem_read32(TEAM_COUNT); }
inline u32 team_at(u32 number) { return TEAMS + number * team::SIZE; }
inline u32 pad_at(u32 number) { return PADS + number * pad::SIZE; }

// The views of the players, elsewhere in a battle of more than four teams (six.cpp)
inline u32 view_at(u32 number) { return (g_six ? 0x8000A400u : ra(0x800BA764u)) + number * view::SIZE; }

inline u32 view_link_at(u32 number) { return (g_six ? 0x8000B000u : ra(0x800BB37Cu)) + number * view_link::SIZE; }

constexpr u32 FREE_ITS_PLACE = 3;                    // own_routine::END's argument: end it and free its place

void join_team(CPU* c, u32 a_team, u32 one);          // team_start.cpp: it is one of that team's from now on
void show_colour_of(u32 one, u32 a_team);             // the same file

// So many units at least for a team: those it lacks come (team_start.cpp). With `steered` its player steers one of them,
// with `seen` its view follows one
const u32 ROUTINE_FILL_TEAM = ra(0x80079F40u);
inline void fill_team(CPU* c, u32 a_team, u32 least, bool steered, bool seen) {
    c->r[6] = steered;
    c->r[7] = seen;
    call_game(c, ROUTINE_FILL_TEAM, a_team, least);
}

// What is counted for a team (namespace team_count), elsewhere too in a battle of more than four
constexpr u32 TEAMS_BY_GAME = 4, MOST_TEAMS = 6;
inline u32 counts_of(u32 number) { return (g_six ? 0x8000B080u : ra(0x800BC060u)) + number * team_count::SIZE; }

bool is_shown_as_winner(u32 number);                 // team_end.cpp: the results name this team among the winners

u32 kills_at(u32 team, u32 victim);                   // team_counts.cpp: where the kills of one of them among the other are counted

// Room on the game's stack for as long as this lives
class StackRoom {
public:
    StackRoom(CPU* c, u32 bytes) : cpu_(c), before_(c->r[29]) { c->r[29] -= bytes; }
    ~StackRoom() { cpu_->r[29] = before_; }
    StackRoom(const StackRoom&) = delete;
    StackRoom& operator=(const StackRoom&) = delete;
    u32 address() const { return cpu_->r[29]; }

private:
    CPU* cpu_;
    u32 before_;
};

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
    c->r[6] = 0;
    call_game(c, ROUTINE_SET_CONTROL, one, by);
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
