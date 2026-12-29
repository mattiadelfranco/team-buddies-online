// ai_place.cpp - the goal with which a mind picks the place its next orders take it to (sort 45, ai.h), by the number of the
// order: a zone of the level, a stop of its round, or one of the places the level lists. Over with its first bit.
#include "ai.h"
#include "game/battle/memory/team_table.h"

namespace ai {
namespace {

namespace routine {
// the game's routines these call: what each takes, and what it answers
constexpr u32 LEVEL_PART = ra(0x800ABD04u);         // a part of the level: its address
constexpr u32 PAD_SQUARE_MIDDLE = ra(0x800E939Cu);  // pad, where to write it, which square
constexpr u32 MEMBER_AT_POINT = ra(0x80079EB8u);    // team, place, unit: the member that has this place in mind, 0 none
constexpr u32 NEAREST_ZONE = ra(0x800EBF5Cu);       // place, sensor::Mode, a team, a team: of the second, or if ~0 not of the first
constexpr u32 ZONES_NOT_OF = ra(0x800EC094u);       // sensor::Mode, a team: how many there are that are not its own
constexpr u32 GROUND_HEIGHT = ra(0x800AB6B0u);      // place
constexpr u32 TEAM_IN_THE_LEAD = ra(0x800A6C58u);   // (): the team with the most points
constexpr u32 NEAREST_AREA = ra(0x80083100u);       // place: the nearest open tunnel (level_ways.cpp), 0 none
constexpr u32 AREA_MIDDLE = ra(0x800830C4u);        // tunnel, where to write it
constexpr u32 NEAREST_STOP = ra(0x8005DE30u);       // unit, where to write it: the stops of the round it makes: the nearest,
constexpr u32 NEXT_STOP = ra(0x8005DF68u);          // the next,
constexpr u32 FIRST_STOP = ra(0x8005E128u);         // and the first
}

constexpr u32 NO_POINT = ra(0x8010E674u);           // a place, what a mind's point is when it has none
constexpr u32 AREA_COUNT = ra(0x800BFEECu);         // how many tunnels the level has
constexpr u32 PLACE_IN_LIST = ra(0x800B5804u);      // s16: which of the places in LEVEL_PLACES counts now
constexpr u32 ANY_TEAM = ~0u;

enum PlaceOrder : u32 {
    ANOTHERS_ZONE = 2, LEADERS_ZONE = 5, LISTED_AT_60 = 121, LISTED_AT_56 = 135, HEALTH = 148, OWN_GOAL = 184, NEAREST_GROUND = 416,
    PLACE_OF_THE_LEVEL = 492, NOWHERE = 615, ANOTHERS_GOAL = 626, STOP_NEAR = 637, STOP_NEXT = 638, STOP_FIRST = 647
};

// ------------------------------------------------------------------ the places a level lists
// A part of the level with places: how many there are, and then a position for each. What it has two of them for is not known
enum PlacePart : u32 { LEVEL_PLACES = 4, PLACES_AT_56 = 56, PLACES_AT_60 = 60 };

struct Places {
    u32 count, first;
    u32 at(u32 number) const { return first + position::SIZE * number; }
};
Places places_in(CPU* c, PlacePart part) {
    const u32 COUNT_BYTES = 4;
    const u32 list = call_game(c, routine::LEVEL_PART, part);
    return {mem_read32(list), list + COUNT_BYTES};
}

// Whether no other of its team has that place in mind
bool is_free(const Job& job, u32 place) {
    const u32 who = call_game(job.c, routine::MEMBER_AT_POINT, unit::team(job.buddy), place, job.buddy);
    return !who || who == job.buddy;
}

// The middle of its team's pad; without one, of the map
void write_middle_of_pad(const Job& job, u32 to) {
    const u32 MIDDLE_SQUARE = 4;
    const u32 its_pad = team::pad(unit::team(job.buddy));
    if (its_pad) call_game(job.c, routine::PAD_SQUARE_MIDDLE, its_pad, to, MIDDLE_SQUARE);
    else clear_place(to);
}

// GAME 800DFC74 and 800DFDE8: the free place nearest to its team's pad. False: they are all taken, or there is none
bool take_place_near_pad(const Job& job, PlacePart part) {
    const Places places = places_in(job.c, part);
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
    set_point(job.of_mind, found ? found : NO_POINT);
    return position::y(job.of_mind + mind::POINT) != position::y(NO_POINT);     // no place has the height of that one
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
    return call_game(job.c, routine::NEAREST_ZONE, place_of(job.buddy), wanted.mode, wanted.not_of, wanted.of);
}

void set_point_in_zone(const Job& job, u32 zone) {
    const NewPlace place(job.c);
    const u32 middle = place.address();
    position::x.set(middle, sensor::middle_x(zone));
    position::z.set(middle, sensor::middle_z(zone));
    position::y.set(middle, (s16)call_game(job.c, routine::GROUND_HEIGHT, middle));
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
    const u32 leader = team::number(call_game(job.c, routine::TEAM_IN_THE_LEAD));
    if (!take_zone(job, {sensor::ZONE_TO_TAKE, number_of_its_team(job), leader})) take_anothers_zone(job);
}

// Of the groups of units that come after the teams, each goes to the goal of one of those
void take_own_goal(const Job& job) {
    const u32 number = number_of_its_team(job);
    take_zone(job, {sensor::GOAL, ANY_TEAM, number < FIRST_GROUP ? number : number - FIRST_GROUP});
}

// ------------------------------------------------------------------ the goal
void take_place_by_routine(const Job& job, u32 routine) {
    const NewPlace place(job.c);
    call_game(job.c, routine, job.buddy, place.address());
    set_point(job.of_mind, place.address());
}

void take_middle_of_area(const Job& job) {
    const NewPlace place(job.c);
    const u32 area = call_game(job.c, routine::NEAREST_AREA, place_of(job.buddy));
    call_game(job.c, routine::AREA_MIDDLE, area, place.address());
    set_point(job.of_mind, place.address());
    walk_past(job.of_mind, 0);
}

void take_place_of_level(const Job& job) {
    const Places places = places_in(job.c, LEVEL_PLACES);
    if (!places.count) return;
    set_point(job.of_mind, places.at((u32)(s32)(s16)mem_read16(PLACE_IN_LIST)));
    walk_past(job.of_mind, 0);
}

// False when it did not go well
bool take_place(const Job& job) {
    set_point(job.of_mind, NO_POINT);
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
    case STOP_NEAR: take_place_by_routine(job, routine::NEAREST_STOP); return true;
    case STOP_NEXT: take_place_by_routine(job, routine::NEXT_STOP); return true;
    case STOP_FIRST: take_place_by_routine(job, routine::FIRST_STOP); return true;
    case NOWHERE: default: return true;
    }
}

bool there_is_a_place(const Job& job) {
    switch (job.order()) {
    case ANOTHERS_ZONE: return call_game(job.c, routine::ZONES_NOT_OF, sensor::ZONE_TO_TAKE, number_of_its_team(job)) != 0;
    case LISTED_AT_56: return places_in(job.c, PLACES_AT_56).count != 0;
    case LISTED_AT_60: return places_in(job.c, PLACES_AT_60).count != 0;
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
    if (job.order() == LEADERS_ZONE) return call_game(job.c, routine::TEAM_IN_THE_LEAD) != unit::team(job.buddy);
    if (there_is_a_place(job)) return true;
    set_point(job.of_mind, NO_POINT);
    return false;
}

} // namespace

const Goal& FIND_PLACE = FindPlace{ra(0x800C5E3Cu)};

} // namespace ai

// ------------------------------------------------------------------ still called by their addresses (recomp/ai.inc)
using namespace ai;

u32 ai_place_act(CPU* c) { return FIND_PLACE.act({c, c->r[4]}); }                  // GAME 800E01D4
u32 ai_place_is_possible(CPU* c) { return FIND_PLACE.is_possible({c, c->r[4]}); }  // GAME 800E0028
