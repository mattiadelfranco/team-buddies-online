// team_questions.cpp - the rewrite's teams family: what the rest of the game asks about a team. Who is in it, whether
// something is its own, its enemies' or its allies', which of its members is the one wanted, who leads.
#include "game/battle/memory/game_records.h"
#include "teams.h"

namespace {


bool is_member(u32 a_team, u32 unit) { return place_in(a_team, MEMBERS, unit) != game_list::END; }

// A unit is of one of the teams in a list when it is among that team's members
bool is_member_of_any(u32 a_team, const TeamList& teams, u32 unit) {
    return place_where(a_team, teams, [unit](u32 other) { return is_member(other, unit); }) != game_list::END;
}

bool is_base_of(u32 a_team, u32 thing) { return pad::base_thing(team::pad(a_team)) == thing; }

bool is_base_of_any(u32 a_team, const TeamList& teams, u32 thing) {
    if (!(scenery::flags(thing) & scenery::BASE)) return false;
    return place_where(a_team, teams, [thing](u32 other) { return is_base_of(other, thing); }) != game_list::END;
}

// -> the first member of which `is_it` says yes, 0 none
template <class Question> u32 member_where(u32 a_team, Question is_it) {
    const u32 place = place_where(a_team, MEMBERS, is_it);
    return place == game_list::END ? 0 : team::units(a_team, place);
}

}  // namespace

// ---------------------------------------------------------------- its members one after the other

// ENG 800790E4 (the team) -> its first member, 0 none
u32 team_first_member(CPU* c) {
    return member_where(c->r[4], [](u32) { return true; });
}

// ENG 8007910C (the team, a member) -> the member after it, the first after the last; for a unit of another team itself
u32 team_next_member(CPU* c) {
    const u32 a_team = c->r[4], unit = c->r[5], list = team::members.at(a_team);
    u32 place = place_in(a_team, MEMBERS, unit);
    if (place == game_list::END) return unit;
    place = game_list::next(list, place);
    if (place == game_list::END) place = game_list::first(list);
    return team::units(a_team, place);
}

// ENG 800791FC (the team, a unit) -> its place in the team, 0xFFFF when it is not in it
u32 team_member_place(CPU* c) {
    return place_in(c->r[4], MEMBERS, c->r[5]);
}

// ---------------------------------------------------------------- whose something is: a unit, a vehicle, a base

// ENG 80079B0C (the team, a unit) -> 1: the unit is one of its members
u32 team_has_unit(CPU* c) {
    return is_member(c->r[4], c->r[5]);
}

// ENG 80079874 (the team, a unit) -> 1: the unit is of one of its enemies
u32 team_unit_is_enemy(CPU* c) {
    return is_member_of_any(c->r[4], ENEMIES, c->r[5]);
}

// ENG 800799C0 (the team, a unit) -> 1: the unit is of one of its allies
u32 team_unit_is_ally(CPU* c) {
    return is_member_of_any(c->r[4], ALLIES, c->r[5]);
}

// A vehicle is of the team its driver is of, of none without one

// ENG 80079B6C (the team, a vehicle) -> 1: it is its own
u32 team_has_vehicle(CPU* c) {
    const u32 driver = vehicle::driver(c->r[5]);
    return driver && is_member(c->r[4], driver);
}

// ENG 8007990C (the team, a vehicle) -> 1: it is an enemy's
u32 team_vehicle_is_enemy(CPU* c) {
    const u32 driver = vehicle::driver(c->r[5]);
    return driver && is_member_of_any(c->r[4], ENEMIES, driver);
}

// ENG 80079A58 (the team, a vehicle) -> 1: it is an ally's
u32 team_vehicle_is_ally(CPU* c) {
    const u32 driver = vehicle::driver(c->r[5]);
    return driver && is_member_of_any(c->r[4], ALLIES, driver);
}

// ENG 80079B9C (the team, a thing that stands on the map) -> 1: it is its base
u32 team_has_base(CPU* c) {
    return is_base_of(c->r[4], c->r[5]);
}

// ENG 8007993C (the team, a thing that stands on the map) -> 1: it is the base of an enemy
u32 team_base_is_enemy(CPU* c) {
    return is_base_of_any(c->r[4], ENEMIES, c->r[5]);
}

// ENG 80079A88 (the team, a thing that stands on the map) -> 1: it is the base of an ally
u32 team_base_is_ally(CPU* c) {
    return is_base_of_any(c->r[4], ALLIES, c->r[5]);
}

// ---------------------------------------------------------------- the member that ...

// ENG 80079D78 (the team, a unit) -> another member that the computer steers, 0 none
u32 team_member_of_computer(CPU* c) {
    const u32 not_this = c->r[5];
    return member_where(c->r[4], [not_this](u32 one) { return one != not_this && unit::control(one) == unit::BY_COMPUTER; });
}

// ENG 80079DEC (the team) -> the member that a player steers, 0 none
u32 team_member_of_player(CPU* c) {
    return member_where(c->r[4], [](u32 one) { return unit::control(one) == unit::BY_PLAYER; });
}

// ENG 80079E54 (the team) -> the member that a part of the screen follows, 0 none
u32 team_member_in_view(CPU* c) {
    return member_where(c->r[4], [](u32 one) { return unit::view(one) != 0; });
}

// ENG 80079EB8 (the team, -> a place, a unit) -> another member whose mind is walking to that very place, 0 none
u32 team_member_bound_for(CPU* c) {
    const u32 place = c->r[5], not_this = c->r[6];
    const u32 x_and_y = position::first_half(place);
    const s16 z = position::z(place);
    return member_where(c->r[4], [=](u32 one) {
        const u32 bound_for = one + unit::BOUND_FOR;
        return one != not_this && position::first_half(bound_for) == x_and_y && position::z(bound_for) == z;
    });
}

// ---------------------------------------------------------------- between the teams

// ENG 8007A74C (a team) -> the first unit of the group that goes with it, 0 none
u32 team_first_of_its_group(CPU* c) {
    const u32 number = mem_read32(team::number.at(c->r[4])), group = number + FIRST_GROUP;
    const bool has_group = number < MOST_TEAMS && group < mem_read32(GROUP_COUNT);
    if (!has_group) return 0;
    const u32 its_group = team_at(group);
    const s16 place = (s16)game_list::first(team::members.at(its_group));
    return place != -1 ? mem_read32(team::units.at(its_group, (u32)(s32)place)) : 0;
}

// ENG 800A6C58 () -> the team with the most points, the first of those that have as many; 0 without teams
u32 team_in_the_lead(CPU* c) {
    const u32 teams = mem_read32(GROUP_COUNT);
    s32 most = INT32_MIN;
    u32 leader = 0;
    for (u32 i = 0; i < teams; i++) {
        const s32 points = team::points(team_at(i));
        if (points <= most) continue;
        most = points;
        leader = team_at(i);
    }
    return leader;
}
