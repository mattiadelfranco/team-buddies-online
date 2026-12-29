// ai_turn.cpp - the short goals of a Buddy that stays where it is (ai.h): it turns to someone or away (sorts 73, 74, 183,
// 226, 245 and 246), takes over what a friend has in mind (sort 7), and does what only some of them can (sort 237): a medic
// that pumps up its enemy, a ninja's blow, the ship of a mission.
#include "ai.h"
#include "game/battle/buddies/species_types.h"

namespace ai {
namespace {

namespace routine {
// the game's routines these call: what each takes, and what it answers
constexpr u32 FIND_MARKED = ra(0x80093038u);        // place, mark, one that does not count, 1: the nearest scenery with it; 0: the farthest
constexpr u32 BREAK_SCENERY = ra(0x80090820u);      // scenery
constexpr u32 SEND_INTO = ra(0x800931C8u);          // scenery, unit: the unit goes there
constexpr u32 FLY_TO_PLACE = ra(0x80101F7Cu);       // vehicle, place
constexpr u32 FLY_TO_THING = ra(0x801020FCu);       // vehicle, thing
}

constexpr u32 NO_SQUARE = ~0u;

// ------------------------------------------------------------------ it turns
// The sorts of goals, by what it turns to
enum Turn : u32 {
    TO_FRIEND = 73,
    FIRE_ONCE = 74,                                 // without turning
    TO_ENEMY = 183,                                 // and it aims at it
    TO_PAD_SQUARE = 226,                            // the one of its pad it has in mind
    FROM_FRIEND = 245,
    FROM_ENEMY = 246
};
constexpr bool AWAY = true;

// It turns by pushing the stick, but what moves it otherwise goes on
void keep_push(u32 buddy) { unit::effect_flags.set(buddy, unit::effect_flags(buddy) | unit::KEEP_PUSH); }

struct Turning final : Goal {
    using Goal::Goal;
    void begin(CPU* c, u32 made, u32 order, u32 of_mind) const override;
    bool is_possible(const Job& job) const override;
    bool is_done(const Job& job) const override;
    bool act(const Job& job) const override;
    bool is_stuck(const Job& job) const override;
    bool get_free(const Job& job) const override;
};

// GAME 800D7B04
void turn(const Job& job) {
    const u32 whose_friend = mind::friend_unit(job.of_mind);
    switch (job.sort()) {
    case TO_FRIEND: return walk_to(job.buddy, whose_friend);
    case FROM_FRIEND: return walk_to(job.buddy, whose_friend, AWAY);
    case TO_ENEMY:
        walk_to(job.buddy, job.enemy);
        keep_push(job.buddy);
        return take_target(job.c, job.buddy, job.enemy);
    case FROM_ENEMY:
        walk_to(job.buddy, job.enemy, AWAY);
        return keep_push(job.buddy);
    case TO_PAD_SQUARE:
        walk_to_pad_square(job.c, job.of_goal, job.buddy);
        return keep_push(job.buddy);
    case FIRE_ONCE:
        press(job.buddy, unit::FIRE_BUTTON);
        goal_finish_well(job.c, job.of_goal);
    }
}

bool Turning::act(const Job& job) const { return always_done(job, turn); }

// GAME 800D7CC4: whether it has turned there. Any of the two squares it has in mind will do: where it goes, and where
// its crate is to go from there.
bool Turning::is_done(const Job& job) const {
    const u32 whose_friend = mind::friend_unit(job.of_mind);
    const u32 square = mind::pad_square(job.of_mind);
    switch (job.sort()) {
    case TO_FRIEND: return faces_thing(job.buddy, whose_friend);
    case FROM_FRIEND: return faces_thing(job.buddy, whose_friend, AWAY);
    case TO_ENEMY:
        take_target(job.c, job.buddy, job.enemy);
        return faces_thing(job.buddy, job.enemy);
    case FROM_ENEMY: return faces_thing(job.buddy, job.enemy, AWAY);
    case TO_PAD_SQUARE:
        return square == NO_SQUARE || stands_at_square(job.c, job.buddy, square) ||
               stands_at_square(job.c, job.buddy, mind::pad_place(job.of_mind));
    default: return false;
    }
}

// GAME 800D7E1C: whether there is what it is to turn to
bool Turning::is_possible(const Job& job) const {
    switch (job.sort()) {
    case TO_FRIEND: case FROM_FRIEND: return mind::friend_unit(job.of_mind) != 0;
    case TO_ENEMY: case FROM_ENEMY: return job.enemy != 0;
    case TO_PAD_SQUARE: return mind::pad_square(job.of_mind) != NO_SQUARE;
    default: return true;
    }
}

// GAME 800D7EC0: in front of its pad it counts as stuck from the first thought, so that it soon steps back
bool Turning::is_stuck(const Job& job) const {
    const bool at_pad = job.sort() == TO_PAD_SQUARE;
    mind::stuck.set(job.of_mind, at_pad ? mind::stuck(job.of_mind) + 1 : 0);
    return at_pad;
}

// GAME 800D7F20: a step back, along z, looking where it looks
bool Turning::get_free(const Job& job) const {
    if (job.sort() != TO_PAD_SQUARE) return true;
    press(job.buddy, unit::KEEP_FACING);
    unit::walk_x.set(job.buddy, 0);
    unit::walk_z.set(job.buddy, -FULL);
    return true;
}

// ------------------------------------------------------------------ it takes over what a friend has in mind
enum TakenOver : u32 {
    ITS_ENEMY = 157, ITS_CRATE = 159, ITS_ITEM = 161, ITS_VEHICLE = 178,
    ITS_THING_248 = 567,
    WHERE_IT_GOES = 616
};

// GAME 800D802C
void take_over(const Job& job) {
    const u32 whose_friend = mind::friend_unit(job.of_mind);
    const u32 its_mind = whose_friend + unit::MIND;
    switch (job.order()) {
    case ITS_ENEMY: return watch(job.of_mind, mind::enemy, mind::enemy(its_mind));
    case ITS_CRATE: return watch_crate(job.of_mind, mind::crate(its_mind));
    case ITS_ITEM: return watch_item(job.of_mind, mind::item(its_mind));
    case ITS_VEHICLE: return watch(job.of_mind, mind::vehicle, mind::vehicle(its_mind));
    case ITS_THING_248: return watch(job.of_mind, mind::thing_248, mind::thing_248(its_mind));
    case WHERE_IT_GOES: return set_point(job.of_mind, whose_friend + unit::BOUND_FOR);
    }
}

// ------------------------------------------------------------------ what only some of them can
enum Skill : u32 {
    OWN_WAY_TO_FIGHT = 268,                         // that of its type, made of the next ones
    PUMP_UP = 451,
    STRIKE = 452,
    CATCH = 653, LET_GO = 654,
    HIDE_ELSEWHERE = 662,
    FLY_TO_POINT = 664, FLY_TO_ENEMY = 665
};
// Orders for the smaller goals these make
constexpr u32 GO_UP_TO_ENEMY = 655, LOOK_FOR_ENEMY = 171;

constexpr u32 PUMP_BUTTON = 0x2000;                 // one of unit::ACT_BUTTONS

// How long it may take, 0: as long as any goal
s16 time_for(u32 order) {
    switch (order) {
    case LET_GO: case CATCH: return 25;
    case PUMP_UP: return 125;
    case FLY_TO_POINT: case FLY_TO_ENEMY: return 250;
    default: return 0;
    }
}

// The goal made last is carried out first: a medic goes up to its enemy, catches it, pumps it up and lets it go
constexpr u32 MEDICS_WAY[] = {LET_GO, PUMP_UP, CATCH, GO_UP_TO_ENEMY, LOOK_FOR_ENEMY};
void fight_its_own_way(const Job& job) {
    enum Type : u32 { MEDIC = 3, NINJA = 33, OTHER_NINJA = 37, MEDIC_PLACED = 41 };
    switch (unit_type::number(unit::type(job.buddy))) {
    case NINJA: case OTHER_NINJA:
        goal_make(job.c, job.of_goal, STRIKE);
        break;
    case MEDIC: case MEDIC_PLACED:
        for (const u32 part : MEDICS_WAY) goal_make(job.c, job.of_goal, part);
    }
}

struct UseSkill final : Goal {
    using Goal::Goal;
    void begin(CPU* c, u32 made, u32 order, u32 of_mind) const override;
    bool is_possible(const Job& job) const override;
    bool is_done(const Job& job) const override;
    bool begin_to_act(const Job& job) const override;
    bool act(const Job& job) const override;
};

// GAME 800D8220
bool UseSkill::begin_to_act(const Job& job) const {
    if (job.order() == OWN_WAY_TO_FIGHT) fight_its_own_way(job);
    else goal_started(job.of_goal);
    return true;
}

// Asked about no one in particular: whether nobody sees it
bool is_hidden(const Job& job) {
    const u32 ANYONE = 0;
    return type_of_unit(job.buddy).hidden_from(job.buddy, ANYONE, false);
}

// One that hides in the scenery of a mission goes over to the piece of it farthest away; the last one breaks. The game
// does it here, where it only asks whether that can be, and the order itself does nothing more.
bool hides_elsewhere(const Job& job) {
    const u32 HIDING_PLACE = 0x2000;                // a flag of that scenery
    const u32 ALL_COUNT = 0, FARTHEST = 0;
    const u32 found = call_game(job.c, routine::FIND_MARKED, job.buddy + unit::POSITION, HIDING_PLACE, ALL_COUNT, FARTHEST);
    const u32 standing = scenery_left(job.c, HIDING_PLACE);
    if (!found) return false;
    if (is_hidden(job)) {
        const bool is_last = standing < 2;
        if (is_last) call_game(job.c, routine::BREAK_SCENERY, found);
        else call_game(job.c, routine::SEND_INTO, found, job.buddy);
    }
    return is_hidden(job);
}

// GAME 800D8314
bool UseSkill::is_possible(const Job& job) const {
    switch (job.order()) {
    case OWN_WAY_TO_FIGHT: case STRIKE: case FLY_TO_POINT: return true;
    case PUMP_UP: case LET_GO: return unit::grabbed(job.buddy) != 0;
    case CATCH: case FLY_TO_ENEMY: return job.enemy != 0;
    case HIDE_ELSEWHERE: return hides_elsewhere(job);
    default: return false;
    }
}

// Its ship has arrived, or it has none any more
bool has_flown(u32 its_vehicle) {
    if (!its_vehicle) return true;
    if (vehicle::trip(its_vehicle) != vehicle::TRIP_OVER) return false;
    vehicle::trip.set(its_vehicle, 0);
    return true;
}

// GAME 800D8504. The game does not look whether the pumped up unit is still in its hands: is_possible comes first.
bool UseSkill::is_done(const Job& job) const {
    const u16 PUMPED_UP = 3896;
    switch (job.order()) {
    case LET_GO: return unit::grabbed(job.buddy) == 0;
    case PUMP_UP: return unit::swollen(unit::grabbed(job.buddy)) >= PUMPED_UP;
    case CATCH: return unit::grabbed(job.buddy) != 0;
    case HIDE_ELSEWHERE: return true;
    case FLY_TO_POINT: case FLY_TO_ENEMY: return has_flown(unit::vehicle(job.buddy));
    default: return false;
    }
}

// GAME 800D8678: false for an order that is none of these
bool UseSkill::act(const Job& job) const {
    const bool every_other_thought = goal::time(job.of_goal) & 1;
    switch (job.order()) {
    case LET_GO: case STRIKE:
        press(job.buddy, unit::FIRE_BUTTON);
        return true;
    case PUMP_UP:
        if (every_other_thought) press(job.buddy, PUMP_BUTTON);
        return true;
    case CATCH:
        walk_to(job.buddy, job.enemy);
        press(job.buddy, unit::FIRE_BUTTON);
        take_target(job.c, job.buddy, job.enemy);
        return true;
    case FLY_TO_POINT:
        call_game(job.c, routine::FLY_TO_PLACE, unit::vehicle(job.buddy), job.of_mind + mind::POINT);
        return true;
    case FLY_TO_ENEMY:
        call_game(job.c, routine::FLY_TO_THING, unit::vehicle(job.buddy), job.enemy);
        return true;
    case HIDE_ELSEWHERE: return true;
    default: return false;
    }
}

// GAME 800D7AC4
void Turning::begin(CPU*, u32 made, u32 order, u32 of_mind) const {
    const u32 TIME_AT_PAD = 15;
    goal_begin(made, order, of_mind);
    if (order_row::sort(goal::order_row(made)) == TO_PAD_SQUARE) goal::time.set(made, TIME_AT_PAD);
}

// GAME 800D8198
void UseSkill::begin(CPU*, u32 made, u32 order, u32 of_mind) const { goal_begin_with_time(made, order, of_mind, time_for); }

} // namespace

const Goal& TURN = Turning{ra(0x800C511Cu)};
const Goal& TAKE_OVER = OneDeedWhenPossible<take_over, has_friend>{ra(0x800C50BCu)};
const Goal& USE_SKILL = UseSkill{ra(0x800C517Cu)};

// GAME 800D7FDC: `about` is a friend
void take_over_begin(u32 made, u32 order, u32 of_mind, u32 about) {
    goal_begin(made, order, of_mind);
    watch(of_mind, mind::friend_unit, about);
}

} // namespace ai

