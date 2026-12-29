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

namespace teams {

// ---------------------------------------------------------------- its members one after the other

u32 first_member(u32 a_team) {
    return member_where(a_team, [](u32) { return true; });
}

u32 next_member(u32 a_team, u32 unit) {
    const u32 list = team::members.at(a_team);
    u32 place = place_in(a_team, MEMBERS, unit);
    if (place == game_list::END) return unit;
    place = game_list::next(list, place);
    if (place == game_list::END) place = game_list::first(list);
    return team::units(a_team, place);
}

u32 place_of_member(u32 a_team, u32 unit) { return place_in(a_team, MEMBERS, unit); }

// ---------------------------------------------------------------- whose something is: a unit, a vehicle, a base

bool has_unit(u32 a_team, u32 unit) { return is_member(a_team, unit); }
bool unit_is_enemy(u32 a_team, u32 unit) { return is_member_of_any(a_team, ENEMIES, unit); }
bool unit_is_ally(u32 a_team, u32 unit) { return is_member_of_any(a_team, ALLIES, unit); }
// A vehicle is of the team its driver is of, of none without one

bool has_vehicle(u32 a_team, u32 a_vehicle) {
    const u32 driver = vehicle::driver(a_vehicle);
    return driver && is_member(a_team, driver);
}

bool vehicle_is_enemy(u32 a_team, u32 a_vehicle) {
    const u32 driver = vehicle::driver(a_vehicle);
    return driver && is_member_of_any(a_team, ENEMIES, driver);
}

bool vehicle_is_ally(u32 a_team, u32 a_vehicle) {
    const u32 driver = vehicle::driver(a_vehicle);
    return driver && is_member_of_any(a_team, ALLIES, driver);
}

bool has_base(u32 a_team, u32 thing) { return is_base_of(a_team, thing); }
bool base_is_enemy(u32 a_team, u32 thing) { return is_base_of_any(a_team, ENEMIES, thing); }
bool base_is_ally(u32 a_team, u32 thing) { return is_base_of_any(a_team, ALLIES, thing); }

// ---------------------------------------------------------------- the member that ...

u32 member_of_computer(u32 a_team, u32 not_this) {
    return member_where(a_team, [not_this](u32 one) { return one != not_this && unit::control(one) == unit::BY_COMPUTER; });
}

u32 member_of_player(u32 a_team) {
    return member_where(a_team, [](u32 one) { return unit::control(one) == unit::BY_PLAYER; });
}

u32 member_in_view(u32 a_team) {
    return member_where(a_team, [](u32 one) { return unit::view(one) != 0; });
}

u32 member_bound_for(u32 a_team, u32 place, u32 not_this) {
    const u32 x_and_y = position::first_half(place);
    const s16 z = position::z(place);
    return member_where(a_team, [=](u32 one) {
        const u32 bound_for = one + unit::BOUND_FOR;
        return one != not_this && position::first_half(bound_for) == x_and_y && position::z(bound_for) == z;
    });
}

// ---------------------------------------------------------------- between the teams

u32 first_of_its_group(u32 a_team) {
    const u32 number = mem_read32(team::number.at(a_team)), group = number + FIRST_GROUP;
    const bool has_group = number < MOST_TEAMS && group < mem_read32(GROUP_COUNT);
    if (!has_group) return 0;
    const u32 its_group = team_at(group);
    const s16 place = (s16)game_list::first(team::members.at(its_group));
    return place != -1 ? mem_read32(team::units.at(its_group, (u32)(s32)place)) : 0;
}

u32 in_the_lead() {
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

}  // namespace teams

// ---------------------------------------------------------------- still called by their addresses (recomp/teams.inc)
u32 team_first_member(CPU* c) { return teams::first_member(c->r[4]); }                             // ENG 800790E4
u32 team_next_member(CPU* c) { return teams::next_member(c->r[4], c->r[5]); }                      // ENG 8007910C
u32 team_member_place(CPU* c) { return teams::place_of_member(c->r[4], c->r[5]); }                 // ENG 800791FC
u32 team_has_unit(CPU* c) { return teams::has_unit(c->r[4], c->r[5]); }                            // ENG 80079B0C
u32 team_unit_is_enemy(CPU* c) { return teams::unit_is_enemy(c->r[4], c->r[5]); }                  // ENG 80079874
u32 team_unit_is_ally(CPU* c) { return teams::unit_is_ally(c->r[4], c->r[5]); }                    // ENG 800799C0
u32 team_has_vehicle(CPU* c) { return teams::has_vehicle(c->r[4], c->r[5]); }                      // ENG 80079B6C
u32 team_vehicle_is_enemy(CPU* c) { return teams::vehicle_is_enemy(c->r[4], c->r[5]); }            // ENG 8007990C
u32 team_vehicle_is_ally(CPU* c) { return teams::vehicle_is_ally(c->r[4], c->r[5]); }              // ENG 80079A58
u32 team_has_base(CPU* c) { return teams::has_base(c->r[4], c->r[5]); }                            // ENG 80079B9C
u32 team_base_is_enemy(CPU* c) { return teams::base_is_enemy(c->r[4], c->r[5]); }                  // ENG 8007993C
u32 team_base_is_ally(CPU* c) { return teams::base_is_ally(c->r[4], c->r[5]); }                    // ENG 80079A88
u32 team_member_of_computer(CPU* c) { return teams::member_of_computer(c->r[4], c->r[5]); }        // ENG 80079D78
u32 team_member_of_player(CPU* c) { return teams::member_of_player(c->r[4]); }                     // ENG 80079DEC
u32 team_member_in_view(CPU* c) { return teams::member_in_view(c->r[4]); }                         // ENG 80079E54
u32 team_member_bound_for(CPU* c) { return teams::member_bound_for(c->r[4], c->r[5], c->r[6]); }   // ENG 80079EB8
u32 team_first_of_its_group(CPU* c) { return teams::first_of_its_group(c->r[4]); }                 // ENG 8007A74C
u32 team_in_the_lead(CPU*) { return teams::in_the_lead(); }                                        // ENG 800A6C58
