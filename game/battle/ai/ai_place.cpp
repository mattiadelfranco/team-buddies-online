// ai_place.cpp - the goal with which a mind picks the place its next orders take it to (sort 45, ai.h), by the number of the
// order: a zone of the level, a stop of its round, or one of the places the level lists. Over with its first bit.
#include "ai.h"
#include "ai_mines.h"
#include "game/battle/buddies/units.h"
#include "game/battle/memory/team_table.h"
#include "game/battle/crates/crates.h"
#include "game/battle/map/level.h"
#include "game/battle/map/level_parts.h"
#include "game/battle/rules/rules.h"
#include "game/battle/teams/teams.h"

namespace ai {
namespace {

constexpr u32 AREA_COUNT = ra(0x800BFEECu);         // how many tunnels the level has
constexpr u32 PLACE_IN_LIST = ra(0x800B5804u);      // s16: which of the places in LEVEL_PLACES counts now
constexpr u32 ANY_TEAM = ~0u;

enum PlaceOrder : u32 {
    ANOTHERS_ZONE = 2, LEADERS_ZONE = 5, LISTED_AT_60 = 121, LISTED_AT_56 = 135, HEALTH = 148, OWN_GOAL = 184, NEAREST_GROUND = 416,
    PLACE_OF_THE_LEVEL = 492, NOWHERE = 615, ANOTHERS_GOAL = 626, STOP_NEAR = 637, STOP_NEXT = 638, STOP_FIRST = 647,
    TO_LAY_A_MINE = 675, AWAY_FROM_ENEMY = 677      // ours
};

// ------------------------------------------------------------------ the places a level lists
// A part of the level with places: how many there are, and then a position for each. What it has two of them for is not known
enum PlacePart : u32 { LEVEL_PLACES = 4, PLACES_AT_56 = 56, PLACES_AT_60 = 60 };

struct Places {
    u32 count, first;
    u32 at(u32 number) const { return first + position::SIZE * number; }
};
Places places_in(PlacePart part) {
    const u32 COUNT_BYTES = 4;
    const u32 list = part_of_level(part);
    return {mem_read32(list), list + COUNT_BYTES};
}

// Whether no other of its team has that place in mind
bool is_free(const Job& job, u32 place) {
    const u32 who = teams::member_bound_for(unit::team(job.buddy), place, job.buddy);
    return !who || who == job.buddy;
}

// The middle of its team's pad; without one, of the map
void write_middle_of_pad(const Job& job, u32 to) {
    const u32 MIDDLE_SQUARE = 4;
    const u32 its_pad = team::pad(unit::team(job.buddy));
    if (its_pad) crates::square_middle(its_pad, to, MIDDLE_SQUARE);
    else clear_place(to);
}

// GAME 800DFC74 and 800DFDE8: the free place nearest to its team's pad. False: they are all taken, or there is none
bool take_place_near_pad(const Job& job, PlacePart part) {
    const Places places = places_in(part);
    const StackRoom middle(job.c, position::SIZE);
    write_middle_of_pad(job, middle.address());
    u32 found = 0;
    u32 least = ~0u;
    for (u32 i = 0; i < places.count; i++) {
        const u32 place = places.at(i);
        if (!is_free(job, place)) continue;
        const u32 distance = distance_squared(middle.address(), place);
        if (distance < least) {
            found = place;
            least = distance;
        }
    }
    if (found) set_point(job.of_mind, found);
    else forget_point(job.of_mind);
    return has_point(job.of_mind);
}

// A place on the stack, empty until one of the game's routines writes it: they leave its last half as it was
class NewPlace {
public:
    explicit NewPlace(CPU* c) : room(c, position::SIZE) { clear_place(room.address()); }
    u32 address() const { return room.address(); }
private:
    const StackRoom room;
};

// ------------------------------------------------------------------ zones
struct ZoneWanted {
    sensor::Mode mode;
    u32 not_of, of;                                 // numbers of teams or ANY_TEAM; with `of` the other does not count
};

u32 nearest_zone(const Job& job, const ZoneWanted& wanted) {
    return rules::nearest_zone_of(place_of(job.buddy), wanted.mode, wanted.not_of, wanted.of);
}

void set_point_in_zone(const Job& job, u32 zone) {
    const NewPlace place(job.c);
    const u32 middle = place.address();
    position::x.set(middle, sensor::middle_x(zone));
    position::z.set(middle, sensor::middle_z(zone));
    position::y.set(middle, height_of_ground(middle));
    set_point(job.of_mind, middle);
}

// GAME 800DFFAC: false when there is no such zone
bool take_zone(const Job& job, const ZoneWanted& wanted) {
    const u32 zone = nearest_zone(job, wanted);
    if (zone) set_point_in_zone(job, zone);
    mind::area.set(job.of_mind, zone);
    return zone != 0;
}

u32 number_of_its_team(const Job& job) { return team::number(unit::team(job.buddy)); }

void take_anothers_zone(const Job& job) { take_zone(job, {sensor::ZONE_TO_TAKE, number_of_its_team(job), ANY_TEAM}); }

void take_leaders_zone(const Job& job) {
    const u32 leader = team::number(teams::in_the_lead());
    if (!take_zone(job, {sensor::ZONE_TO_TAKE, number_of_its_team(job), leader})) take_anothers_zone(job);
}

// Of the groups of units that come after the teams, each goes to the goal of one of those
void take_own_goal(const Job& job) {
    const u32 number = number_of_its_team(job);
    take_zone(job, {sensor::GOAL, ANY_TEAM, number < FIRST_GROUP ? number : number - FIRST_GROUP});
}

// ------------------------------------------------------------------ the goal
// write_stop: which stop of the round it makes
void take_stop(const Job& job, void (*write_stop)(CPU* c, u32 buddy, u32 where_to_write)) {
    const NewPlace place(job.c);
    write_stop(job.c, job.buddy, place.address());
    set_point(job.of_mind, place.address());
}

void take_middle_of_area(const Job& job) {
    const NewPlace place(job.c);
    const u32 area = level::nearest_tunnel(shots::vector_at(place_of(job.buddy)));
    shots::write_vector(place.address(), level::middle_of_tunnel(area));
    set_point(job.of_mind, place.address());
    walk_past(job.of_mind, 0);
}

void take_place_of_level(const Job& job) {
    const Places places = places_in(LEVEL_PLACES);
    if (!places.count) return;
    set_point(job.of_mind, places.at((u32)(s32)(s16)mem_read16(PLACE_IN_LIST)));
    walk_past(job.of_mind, 0);
}

// False when it did not go well
bool take_place(const Job& job) {
    forget_point(job.of_mind);
    switch (job.order()) {
    case ANOTHERS_ZONE: take_anothers_zone(job); return true;
    case LEADERS_ZONE: take_leaders_zone(job); return true;
    case HEALTH: take_zone(job, {sensor::HEALTH_ZONE, ANY_TEAM, ANY_TEAM}); return true;
    case OWN_GOAL: take_own_goal(job); return true;
    // GAME 800DFF5C, which by a fault of the game's does not look whether there is one
    case ANOTHERS_GOAL: set_point_in_zone(job, nearest_zone(job, {sensor::GOAL, number_of_its_team(job), ANY_TEAM})); return true;
    case LISTED_AT_56: return take_place_near_pad(job, PLACES_AT_56);
    case LISTED_AT_60: return take_place_near_pad(job, PLACES_AT_60);
    case NEAREST_GROUND: take_middle_of_area(job); return true;
    case PLACE_OF_THE_LEVEL: take_place_of_level(job); return true;
    case STOP_NEAR: take_stop(job, unit_nearest_stop); return true;
    case STOP_NEXT: take_stop(job, unit_next_stop); return true;
    case STOP_FIRST: take_stop(job, unit_first_stop); return true;
    case TO_LAY_A_MINE: return mines::take_place_to_lay(job);
    case AWAY_FROM_ENEMY: return mines::take_place_away_from_enemy(job);
    case NOWHERE: default: return true;
    }
}

bool there_is_a_place(const Job& job) {
    switch (job.order()) {
    case ANOTHERS_ZONE: return rules::count_not_of(sensor::ZONE_TO_TAKE, number_of_its_team(job)) != 0;
    case LISTED_AT_56: return places_in(PLACES_AT_56).count != 0;
    case LISTED_AT_60: return places_in(PLACES_AT_60).count != 0;
    case NEAREST_GROUND: return mem_read32(AREA_COUNT) != 0;
    case STOP_NEAR: case STOP_NEXT: case STOP_FIRST: return unit::route(job.buddy) != 0;
    default: return true;
    }
}

struct FindPlace final : Goal {
    using Goal::Goal;
    bool is_possible(const Job& job) const override;
    bool act(const Job& job) const override { return goal_over(job.c, job.of_goal, take_place(job)); }    // GAME 800E01D4
};

// GAME 800E0028. When there is nowhere to go, it forgets where it was going too, but for the zone of the team in the lead
bool FindPlace::is_possible(const Job& job) const {
    if (job.order() == LEADERS_ZONE) return teams::in_the_lead() != unit::team(job.buddy);
    if (there_is_a_place(job)) return true;
    forget_point(job.of_mind);
    return false;
}

} // namespace

const Goal& FIND_PLACE = FindPlace{ra(0x800C5E3Cu)};

} // namespace ai

// ------------------------------------------------------------------ as the game called them, with their arguments in the registers (game/tests)
using namespace ai;

u32 ai_place_act(CPU* c) { return FIND_PLACE.act({c, c->r[4]}); }                  // GAME 800E01D4
u32 ai_place_is_possible(CPU* c) { return FIND_PLACE.is_possible({c, c->r[4]}); }  // GAME 800E0028
