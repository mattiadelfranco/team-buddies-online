// ai_goals.cpp - a goal's life: its memory, its place in the tree, its start, each step of it and its end (ai.h).
//
// There are some fifty types of goals (goals.h). What a type has no need to do in its own way is here.
#include "game/battle/memory/battle_storage.h"
#include "ai.h"

namespace ai {
namespace {

// The memory for all the goals of a battle, as so many places of the same size, and the list of those in use
constexpr u32 PLACES_IN_USE = ra(0x8010E67Cu);
constexpr u32 PLACE_BYTES = ra(0x80119AE8u);
constexpr u32 PLACES = ra(0x80119AECu);             // -> the first
constexpr u32 PLACE_AT_HAND = ra(0x80119AE4u);      // u16: the place taken or looked up last
constexpr Field<u32> LIST_TABLES[] = {Field<u32>{12}, Field<u32>{16}, Field<u32>{20}};   // what lay_out_list lays out

constexpr u32 ORDERS = ra(0x80119ADCu);             // -> the rows of the ACTION table

// GAME 800CEDC0: the program begins, and the list has no tables yet
void clear_list() {
    for (const Field<u32> table : LIST_TABLES) table.set(PLACES_IN_USE, 0);
}

} // namespace

// ------------------------------------------------------------------ the memory for goals
// GAME 800CEC94. mind_places: 960, more with the extended limits (battle_lists.cpp).
bool goals_make_list() {
    lists::lay_out_list(PLACES_IN_USE, mind_places());
    return true;
}

// GAME 800CECBC: a battle begins. Every place is as large as the largest sort of goal.
bool goals_take_memory() {
    mem_write32(PLACE_BYTES, goal::SIZE);
    const u32 memory = battle_storage::take(mind_bytes(goal::SIZE));
    mem_write32(PLACES, memory);
    return true;
}

// GAME 800CEEB4, and GAME 800D1DA4 and 800D1EA4, the same for two sorts: a goal is no more
void goal_destroy(u32 gone, bool free_memory) {
    mem_write16(PLACE_AT_HAND, goal::place(gone));
    goal::routines.set(gone, NO_GOAL.mark);
    goal::older.set(gone, goal::LET_GO);
    goal::newer.set(gone, goal::LET_GO);
    goal::child.set(gone, goal::LET_GO);
    goal::parent.set(gone, goal::LET_GO);
    if (free_memory) lists::give_back(PLACES_IN_USE, mem_read16(PLACE_AT_HAND));
}

namespace {

// ------------------------------------------------------------------ the tree
bool waits_to_start(u32 one) { return (goal::flags(one) & goal::TO_START) && !(goal::flags(one) & goal::DONE); }

// ENG 800545E8: the goal that made this one
u32 parent_of(u32 one) {
    while (goal::newer(one)) one = goal::newer(one);
    return goal::parent(one);
}

// GAME 800D04AC: makes the smaller goals an order is made of, the last first, so that the first is on top
bool make_parts(CPU* c, u32 whole) {
    const u32 row = goal::order_row(whole);
    if (!row) return false;
    for (s32 i = (s32)order_row::part_count(row) - 1; i >= 0; i--) goal_make(c, whole, half_at(order_row::parts(row), (u32)i));
    return true;
}

void mark_done(u32 one) { goal::flags.set(one, goal::flags(one) | goal::DONE); }

// ------------------------------------------------------------------ what a mind calls
// It can't be carried out: false, the answer to give
bool give_up(u32 of_mind) {
    release_pad(of_mind);
    return false;
}

} // namespace

// GAME 800D0260: the goal is to be started; false when it can't be. It may turn out to be done already.
bool goal_start(CPU* c, u32 one) {
    const Goal& type = type_of(one);
    if (!type.is_possible({c, one})) return give_up(goal::mind(one));
    if (type.is_done({c, one})) {
        release_pad(goal::mind(one));
        return type.finish({c, one}, true);
    }
    if (goal::flags(one) & goal::ACTS) return type.begin_to_act({c, one});
    return make_parts(c, one);
}

// GAME 800D034C: one thought's worth of a goal that acts; false when it is given up: it is no longer possible, it has taken
// too long, or its unit has pushed against something for a while and can't get free
bool goal_step(CPU* c, u32 one) {
    const s32 STUCK_AFTER = 5; // thoughts
    const u32 of_mind = goal::mind(one);
    release_pad(of_mind);
    goal::time.set(one, (s16)(goal::time(one) - 1));
    const Goal& type = type_of(one);
    if (!type.is_possible({c, one})) return give_up(goal::mind(one));
    if (type.is_done({c, one})) {
        release_pad(goal::mind(one));
        return type.finish({c, one}, true);
    }
    if (goal::time(one) < 0) return give_up(goal::mind(one));
    if (type.is_stuck({c, one}) && (s32)mind::stuck(goal::mind(one)) >= STUCK_AFTER) {
        if (type.get_free({c, one})) return true;
        return give_up(goal::mind(one));
    }
    return type.act({c, one});
}

// GAME 800D12D0: a goal is over, `well` or not, and what hangs together with it may be over too. The last of its
// brothers takes the parent along. With older ones still waiting, the parent is asked whether that was enough for it;
// then the rest is not needed any more.
bool goal_finish(CPU* c, u32 one, bool well) {
    const u32 flags = goal::flags(one);
    goal::flags.set(one, well ? flags | goal::DONE : flags & ~goal::DONE);
    const u32 parent = parent_of(one);
    const u32 waiting = goal::older(one);
    if (!parent) return true;
    if (!waiting) return goal_over(c, parent, well);
    if (goal::flags(parent) & goal::DONE) {
        goal_finish_well(c, waiting);
        return true;
    }
    if (!type_of(parent).is_possible({c, parent})) return false;
    if (type_of(parent).is_done({c, parent})) {
        mark_done(parent);
        goal_over(c, waiting, well);
        goal_over(c, parent, well);
    }
    return true;
}

// ------------------------------------------------------------------ getting free
// How high the top of a body is; up is negative. 0 for a body that has none.
s16 top_of(u32 its_body) {
    const s16 middle = body::y(its_body);
    switch (body::shape(its_body)) {
    case body::BALL: return (s16)(middle - body::radius(its_body));
    case body::PILLAR: return (s16)(middle - body::pillar_height(its_body) / 2);
    case body::BOX: return (s16)(middle - body::box_height(its_body) / 2);
    default: return 0;
    }
}

namespace {

bool too_tall_to_hop(u32 obstacle, u32 buddy) {
    const s32 HIGHEST_HOP = 768;
    return top_of(obstacle + thing::BODY) - unit::y(buddy) < -HIGHEST_HOP;
}

} // namespace

// GAME 800D0528: its unit has pushed against something for so many thoughts; false when nothing helped. On a slope it waits
// a moment. Against a thing it first hops, unless that is too tall, then it tries to one side and to
// the other. The steps to a side are the game's own fault: the steps ahead that follow them undo them, except where the
// unit looks exactly along one of the map's two directions.
//
// The last two numbers are the port's (ai_detour.cpp): the game counted up to 66, where the count never got, and began
// it again at a tall thing that had no box, so there it pushed for ever.
bool goal_get_free(CPU* c, u32 one) {
    const u32 ON_A_SLOPE_FROM = 4, HOPS_FROM = 5, ASIDE_FROM = 30, OTHER_SIDE_FROM = 42, GIVES_UP_AT = 54;
    const u32 WAIT_A_MOMENT = 595; // an order
    const u32 of_mind = goal::mind(one);
    const u32 buddy = mind::unit(of_mind);
    const u32 stuck = mind::stuck(of_mind);
    if (stuck < HOPS_FROM) {
        const bool slides = (unit::state_flags(buddy) & unit::SLIDING) != 0;
        if (slides && stuck >= ON_A_SLOPE_FROM) goal_make(c, one, WAIT_A_MOMENT);
        return true;
    }
    release_pad(of_mind);
    if (stuck < ASIDE_FROM) {
        const u32 obstacle = unit::touched(buddy);
        if (obstacle && too_tall_to_hop(obstacle, buddy)) {
            mind::stuck.set(of_mind, ASIDE_FROM);
            return true;
        }
        walk_ahead(buddy);
        unit::buttons_held.set(buddy, unit::buttons_held(buddy) | unit::JUMP_BUTTON);
        return true;
    }
    if (stuck >= GIVES_UP_AT) return ai_gave_up(buddy);
    walk_aside(buddy, stuck < OTHER_SIDE_FROM ? -1 : 1);
    walk_ahead(buddy);
    return true;
}

namespace {

// GAME 800CEF1C
u32 construct_and_begin(u32 made, u32 order, u32 of_mind) {
    goal_construct(made);
    goal_begin(made, order, of_mind);
    return made;
}

} // namespace

// GAME 800CED34
u32 goal_take_memory() {
    const u32 place = lists::take(PLACES_IN_USE);
    mem_write16(PLACE_AT_HAND, (u16)place);
    return mem_read32(PLACES) + mem_read32(PLACE_BYTES) * place;
}

// GAME 800CEE74 (with ENG 80054444): a goal in the memory just taken; it hangs from nothing
u32 goal_construct(u32 made) {
    goal::older.set(made, 0);
    goal::newer.set(made, 0);
    goal::child.set(made, 0);
    goal::parent.set(made, 0);
    goal::routines.set(made, PLAIN.mark);
    goal::place.set(made, mem_read16(PLACE_AT_HAND));
    return made;
}

// GAME 800CEE08
void goal_begin(u32 made, u32 order, u32 of_mind) {
    const s16 USUAL_TIME = 6;
    const u32 row = mem_read32(ORDERS) + order_row::SIZE * order;
    const bool acts = !row || order_row::part_count(row) == 0;
    goal::time.set(made, USUAL_TIME);
    goal::order_row.set(made, row);
    goal::mind.set(made, of_mind);
    goal::order.set(made, (u16)order);
    goal::flags.set(made, acts ? goal::TO_START | goal::ACTS : goal::TO_START);
    goal::place.set(made, mem_read16(PLACE_AT_HAND));
}

void goal_begin_with_time(u32 made, u32 order, u32 of_mind, s16 (*time_for)(u32 order)) {
    goal_begin(made, order, of_mind);
    const s16 time = time_for(order_row::number(goal::order_row(made)));
    if (time) goal::time.set(made, time);
}

// Beside `waiting`, as the newest. By a fault of the game's the parent keeps `waiting` for its newest child: who goes down the
// tree from there never comes to the new one, so it is not carried out, nor is its memory given back with the others'.
void goal_put_before(u32 waiting, u32 made) {
    const u32 newer = goal::newer(waiting);
    goal::parent.set(made, goal::parent(waiting));
    goal::older.set(made, waiting);
    goal::newer.set(made, newer);
    if (newer) goal::older.set(newer, made);
    goal::newer.set(waiting, made);
    goal::parent.set(waiting, 0);
}

// Puts a goal on top of those another has made
void goal_put_under(u32 parent, u32 made) {
    const u32 before = goal::child(parent);
    if (before) {
        goal::parent.set(before, 0);
        goal::newer.set(before, made);
    }
    goal::parent.set(made, parent);
    goal::older.set(made, before);
    goal::child.set(parent, made);
}

// GAME 800D06EC: down through the newest first; a goal that has made others is started through them
u32 goal_to_start(u32 from) {
    if (waits_to_start(from)) {
        const u32 child = goal::child(from);
        if (!child) return from;
        const u32 found = goal_to_start(child);
        if (found) return found;
    }
    const u32 older = goal::older(from);
    return older ? goal_to_start(older) : 0;
}

// GAME 800D0774: a goal that began to act is no longer to be started, and not done yet. Those older than one that still
// waits have not begun.
u32 goal_acting(u32 from) {
    const u32 flags = goal::flags(from);
    if (!(flags & (goal::TO_START | goal::DONE))) return from;
    const u32 child = goal::child(from);
    if (child) {
        const u32 found = goal_acting(child);
        if (found) return found;
    }
    if (waits_to_start(from)) return 0;
    const u32 older = goal::older(from);
    return older ? goal_acting(older) : 0;
}

// ENG 8005460C
s32 goals_depth(u32 from) {
    const u32 older = goal::older(from);
    const u32 child = goal::child(from);
    const s32 beside = older ? goals_depth(older) : 0;
    const s32 below = child ? goals_depth(child) + 1 : 0;
    return beside > below ? beside : below;
}

// ENG 800544B0: destroys all below a goal, each after those that hang from it and those older than it
void goals_let_go(u32 below) {
    u32 one = goal::child(below);
    if (!one) return;
    while (one != below) {
        while (goal::child(one) || goal::older(one)) one = goal::child(one) ? goal::child(one) : goal::older(one);
        u32 next = goal::newer(one);
        if (next) {
            goal::older.set(next, 0);
        } else {
            next = goal::parent(one);
            goal::child.set(next, 0);
        }
        goal_destroy(one, true);
        one = next;
    }
}

// ------------------------------------------------------------------ the types with nothing else to them
void Goal::begin(CPU*, u32 made, u32 order, u32 of_mind) const { goal_begin(made, order, of_mind); }

// GAME 800CEF90: from now on it acts
bool Goal::begin_to_act(const Job& job) const {
    goal_started(job.of_goal);
    return true;
}

bool Goal::get_free(const Job& job) const { return goal_get_free(job.c, job.of_goal); }
bool Goal::finish(const Job& job, bool well) const { return goal_finish(job.c, job.of_goal, well); }

namespace {

// GAME 800D1EFC: the root goal never does anything: it always waits, so that a mind goes on through it
struct Root final : Goal {
    using Goal::Goal;
    bool act(const Job&) const override { return false; }
    bool begin_to_act(const Job& job) const override {
        goal_to_start_again(job.of_goal);
        return false;
    }
};

// GAME 800D1DF4: writes down when the order was carried out: a sense asks how long ago that was (ai_questions.cpp)
void note_the_time(const Job& job) {
    const u32 FIRST_ORDER = 6, SECOND_ORDER = 7, THIRD_ORDER = 8;
    switch (job.order()) {
    case FIRST_ORDER: return mind::time_28.set(job.of_mind, now());
    case SECOND_ORDER: return mind::time_32.set(job.of_mind, now());
    case THIRD_ORDER: return mind::time_36.set(job.of_mind, now());
    }
}

struct NoGoal final : Goal {
    using Goal::Goal;
    bool is_possible(const Job&) const override { return false; }
    bool begin_to_act(const Job&) const override { return false; }
    bool act(const Job&) const override { return false; }
    bool get_free(const Job&) const override { return false; }
    bool finish(const Job&, bool) const override { return false; }
};

} // namespace

const Goal& PLAIN = Goal{ra(0x800C4C5Cu)};
const Goal& ROOT = Root{ra(0x800C4B9Cu)};
const Goal& NOTE_THE_TIME = OneDeed<note_the_time>{ra(0x800C4BFCu)};
const Goal& NO_GOAL = NoGoal{ra(0x80051954u)};

} // namespace ai