// ------------------------------------------------------------------ still called by their addresses (recomp/ai.inc)
using namespace ai;

void ai_turn_begin(CPU* c) { TURN.begin(c, c->r[4], c->r[5], c->r[6]); }                  // GAME 800D7AC4
u32 ai_turn_act(CPU* c) { return TURN.act({c, c->r[4]}); }                                // GAME 800D7B04
u32 ai_turn_get_free(CPU* c) { return TURN.get_free({c, c->r[4]}); }                      // GAME 800D7F20
u32 ai_turn_is_done(CPU* c) { return TURN.is_done({c, c->r[4]}); }                        // GAME 800D7CC4
u32 ai_turn_is_possible(CPU* c) { return TURN.is_possible({c, c->r[4]}); }                // GAME 800D7E1C
u32 ai_turn_is_stuck(CPU* c) { return TURN.is_stuck({c, c->r[4]}); }                      // GAME 800D7EC0
void ai_take_over_begin(CPU* c) { take_over_begin(c->r[4], c->r[5], c->r[6], c->r[7]); }  // GAME 800D7FDC
u32 ai_take_over_act(CPU* c) { return TAKE_OVER.act({c, c->r[4]}); }                      // GAME 800D802C
u32 ai_take_over_is_possible(CPU* c) { return TAKE_OVER.is_possible({c, c->r[4]}); }      // GAME 800D8018 and 800DEA60
void ai_skill_begin(CPU* c) { USE_SKILL.begin(c, c->r[4], c->r[5], c->r[6]); }            // GAME 800D8198
u32 ai_skill_begin_to_act(CPU* c) { return USE_SKILL.begin_to_act({c, c->r[4]}); }        // GAME 800D8220
u32 ai_skill_act(CPU* c) { return USE_SKILL.act({c, c->r[4]}); }                          // GAME 800D8678
u32 ai_skill_is_done(CPU* c) { return USE_SKILL.is_done({c, c->r[4]}); }                  // GAME 800D8504
u32 ai_skill_is_possible(CPU* c) { return USE_SKILL.is_possible({c, c->r[4]}); }          // GAME 800D8314
