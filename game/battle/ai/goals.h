// goals.h - what a goal does in the way of its type (ai.h has what a goal is, behaviours.h how the types work).
#pragma once
#include "game/battle/memory/behaviours.h"
#include "game/battle/memory/game_records.h"

namespace ai {

// The goal at work, with whom it is about
struct Job {
    CPU* c;
    u32 of_goal;
    u32 of_mind = goal::mind(of_goal);
    u32 buddy = mind::unit(of_mind);
    u32 enemy = mind::enemy(of_mind);
    u32 order() const { return order_row::number(goal::order_row(of_goal)); }
    u32 sort() const { return order_row::sort(goal::order_row(of_goal)); }
};

// Where a goal is in its memory. The types that share a part with others keep a pointer to that part first: the goal
// comes 4 bytes in, and with two such steps the first points to the second, which is behind the goal.
enum class Layout { AT_START, BEHIND_A_POINTER, BEHIND_TWO_POINTERS };

// A plain goal, one that only gathers smaller ones or lets some time go by. The other types are made from it.
struct Goal : Behaviour {
    Layout layout;
    explicit constexpr Goal(u32 its_mark, Layout its_layout = Layout::AT_START) : Behaviour(its_mark), layout(its_layout) {}

    virtual void begin(CPU* c, u32 made, u32 order, u32 of_mind) const;     // tells it its order and whose it is
    virtual bool is_possible(const Job&) const { return true; }             // asked before every bit of it
    virtual bool is_done(const Job&) const { return false; }
    virtual bool begin_to_act(const Job& job) const;                        // before the first bit; false: it can't be done
    virtual bool act(const Job&) const { return true; }                     // a bit of it; false: it can't be done
    virtual bool is_stuck(const Job&) const { return false; }
    virtual bool get_free(const Job& job) const;                            // tries to, when it is stuck; false: it gives up
    virtual bool finish(const Job& job, bool well) const;                   // it is over: done or not
};
const Goal& type_of(u32 one);

// For the orders that are over with one deed: does it, and ends the goal
template <class Deed> bool over_at_once(const Job& job, Deed deed) {
    deed(job);
    return type_of(job.of_goal).finish(job, true);
}

template <auto DEED> struct OneDeed : Goal {
    using Goal::Goal;
    bool act(const Job& job) const override { return over_at_once(job, DEED); }
};
template <auto DEED, bool (*IS_POSSIBLE)(const Job&)> struct OneDeedWhenPossible : OneDeed<DEED> {
    using OneDeed<DEED>::OneDeed;
    bool is_possible(const Job& job) const override { return IS_POSSIBLE(job); }
};

// ------------------------------------------------------------------ the types
extern const Goal& PLAIN;                   // ai_goals.cpp
extern const Goal& ROOT;                    // the one all others of a mind hang from
extern const Goal& NOTE_THE_TIME;
extern const Goal& NO_GOAL;                 // what a goal is once it is no more

extern const Goal& CHOOSE_WHAT_TO_BUILD;    // ai_build.cpp
extern const Goal& CHOOSE_CRATE;
extern const Goal& CARRY;                   // ai_carry.cpp
extern const Goal& FIGHT;                   // ai_fight.cpp
extern const Goal& LAY_MINE;                // ai_mines.cpp

extern const Goal& FIND_FRIEND;             // ai_find.cpp
extern const Goal& FIND_ENEMY;
extern const Goal& FIND_ITEM;
extern const Goal& FIND_THING;
extern const Goal& FIND_VEHICLE;
extern const Goal& FIND_WHAT_IT_LOOKS_AT;
extern const Goal& ENEMY_AS_FRIEND;
extern const Goal& ENEMY_AS_ITEM;
extern const Goal& ENEMY_AS_CRATE;
extern const Goal& ENEMY_AS_VEHICLE;
extern const Goal& FIND_PLACE;              // ai_place.cpp

extern const Goal& GO;                      // ai_go.cpp: somewhere, by smaller goals
extern const Goal& GO_TO_PLACE;             // to the place put on its mind's path as it was made: the same for the next ones
extern const Goal& WALK;                    // ai_step.cpp: straight on
extern const Goal& WALK_TO_PLACE;
extern const Goal& DRIVE;                   // ai_vehicle.cpp
extern const Goal& DRIVE_TO_PLACE;
extern const Goal& TURN_VEHICLE;
extern const Goal& FLY;
extern const Goal& FLY_TO_PLACE;
extern const Goal& FLY_A_PLANE;             // ai_plane.cpp

extern const Goal& TURN;                    // ai_turn.cpp
extern const Goal& TAKE_OVER;
extern const Goal& USE_SKILL;

extern const Goal& PLAY_A_MOVE;             // ai_pose.cpp
extern const Goal& CHANGE_GAIT;
extern const Goal& CHANGE_FLAGS;
extern const Goal& SHOW_MARK;

extern const Goal& CHANGE_STATE;            // ai_team_orders.cpp
extern const Goal& SAY_SOMETHING;
extern const Goal& SHOW_SIGN;
extern const Goal& SHOW_LOOK;
extern const Goal& KEEP_ATTITUDE;
extern const Goal& DROP_ATTITUDE;
extern const Goal& GO_WITH_FREE_MEMBER;
extern const Goal& ORDER_FRIEND;
extern const Goal& ORDER_TEAM;
extern const Goal& FRIEND_TAKES_OVER;
extern const Goal& OTHERS_TAKE_ENEMY;
extern const Goal& OTHERS_TAKE_CRATE;
extern const Goal& OTHERS_TAKE_ITEM;
extern const Goal& OTHERS_TAKE_163;
extern const Goal& OTHERS_TAKE_THING_248;

} // namespace ai