// ------------------------------------------------------------------ as the game called them, with their arguments in the registers (game/tests)
using namespace ai;

u32 ai_goals_make_list(CPU*) { return goals_make_list(); }                                          // GAME 800CEC94
u32 ai_goals_take_battle_memory(CPU*) { return goals_take_memory(); }                               // GAME 800CECBC
void ai_goals_clear_list(CPU*) { clear_list(); }                                                    // GAME 800CEDC0
u32 ai_goal_take_memory(CPU*) { return goal_take_memory(); }                                        // GAME 800CED34
void ai_goal_begin(CPU* c) { goal_begin(c->r[4], c->r[5], c->r[6]); }                               // GAME 800CEE08
u32 ai_goal_construct(CPU* c) { return goal_construct(c->r[4]); }                                   // GAME 800CEE74
void ai_goal_destroy(CPU* c) { goal_destroy(c->r[4], lists::frees_memory(c->r[5])); }               // GAME 800CEEB4, ... (every sort)
u32 ai_goal_construct_and_begin(CPU* c) { return construct_and_begin(c->r[4], c->r[5], c->r[6]); }  // GAME 800CEF1C
u32 ai_goal_begin_to_act(CPU* c) { return PLAIN.begin_to_act({c, c->r[4]}); }                       // GAME 800CEF90
u32 ai_goal_start(CPU* c) { return goal_start(c, c->r[4]); }                                        // GAME 800D0260
u32 ai_goal_step(CPU* c) { return goal_step(c, c->r[4]); }                                          // GAME 800D034C
u32 ai_goal_make_parts(CPU* c) { return make_parts(c, c->r[4]); }                                   // GAME 800D04AC
u32 ai_goal_get_free(CPU* c) { return goal_get_free(c, c->r[4]); }                                  // GAME 800D0528
u32 ai_goal_to_start(CPU* c) { return goal_to_start(c->r[4]); }                                     // GAME 800D06EC
u32 ai_goal_acting(CPU* c) { return goal_acting(c->r[4]); }                                         // GAME 800D0774
u32 ai_goal_finish(CPU* c) { return goal_finish(c, c->r[4], c->r[5] != 0); }                        // GAME 800D12D0
u32 ai_goal_note_the_time(CPU* c) { return NOTE_THE_TIME.act({c, c->r[4]}); }                       // GAME 800D1DF4
u32 ai_goal_root_begin_to_act(CPU* c) { return ROOT.begin_to_act({c, c->r[4]}); }                   // GAME 800D1EFC
u32 ai_goal_act_nothing(CPU* c) { return goal_finish_well(c, c->r[4]); }                            // GAME 800D9748

// What a goal of no sort in particular answers: that it is never stuck (GAME 800CEF78), never done before it is told so (800CEF88),
// and that the root goal has nothing to do (800D1EF4); that it is always possible (800CEF80) and did its bit (800CEFA8)
u32 ai_goal_says_no(CPU*) { return 0; }
u32 ai_goal_says_yes(CPU*) { return 1; }
