// ai_nearest.cpp - which of the battle's units is nearest to a Buddy of the computer (ai.h).
//
// Distances are on the ground and squared, as in ai_questions.cpp. Of two as near the first one met counts.
#include "ai.h"

namespace ai {
namespace {

constexpr u32 TEAMS = ra(0x800BAC58u);              // the teams first, then the level's groups of units
constexpr u32 TEAM_COUNT = ra(0x800BDFBCu);
constexpr u32 GROUP_COUNT = ra(0x800C04B8u);        // how many there are of both
constexpr u32 FIRST_OF_ITS_GROUP = ra(0x8007A74Cu); // a team: the first unit of the group that goes with it, 0 none

u32 record_of_team(u32 number) { return TEAMS + team::SIZE * number; }

struct Nearest {
    u32 unit = 0;
    u32 distance = ~0u;
    bool take_if_nearer(u32 other, u32 its_distance) {
        if (its_distance >= distance) return false;
        unit = other;
        distance = its_distance;
        return true;
    }
};

bool is_gone(u32 other) { return (unit::state_flags(other) & unit::GONE) != 0; }
bool hides_from(CPU* c, u32 other, u32 buddy) {
    return method(c, other, unit::routines.offset, thing::HIDDEN_FROM, buddy) != 0;
}

// Friends always count, others only when it can see them and they are not pumped up
bool can_be_chosen(CPU* c, u32 buddy, u32 other) {
    if (other == buddy) return false;
    const bool is_friend = unit::team(other) == unit::team(buddy);
    if (!is_friend && (hides_from(c, other, buddy) || unit::swollen(other) != 0)) return false;
    return !is_gone(other);
}

// Of the units in a row, whose places in use `list` has. Looks only for one nearer than `nearest` already is
void look_among_units(CPU* c, u32 buddy, u32 row, u32 list, Nearest& nearest) {
    for (u32 i = game_list::first(list); i != game_list::END; i = game_list::next(list, i)) {
        const u32 other = word_at(row, i);
        if (can_be_chosen(c, buddy, other))
            nearest.take_if_nearer(other, distance_squared(buddy + unit::POSITION, other + unit::POSITION));
    }
}

bool is_of_type(u32 other, u32 type) {
    return type == ANY_TYPE || unit_type::number(unit::type(other)) == type;
}

} // namespace

// Of the whole battle, friend or not
u32 nearest_of_all(CPU* c, u32 buddy, u32 sort, u32 type) {
    Nearest nearest;
    for (u32 number = 0; number < mem_read32(GROUP_COUNT); number++) {
        each_member(record_of_team(number), [&](u32 other) {
            const bool is_wanted = other != buddy && sort_of(c, other) == sort && is_of_type(other, type);
            if (is_wanted && !hides_from(c, other, buddy) && !is_gone(other))
                nearest.take_if_nearer(other, distance_squared(buddy + unit::POSITION, other + unit::POSITION));
            return true;
        });
    }
    return nearest.unit;
}

// What each team has to guard or to bring home is the first unit of a group of the level's that goes with it
u32 nearest_treasured(CPU* c, u32 own_team, u32 place) {
    Nearest nearest;
    for (u32 number = 0; number < mem_read32(TEAM_COUNT); number++) {
        const u32 of_team = record_of_team(number);
        if (of_team == own_team) continue;
        const u32 treasured = call(c, FIRST_OF_ITS_GROUP, of_team);
        if (treasured) nearest.take_if_nearer(treasured, distance_squared(treasured + unit::POSITION, place));
    }
    return nearest.unit;
}

// A team's nearest unit is found first, and only then whether it is of the sort: when it is not, its team has none to offer.
u32 nearest_of_teams(CPU* c, u32 buddy, u32 row, u32 list, u32 sort) {
    Nearest nearest;
    for (u32 i = game_list::first(list); i != game_list::END; i = game_list::next(list, i)) {
        const u32 of_team = word_at(row, i);
        Nearest in_team;
        look_among_units(c, buddy, team::units.at(of_team, 0), team::members.at(of_team), in_team);
        if (in_team.unit && (sort == ANY_SORT || sort_of(c, in_team.unit) == sort))
            nearest.take_if_nearer(in_team.unit, in_team.distance);
    }
    return nearest.unit;
}

u32 nearest_of_units(CPU* c, u32 buddy, u32 row, u32 list) {
    Nearest nearest;
    look_among_units(c, buddy, row, list, nearest);
    return nearest.unit;
}

} // namespace ai

// ------------------------------------------------------------------ in the place of the game's routines
using namespace ai;

// ENG 8007A280 (a unit, a sort of thing, a type of unit or ~0 for any) -> the nearest one of the battle, 0 none
u32 ai_nearest_of_all(CPU* c) { return nearest_of_all(c, c->r[4], c->r[5], c->r[6]); }

// ENG 8007A490 (a unit, a row of teams, the list of its places in use, a sort or ANY_SORT) -> their nearest unit, 0 none
u32 ai_nearest_of_teams(CPU* c) { return nearest_of_teams(c, c->r[4], c->r[5], c->r[6], c->r[7]); }

// ENG 8007A5C0 (a unit, a row of units, the list of its places in use, -> the distance to beat) -> the nearest of them, whose
// distance takes the place of the other; 0 when none is nearer than that
u32 ai_nearest_of_row(CPU* c) {
    const u32 buddy = c->r[4], row = c->r[5], list = c->r[6], distance_at = c->r[7];
    Nearest nearest;
    nearest.distance = mem_read32(distance_at);
    look_among_units(c, buddy, row, list, nearest);
    if (nearest.unit) mem_write32(distance_at, nearest.distance);
    return nearest.unit;
}

// ENG 8007A7B8 (a team, a place) -> the nearest unit that another team has to guard or to bring home, 0 none
u32 ai_nearest_treasured(CPU* c) { return nearest_treasured(c, c->r[4], c->r[5]); }
