// ai_find.cpp - the goals with which a mind picks whom or what its next orders are about (ai.h): a friend (sorts 75 to 84,
// 96, 97, 99, 121, 122 and 230), an enemy (42, 70, 85 to 98, 119, 120, 156, 228, 232 and 241), a vehicle (8), a thing (229 and
// 233), what it looks at (171), or its enemy once more, as something else (172, 173, 174 and 184).
//
// Each is over with its first bit, found or not: a link of the mind is 0 when there was nothing.
#include "ai.h"
#include "game/battle/buddies/species_types.h"

namespace ai {
namespace {

namespace routine {
// the game's routines these call: what each takes, and what it answers
constexpr u32 FIRST_UNIT = ra(0x800E38E8u);         // (): the first of the battle's units, 0 none
constexpr u32 NEXT_UNIT = ra(0x800E3D7Cu);          // a unit: the one after it; after the last the first again
constexpr u32 FIRST_OF_ITS_GROUP = ra(0x8007A74Cu); // a team: the unit it has to bring home or to guard, 0 none
constexpr u32 TEAM_IN_THE_LEAD = ra(0x800A6C58u);   // (): the team with the most points
constexpr u32 SPECIAL_CRATE = ra(0x800EA8A8u);      // (): the ball, or the black crate of a mission, 0 none
constexpr u32 SECTORS_AROUND = ra(0x8006C948u);     // sector, where to list them: how many, it and those next to it
constexpr u32 NEAREST_IN_SECTOR = ra(0x8006F38Cu);  // sector, a bit for each ThingKind, place, where to write how far: a thing
constexpr u32 NEAREST_SCENERY = ra(0x8006F454u);    // sector, flags of its type, place, -> how far, -> the thing: only a nearer one
constexpr u32 FIND_MARKED = ra(0x80093038u);        // place, mark, one that does not count, 1: the nearest scenery with it
constexpr u32 NEAREST_ITEM = ra(0x80072D5Cu);       // place, a bit for each sort of item: the nearest that lies there, 0 none
constexpr u32 NEAREST_VEHICLE = ra(0x800F27D0u);    // place, one that does not count: the nearest vehicle, 0 none
constexpr u32 NEAREST_OF_SPECIES = ra(0x800F28A8u); // place, a bit for each species, one that does not count, 1: with riders too
constexpr u32 SEEN_AT = ra(0x8006DBBCu);            // view, a bit for each ThingKind, place, 0: what is seen there, 0 nothing
constexpr u32 FIRST_AHEAD = ra(0x8005A480u);        // unit, how far, how near, to each side, kinds, one that does not count, 0
constexpr u32 ZONES_AT = ra(0x800EC824u);           // place, where to list them: in how many of the level's zones it lies
}

u32 its_team(const Job& job) { return unit::team(job.buddy); }
u32 its_place(const Job& job) { return place_of(job.buddy); }
u32 base_of(u32 of_team) { return pad::base_thing(team::pad(of_team)); }
bool is_a_buddy(CPU* c, u32 who) { return sort_of(c, who) == thing::UNIT; }

// Only a buddy's team has a base
bool has_a_base(const Job& job) { return is_a_buddy(job.c, job.buddy) && team::pad(its_team(job)) != 0; }

// ------------------------------------------------------------------ those a player steers
enum class Whose { ANYONES, OWN, OTHERS };

bool can_be_seen(const Job& job, u32 other) {
    if (type_of_unit(other).hidden_from(other, job.buddy, false)) return false;
    return (unit::state_flags(other) & unit::GONE) == 0;
}

// Goes round all the units of the battle that a player steers, for as long as visit(unit) says true. -> whether there was one
template <class Visit> bool each_player(CPU* c, Visit visit) {
    const u32 first = call_game(c, routine::FIRST_UNIT);
    bool any_player = false;
    u32 other = first;
    while (other) {
        if (unit::control(other) == unit::BY_PLAYER) {
            any_player = true;
            if (!visit(other)) return true;
        }
        other = call_game(c, routine::NEXT_UNIT, other);
        if (other == first) break;
    }
    return any_player;
}

// GAME 800DF1C4: the nearest one a player steers; of its own team the first. In a battle without players an enemy instead
u32 nearest_player(const Job& job, Whose whose) {
    const u32 own_team = its_team(job);
    u32 found = 0;
    u32 least = ~0u;
    const bool any_player = each_player(job.c, [&](u32 other) {
        if (!can_be_seen(job, other)) return true;
        const bool is_own = unit::team(other) == own_team;
        if (whose == Whose::OWN) {
            if (is_own) found = other;
            return !is_own;
        }
        const u32 distance = distance_squared(its_place(job), place_of(other));
        const bool counts = whose == Whose::ANYONES || !is_own;
        if (counts && distance < least) {
            found = other;
            least = distance;
        }
        return true;
    });
    if (any_player) return found;
    return nearest_of_teams(job.c, job.buddy, own_team + team::ENEMIES, own_team + team::ENEMY_LIST, thing::UNIT);
}

// ------------------------------------------------------------------ units
u32 nearest_of(const Job& job, u32 sort, u32 type = ANY_TYPE) { return nearest_of_all(job.c, job.buddy, sort, type); }

u32 nearest_member(const Job& job, u32 of_team) {
    return nearest_of_units(job.c, job.buddy, team::units.at(of_team, 0), team::members.at(of_team));
}

u32 nearest_ally(const Job& job) {
    const u32 own_team = its_team(job);
    return nearest_of_teams(job.c, job.buddy, team::allies.at(own_team, 0), own_team + team::ALLY_LIST, ANY_SORT);
}

u32 nearest_enemy(const Job& job, u32 sort = ANY_SORT) {
    const u32 own_team = its_team(job);
    return nearest_of_teams(job.c, job.buddy, own_team + team::ENEMIES, own_team + team::ENEMY_LIST, sort);
}

// Of the team that leads; when that is its own, of the others. By a fault of the game's nobody looks whether there is one:
// while no team has a point its members are looked for at address 0
u32 nearest_of_the_best(const Job& job) {
    const u32 leader = call_game(job.c, routine::TEAM_IN_THE_LEAD);
    return leader == its_team(job) ? nearest_enemy(job, thing::UNIT) : nearest_member(job, leader);
}

// What the team has to bring home or to guard, and who has that in its hands
u32 its_treasure(const Job& job) { return call_game(job.c, routine::FIRST_OF_ITS_GROUP, its_team(job)); }

u32 who_holds_its_treasure(const Job& job) {
    const u32 treasure = its_treasure(job);
    return treasure ? unit::held_by(treasure) : 0;
}

u32 who_carries_the_ball(const Job& job) {
    const u32 ball = call_game(job.c, routine::SPECIAL_CRATE);
    return ball ? crate::holder(ball) : 0;
}

// ------------------------------------------------------------------ a friend
enum FriendSort : u32 {
    NEAREST_UNIT = 75, NEAREST_ANIMAL = 77, NEAREST_GHOST = 78, NEAREST_MEMBER = 79, NEAREST_ALLY = 80, NEAREST_ENEMY = 82,
    ITS_OWN_BASE = 84, ANOTHERS_TREASURE = 96, ITS_TREASURE = 97, HOLDS_ITS_TREASURE = 99, A_PLAYER = 121, ITS_PLAYER = 122,
    CARRIES_THE_BALL = 230
};

void take_friend(const Job& job, u32 who) { watch(job.of_mind, mind::friend_unit, who); }

void take_friend_and_go_there(const Job& job, u32 who) {
    take_friend(job, who);
    walk_past(job.of_mind, who);
}

void take_enemy(const Job& job, u32 what) { watch(job.of_mind, mind::enemy, what); }

void take_enemy_and_go_there(const Job& job, u32 what) {
    take_enemy(job, what);
    walk_past(job.of_mind, what);
}

// GAME 800DF3D8
void find_friend(const Job& job) {
    switch (job.sort()) {
    case NEAREST_UNIT: return take_friend_and_go_there(job, nearest_of(job, thing::UNIT));
    case NEAREST_ANIMAL: return take_friend_and_go_there(job, nearest_of(job, thing::ANIMAL));
    case NEAREST_GHOST: return take_friend_and_go_there(job, nearest_of(job, thing::GHOST));
    case NEAREST_MEMBER: return take_friend_and_go_there(job, nearest_member(job, its_team(job)));
    case NEAREST_ALLY: return take_friend_and_go_there(job, nearest_ally(job));
    case NEAREST_ENEMY: return take_friend_and_go_there(job, nearest_enemy(job));
    case A_PLAYER: return take_friend_and_go_there(job, nearest_player(job, Whose::ANYONES));
    case ITS_PLAYER: return take_friend_and_go_there(job, nearest_player(job, Whose::OWN));
    case ITS_OWN_BASE: return take_enemy_and_go_there(job, base_of(its_team(job)));     // as an enemy, but it does not fire at it
    case ANOTHERS_TREASURE: return take_friend(job, nearest_treasured(job.c, its_team(job), its_place(job)));
    case ITS_TREASURE: return take_friend(job, its_treasure(job));
    case HOLDS_ITS_TREASURE: return take_friend(job, who_holds_its_treasure(job));
    case CARRIES_THE_BALL: return take_friend(job, who_carries_the_ball(job));
    default: return;
    }
}

// GAME 800DF694
bool can_find_friend(const Job& job) { return job.sort() != ITS_OWN_BASE || has_a_base(job); }

// ------------------------------------------------------------------ an enemy
enum EnemySort : u32 {
    MARKED_SCENERY = 42, OF_THE_BEST_TEAM = 70, ANY_PLAYER = 85, ANY_UNIT = 86, ANY_GHOST = 87, ANY_ANIMAL = 88, AN_ALLY = 89,
    A_MEMBER = 90, AN_ENEMY = 92, BASE_OF_ITS_ENEMY = 93, A_VEHICLE = 94, ITS_FRIEND = 95, WHO_HOLDS_ITS_TREASURE = 98,
    THE_BOSS = 119, ANOTHERS_PLAYER = 120, AN_ENEMY_TOO = 156, WHO_CARRIES_THE_BALL = 228, ITS_THING_248 = 232, ITS_VEHICLE = 241
};

// GAME 800DF0E4: scenery whose type has all these flags. The nearest in its own sector of the map, though one in the next may
// be nearer; only when there is none, the nearest of the sectors around.
u32 nearest_scenery(const Job& job, u32 flags) {
    const u32 WORDS = 2, LISTED = 10;
    const StackRoom room(job.c, 4 * (WORDS + LISTED));
    const u32 distance = room.address(), found = distance + 4, sectors = found + 4;
    const u32 its_sector = thing::sector(job.buddy);
    const auto look_in = [&](u32 the_sector) {
        call_game(job.c, routine::NEAREST_SCENERY, {the_sector, flags, its_place(job), distance, found});
    };
    mem_write32(distance, ~0u);
    mem_write32(found, 0);
    const u32 count = call_game(job.c, routine::SECTORS_AROUND, its_sector, sectors);
    look_in(its_sector);
    if (mem_read32(found)) return mem_read32(found);
    for (u32 i = count; i > 0; i--) look_in(word_at(sectors, i - 1));
    return mem_read32(found);
}

// GAME 800DF784. False when it can't be done, and it goes on trying
bool find_enemy(const Job& job) {
    switch (job.sort()) {
    case MARKED_SCENERY: take_enemy_and_go_there(job, nearest_scenery(job, order_row::time(goal::order_row(job.of_goal)))); break;
    case OF_THE_BEST_TEAM: take_enemy_and_go_there(job, nearest_of_the_best(job)); break;
    case ANY_PLAYER: take_enemy_and_go_there(job, nearest_player(job, Whose::ANYONES)); break;
    case ANOTHERS_PLAYER: take_enemy_and_go_there(job, nearest_player(job, Whose::OTHERS)); break;
    case ANY_UNIT: take_enemy_and_go_there(job, nearest_of(job, thing::UNIT)); break;
    case ANY_GHOST: take_enemy_and_go_there(job, nearest_of(job, thing::GHOST)); break;
    case ANY_ANIMAL: take_enemy_and_go_there(job, nearest_of(job, thing::ANIMAL)); break;
    case THE_BOSS: take_enemy_and_go_there(job, nearest_of(job, thing::ANIMAL, unit_type::BOSS)); break;
    case AN_ALLY: take_enemy_and_go_there(job, nearest_ally(job)); break;
    case A_MEMBER: take_enemy_and_go_there(job, nearest_member(job, its_team(job))); break;
    case AN_ENEMY: case AN_ENEMY_TOO: take_enemy_and_go_there(job, nearest_enemy(job)); break;
    case A_VEHICLE:
        take_enemy_and_go_there(job, call_game(job.c, routine::NEAREST_VEHICLE, its_place(job), unit::vehicle(job.buddy)));
        break;
    case ITS_FRIEND: take_enemy_and_go_there(job, mind::friend_unit(job.of_mind)); break;
    case ITS_THING_248: take_enemy_and_go_there(job, mind::thing_248(job.of_mind)); break;
    case ITS_VEHICLE: take_enemy_and_go_there(job, mind::vehicle(job.of_mind)); break;
    case BASE_OF_ITS_ENEMY:
        if (!job.enemy) return false;
        if (is_a_buddy(job.c, job.enemy)) take_enemy(job, base_of(unit::team(job.enemy)));
        break;
    case WHO_HOLDS_ITS_TREASURE: take_enemy(job, who_holds_its_treasure(job)); break;
    case WHO_CARRIES_THE_BALL: take_enemy(job, who_carries_the_ball(job)); break;
    default: break;
    }
    return true;
}

// GAME 800DFB74: whether its enemy's team has a base. By a fault of the game's this is never asked: 155 is the number of the
// order for that, and its sort is another, BASE_OF_ITS_ENEMY.
bool can_find_enemy(const Job& job) {
    const u32 NUMBER_NOT_SORT = 155;
    if (job.sort() != NUMBER_NOT_SORT) return true;
    return job.enemy && is_a_buddy(job.c, job.enemy) && base_of(unit::team(job.enemy)) != 0;
}

struct FindEnemy final : Goal {
    using Goal::Goal;
    bool is_possible(const Job& job) const override { return can_find_enemy(job); }
    bool act(const Job& job) const override { return find_enemy(job) && goal_finish_well(job.c, job.of_goal); }
};

// ------------------------------------------------------------------ what it looks at
// GAME 800E0DF4, for the orders a player gives with the pad: they are about what the player's Buddy aims at, or what the
// player looks at while standing still, or what is in front of the Buddy, or the Buddy itself.
constexpr u32 KINDS_IN_VIEW = kind_bit(KIND_UNIT) | kind_bit(KIND_CRATE) | kind_bit(KIND_VEHICLE) | kind_bit(KIND_SCENERY);

u32 what_is_ahead(const Job& job) {
    const u32 HOW_FAR = 7 * 512, HOW_NEAR = 0, TO_EACH_SIDE = 341, NOT_ITS_PAD = team::pad(its_team(job));
    const u32 found = call_game(job.c, routine::FIRST_AHEAD, {job.buddy, HOW_FAR, HOW_NEAR, TO_EACH_SIDE,
                                                                KINDS_IN_VIEW, NOT_ITS_PAD, 0u});
    return found ? found : job.buddy;
}

u32 what_it_looks_at(const Job& job) {
    const u32 buttons = unit::buttons_held(job.buddy), target = unit::target(job.buddy);
    if (target && buttons & unit::KEEP_FACING) return target;
    if (!(buttons & unit::LOOK_ABOUT)) return what_is_ahead(job);
    const u32 its_view = unit::view(job.buddy);
    const u32 seen = call_game(job.c, routine::SEEN_AT, its_view, KINDS_IN_VIEW, view::camera(its_view) + camera::FOCUS);
    if (!seen) set_point(job.of_mind, view::camera(its_view) + camera::FOCUS);
    return seen;
}

bool lies_in_a_zone(CPU* c, u32 place) {
    const u32 LIST_BYTES = 64;
    const StackRoom zones(c, LIST_BYTES);
    return call_game(c, routine::ZONES_AT, place, zones.address()) != 0;
}

// Scenery in a zone stands for the zone: the order is about the place, unless it is a base
bool stands_for_a_zone(CPU* c, u32 what) {
    if (kind_of(c, what) != KIND_SCENERY || scenery::flags(what) & scenery::BASE) return false;
    return lies_in_a_zone(c, place_of(what));
}

void find_what_it_looks_at(const Job& job) {
    u32 found = what_it_looks_at(job);
    if (found && stands_for_a_zone(job.c, found)) {
        set_point(job.of_mind, place_of(found));
        found = 0;
    }
    take_enemy(job, found);
}

// ------------------------------------------------------------------ a vehicle
enum VehicleOrder : u32 {
    CAR_OR_MOTORBIKE = 84, ITS_ENEMY = 181, ANY_BUT_TURRET = 613, TURRET = 614, ON_THE_GROUND = 617, ON_THE_GROUND_OR_TURRET = 618,
    NO_VEHICLE = 674
};

constexpr u32 species_bit(u32 species) { return 1u << species; }
constexpr u32 SPECIES_ON_THE_GROUND = species_bit(vehicle::TRACKS) | species_bit(vehicle::FOUR_WHEELS) |
                                      species_bit(vehicle::TWO_WHEELS) | species_bit(vehicle::WALKER) |
                                      species_bit(vehicle::HOVERCRAFT) | species_bit(vehicle::BOSS);
constexpr u32 SPECIES_THAT_FLY = species_bit(vehicle::PLANE) | species_bit(vehicle::SAUCER) | species_bit(vehicle::HELICOPTER) |
                                 species_bit(vehicle::HELICOPTER_TOO);

u32 nearest_vehicle(const Job& job, u32 species, bool with_riders_too = false) {
    const u32 ALL_COUNT = 0;
    return call_game(job.c, routine::NEAREST_OF_SPECIES, its_place(job), species, ALL_COUNT, with_riders_too);
}

// GAME 800E1040
void find_vehicle(const Job& job) {
    const auto take = [&](u32 found) { watch(job.of_mind, mind::vehicle, found); };
    switch (job.order()) {
    case ANY_BUT_TURRET: return take(nearest_vehicle(job, SPECIES_ON_THE_GROUND | SPECIES_THAT_FLY));
    case TURRET: return take(nearest_vehicle(job, species_bit(vehicle::TURRET)));
    case ON_THE_GROUND: return take(nearest_vehicle(job, SPECIES_ON_THE_GROUND));
    case ON_THE_GROUND_OR_TURRET: return take(nearest_vehicle(job, SPECIES_ON_THE_GROUND | species_bit(vehicle::TURRET)));
    case CAR_OR_MOTORBIKE:
        return take(nearest_vehicle(job, species_bit(vehicle::FOUR_WHEELS) | species_bit(vehicle::TWO_WHEELS), true));
    case ITS_ENEMY: return take(job.enemy);
    case NO_VEHICLE: return take(0);
    default: return;
    }
}

// ------------------------------------------------------------------ its enemy as something else
bool enemy_is(const Job& job, ThingKind kind) { return job.enemy && kind_of(job.c, job.enemy) == kind; }

// GAME 800E0FC8
bool can_find_vehicle(const Job& job) { return job.order() != ITS_ENEMY || enemy_is(job, KIND_VEHICLE); }

// GAME 800E0A54: anything that walks
bool enemy_can_be_a_friend(const Job& job) {
    if (!job.enemy) return false;
    const u32 sort = sort_of(job.c, job.enemy);
    return sort == thing::UNIT || sort == thing::GHOST || sort == thing::ANIMAL;
}

struct EnemyAsFriend final : Goal {
    using Goal::Goal;
    bool is_possible(const Job& job) const override { return enemy_can_be_a_friend(job); }
    bool act(const Job& job) const override {
        return over_at_once(job, [](const Job& at_work) { watch(at_work.of_mind, mind::friend_unit, at_work.enemy); });
    }
};

// Its enemy, when that is of the kind the link is for, becomes that one too
struct EnemyAs final : Goal {
    ThingKind kind;
    Field<u32> link;
    constexpr EnemyAs(u32 its_mark, ThingKind its_kind, Field<u32> its_link) : Goal(its_mark), kind(its_kind), link(its_link) {}
    bool is_possible(const Job& job) const override { return enemy_is(job, kind); }
    bool act(const Job& job) const override {
        return over_at_once(job, [this](const Job& at_work) { watch(at_work.of_mind, link, at_work.enemy); });
    }
};

// ------------------------------------------------------------------ two more things a mind may keep: thing_244 and thing_248
constexpr u32 ITEM_SPAWNERS = ra(0x800BC218u);      // how many places the level brings items at again and again
constexpr u32 FIND_AN_ITEM = 418;                   // the order; the other of this sort does nothing

// GAME 800E0600
bool can_find_item(const Job& job) { return job.order() != FIND_AN_ITEM || mem_read32(ITEM_SPAWNERS) != 0; }

// GAME 800E062C
void find_item(const Job& job) {
    const u32 PLAIN_ITEMS = 0x8;
    if (job.order() != FIND_AN_ITEM) return;
    watch(job.of_mind, mind::thing_244, call_game(job.c, routine::NEAREST_ITEM, its_place(job), PLAIN_ITEMS));
}

enum ThingOrder : u32 {
    NEAREST_MARKED = 86, NEAREST_MARKED_TOO = 87, OWN_BASE = 185, NEAREST_SCENERY_THERE = 422, ENEMYS_BASE = 423, ENEMY = 469, NOTHING = 555
};

// GAME 800DEFF8: the nearest scenery, first in its own sector of the map and only then in those around, as nearest_scenery
u32 nearest_scenery_of_any_type(const Job& job) {
    const u32 LISTED = 10, SCENERY = kind_bit(KIND_SCENERY);
    const StackRoom room(job.c, 4 * (1 + LISTED));
    const u32 distance = room.address(), sectors = distance + 4;
    const u32 its_sector = thing::sector(job.buddy);
    const u32 count = call_game(job.c, routine::SECTORS_AROUND, its_sector, sectors);
    u32 found = call_game(job.c, routine::NEAREST_IN_SECTOR, its_sector, SCENERY, its_place(job), distance);
    if (found) return found;
    u32 least = ~0u;
    for (u32 i = count; i > 0; i--) {
        const u32 there = call_game(job.c, routine::NEAREST_IN_SECTOR, word_at(sectors, i - 1), SCENERY, its_place(job), distance);
        if (mem_read32(distance) < least) {
            found = there;
            least = mem_read32(distance);
        }
    }
    return found;
}

constexpr u32 ONE_MARK = 0x20000, OTHER_MARK = 0x40000;   // flags of a type of scenery: what they stand for is not known
u32 nearest_marked(const Job& job, u32 mark) {
    const u32 ALL_COUNT = 0, NEAREST = 1;
    return call_game(job.c, routine::FIND_MARKED, its_place(job), mark, ALL_COUNT, NEAREST);
}

// GAME 800E06F0
bool can_find_thing(const Job& job) {
    switch (job.order()) {
    case OWN_BASE: return has_a_base(job);
    case ENEMYS_BASE: return job.enemy && is_a_buddy(job.c, job.enemy);
    default: return true;
    }
}

// GAME 800E0804
void find_thing(const Job& job) {
    const auto take = [&](u32 found) { watch(job.of_mind, mind::thing_248, found); };
    switch (job.order()) {
    case NEAREST_SCENERY_THERE: return take(nearest_scenery_of_any_type(job));
    case NEAREST_MARKED: return take(nearest_marked(job, ONE_MARK));
    case NEAREST_MARKED_TOO: return take(nearest_marked(job, OTHER_MARK));
    case ENEMYS_BASE: return take(base_of(unit::team(job.enemy)));
    case ENEMY: return take(job.enemy);
    case NOTHING: return take(0);
    case OWN_BASE: {
        const u32 its_base = base_of(its_team(job));
        take(its_base);
        return walk_past(job.of_mind, its_base);
    }
    default: return;
    }
}

} // namespace

const Goal& FIND_FRIEND = OneDeedWhenPossible<find_friend, can_find_friend>{ra(0x800C5EFCu)};
const Goal& FIND_ENEMY = FindEnemy{ra(0x800C5E9Cu)};
const Goal& FIND_ITEM = OneDeedWhenPossible<find_item, can_find_item>{ra(0x800C5DDCu)};
const Goal& FIND_THING = OneDeedWhenPossible<find_thing, can_find_thing>{ra(0x800C5D7Cu)};
const Goal& FIND_VEHICLE = OneDeedWhenPossible<find_vehicle, can_find_vehicle>{ra(0x800C5D1Cu)};
const Goal& FIND_WHAT_IT_LOOKS_AT = OneDeed<find_what_it_looks_at>{ra(0x800C5CBCu)};
const Goal& ENEMY_AS_FRIEND = EnemyAsFriend{ra(0x800C5C5Cu)};
const Goal& ENEMY_AS_ITEM = EnemyAs{ra(0x800C5BFCu), KIND_TOY, mind::item};
const Goal& ENEMY_AS_CRATE = EnemyAs{ra(0x800C5B9Cu), KIND_CRATE, mind::crate};
const Goal& ENEMY_AS_VEHICLE = EnemyAs{ra(0x800C5B3Cu), KIND_VEHICLE, mind::vehicle};

} // namespace ai

// ------------------------------------------------------------------ still called by their addresses (recomp/ai.inc)
using namespace ai;

u32 ai_find_friend_act(CPU* c) { return FIND_FRIEND.act({c, c->r[4]}); }                            // GAME 800DF3D8
u32 ai_find_friend_is_possible(CPU* c) { return FIND_FRIEND.is_possible({c, c->r[4]}); }            // GAME 800DF694
u32 ai_find_enemy_act(CPU* c) { return FIND_ENEMY.act({c, c->r[4]}); }                              // GAME 800DF784
u32 ai_find_enemy_is_possible(CPU* c) { return FIND_ENEMY.is_possible({c, c->r[4]}); }              // GAME 800DFB74
u32 ai_find_item_act(CPU* c) { return FIND_ITEM.act({c, c->r[4]}); }                                // GAME 800E062C
u32 ai_find_item_is_possible(CPU* c) { return FIND_ITEM.is_possible({c, c->r[4]}); }                // GAME 800E0600
u32 ai_find_thing_act(CPU* c) { return FIND_THING.act({c, c->r[4]}); }                              // GAME 800E0804
u32 ai_find_thing_is_possible(CPU* c) { return FIND_THING.is_possible({c, c->r[4]}); }              // GAME 800E06F0
u32 ai_find_what_it_looks_at_act(CPU* c) { return FIND_WHAT_IT_LOOKS_AT.act({c, c->r[4]}); }        // GAME 800E0DF4
u32 ai_find_vehicle_act(CPU* c) { return FIND_VEHICLE.act({c, c->r[4]}); }                          // GAME 800E1040
u32 ai_find_vehicle_is_possible(CPU* c) { return FIND_VEHICLE.is_possible({c, c->r[4]}); }          // GAME 800E0FC8
u32 ai_enemy_as_friend_act(CPU* c) { return ENEMY_AS_FRIEND.act({c, c->r[4]}); }                    // GAME 800E0A04
u32 ai_enemy_as_friend_is_possible(CPU* c) { return ENEMY_AS_FRIEND.is_possible({c, c->r[4]}); }    // GAME 800E0A54
u32 ai_enemy_as_item_act(CPU* c) { return ENEMY_AS_ITEM.act({c, c->r[4]}); }                        // GAME 800E0B18
u32 ai_enemy_as_item_is_possible(CPU* c) { return ENEMY_AS_ITEM.is_possible({c, c->r[4]}); }        // GAME 800E0B68
u32 ai_enemy_as_crate_act(CPU* c) { return ENEMY_AS_CRATE.act({c, c->r[4]}); }                      // GAME 800E0C0C
u32 ai_enemy_as_crate_is_possible(CPU* c) { return ENEMY_AS_CRATE.is_possible({c, c->r[4]}); }      // GAME 800E0C5C
u32 ai_enemy_as_vehicle_act(CPU* c) { return ENEMY_AS_VEHICLE.act({c, c->r[4]}); }                  // GAME 800E0D00
u32 ai_enemy_as_vehicle_is_possible(CPU* c) { return ENEMY_AS_VEHICLE.is_possible({c, c->r[4]}); }  // GAME 800E0D50
