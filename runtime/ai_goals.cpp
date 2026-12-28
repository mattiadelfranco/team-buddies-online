// ai_goals.cpp - a goal's life: its memory, its place in the tree, its start, each step of it and its end (ai.h).
//
// The game has some forty sorts of goals. Each has a table of routines of its own, with the same ten in it
// (goal::Routine); those that a sort has no need to do in its own way are here. The routines of a goal are always called
// through that table, as the game does, because the goal may be of any sort.
#include "ai.h"

namespace ai {
namespace {

namespace routine {
// the game's routines a goal's life calls: what each takes, and what it answers
constexpr u32 LIST_MAKE = ra(0x8007490Cu);          // list, how many places
constexpr u32 LIST_TAKE = ra(0x800749C4u);          // list: a free place
constexpr u32 LIST_GIVE_BACK = ra(0x80074A34u);     // list, place
constexpr u32 TAKE_FROM_HEAP = ra(0x8003D44Cu);     // bytes, 0, the name of what they are for: where they are
}

// The memory for all the goals of a battle, as so many places of the same size, and the list of those in use
constexpr u32 PLACES_IN_USE = ra(0x8010E67Cu);
constexpr u32 PLACE_BYTES = ra(0x80119AE8u);
constexpr u32 PLACES = ra(0x80119AECu);             // -> the first
constexpr u32 PLACE_AT_HAND = ra(0x80119AE4u);      // u16: the place taken or looked up last
constexpr u32 NAME_OF_MEMORY = ra(0x800C4780u);
constexpr Field<u32> LIST_TABLES[] = {Field<u32>{12}, Field<u32>{16}, Field<u32>{20}};   // what LIST_MAKE lays out

constexpr u32 ORDERS = ra(0x80119ADCu);             // -> the rows of the ACTION table
constexpr u32 PLAIN_GOAL_METHODS = ra(0x800C4C5Cu); // the tables of a goal of no sort, and of what the game derives it from
constexpr u32 NODE_METHODS = ra(0x80051954u);

constexpr u32 FREE_IT = 1;                          // a bit of what a goal's DESTROY takes

const u32 SUCCESS = 1;

// ------------------------------------------------------------------ the memory for goals
// GAME 800CEC94. mind_places: 960, more with the extended limits (battle_lists.cpp).
u32 make_list(CPU* c) {
    call(c, routine::LIST_MAKE, PLACES_IN_USE, mind_places());
    return SUCCESS;
}

// GAME 800CECBC: a battle begins. Every place is as large as the largest sort of goal.
u32 take_battle_memory(CPU* c) {
    mem_write32(PLACE_BYTES, goal::SIZE);
    const u32 NO_OPTION = 0;
    const u32 memory = call(c, routine::TAKE_FROM_HEAP, mind_bytes(goal::SIZE), NO_OPTION, NAME_OF_MEMORY);
    mem_write32(PLACES, memory);
    return SUCCESS;
}

// GAME 800CEDC0: the program begins, and the list has no tables yet
void clear_list() {
    for (const Field<u32> table : LIST_TABLES) table.set(PLACES_IN_USE, 0);
}

void give_back_memory(CPU* c, u32 place) { call(c, routine::LIST_GIVE_BACK, PLACES_IN_USE, place); }

} // namespace

// GAME 800CEEB4, and GAME 800D1DA4 and 800D1EA4, the same for two sorts: a goal is no more
void goal_destroy(CPU* c, u32 gone, u32 how) {
    mem_write16(PLACE_AT_HAND, goal::place(gone));
    goal::routines.set(gone, NODE_METHODS);
    goal::older.set(gone, goal::LET_GO);
    goal::newer.set(gone, goal::LET_GO);
    goal::child.set(gone, goal::LET_GO);
    goal::parent.set(gone, goal::LET_GO);
    if (how & FREE_IT) give_back_memory(c, mem_read16(PLACE_AT_HAND));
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

u32 mark_done(u32 one) {
    goal::flags.set(one, goal::flags(one) | goal::DONE);
    return SUCCESS;
}

// ------------------------------------------------------------------ what a mind calls
// It can't be carried out: 0, the answer to give
u32 give_up(u32 of_mind) {
    release_pad(of_mind);
    return 0;
}

u32 finish_well(CPU* c, u32 one) {
    const u32 WELL = 1;
    return goal_method(c, one, goal::FINISH, WELL);
}

// GAME 800D0260: the goal is to be started; 0 when it can't be. It may turn out to be done already.
u32 start(CPU* c, u32 one) {
    if (!goal_method(c, one, goal::IS_POSSIBLE)) return give_up(goal::mind(one));
    if (goal_method(c, one, goal::IS_DONE)) {
        release_pad(goal::mind(one));
        return finish_well(c, one);
    }
    if (goal::flags(one) & goal::ACTS) return goal_method(c, one, goal::BEGIN_TO_ACT);
    return make_parts(c, one);
}

// GAME 800D034C: one thought's worth of a goal that acts; 0 when it is given up: it is no longer possible, it has taken
// too long, or its unit has pushed against something for a while and can't get free
u32 step(CPU* c, u32 one) {
    const s32 STUCK_AFTER = 5; // thoughts
    const u32 of_mind = goal::mind(one);
    release_pad(of_mind);
    goal::time.set(one, (s16)(goal::time(one) - 1));
    if (!goal_method(c, one, goal::IS_POSSIBLE)) return give_up(goal::mind(one));
    if (goal_method(c, one, goal::IS_DONE)) {
        release_pad(goal::mind(one));
        return finish_well(c, one);
    }
    if (goal::time(one) < 0) return give_up(goal::mind(one));
    if (goal_method(c, one, goal::IS_STUCK) && (s32)mind::stuck(goal::mind(one)) >= STUCK_AFTER) {
        if (goal_method(c, one, goal::GET_FREE)) return SUCCESS;
        return give_up(goal::mind(one));
    }
    return goal_method(c, one, goal::ACT) != 0;
}

} // namespace

// GAME 800D12D0: a goal is over, `well` or not, and what hangs together with it may be over too. The last of its
// brothers takes the parent along. With older ones still waiting, the parent is asked whether that was enough for it;
// then the rest is not needed any more.
u32 goal_finish(CPU* c, u32 one, u32 well) {
    const u32 WELL = 1;
    const u32 flags = goal::flags(one);
    goal::flags.set(one, well ? flags | goal::DONE : flags & ~goal::DONE);
    const u32 parent = parent_of(one);
    const u32 waiting = goal::older(one);
    if (!parent) return SUCCESS;
    if (!waiting) return goal_method(c, parent, goal::FINISH, well);
    if (goal::flags(parent) & goal::DONE) {
        goal_method(c, waiting, goal::FINISH, WELL);
        return SUCCESS;
    }
    if (!goal_method(c, parent, goal::IS_POSSIBLE)) return 0;
    if (goal_method(c, parent, goal::IS_DONE)) {
        mark_done(parent);
        goal_method(c, waiting, goal::FINISH, well);
        goal_method(c, parent, goal::FINISH, well);
    }
    return SUCCESS;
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

// GAME 800D0528: its unit has pushed against something for so many thoughts; 0 when nothing helped. On a slope it waits
// a moment. Against a thing it first hops, unless that is too tall, then it tries to one side and to
// the other. The steps to a side are the game's own fault: the steps ahead that follow them undo them, except where the
// unit looks exactly along one of the map's two directions.
//
// The last two numbers are the port's (ai_detour.cpp): the game counted up to 66, where the count never got, and began
// it again at a tall thing that had no box, so there it pushed for ever.
u32 goal_get_free(CPU* c, u32 one) {
    const u32 ON_A_SLOPE_FROM = 4, HOPS_FROM = 5, ASIDE_FROM = 30, OTHER_SIDE_FROM = 42, GIVES_UP_AT = 54;
    const u32 WAIT_A_MOMENT = 595; // an order
    const u32 of_mind = goal::mind(one);
    const u32 buddy = mind::unit(of_mind);
    const u32 stuck = mind::stuck(of_mind);
    if (stuck < HOPS_FROM) {
        const bool slides = (unit::state_flags(buddy) & unit::SLIDING) != 0;
        if (slides && stuck >= ON_A_SLOPE_FROM) goal_make(c, one, WAIT_A_MOMENT);
        return SUCCESS;
    }
    release_pad(of_mind);
    if (stuck < ASIDE_FROM) {
        const u32 obstacle = unit::touched(buddy);
        if (obstacle && too_tall_to_hop(obstacle, buddy)) {
            mind::stuck.set(of_mind, ASIDE_FROM);
            return SUCCESS;
        }
        walk_ahead(buddy);
        unit::buttons_held.set(buddy, unit::buttons_held(buddy) | unit::JUMP_BUTTON);
        return SUCCESS;
    }
    if (stuck >= GIVES_UP_AT) return ai_gave_up(buddy);
    walk_aside(buddy, stuck < OTHER_SIDE_FROM ? -1 : 1);
    walk_ahead(buddy);
    return SUCCESS;
}

namespace {

// ------------------------------------------------------------------ two sorts of goals with nothing else to them
// GAME 800D1DF4: writes down when the order was carried out: a sense asks how long ago that was (ai_questions.cpp)
u32 note_the_time(CPU* c, u32 one) {
    const u32 FIRST_ORDER = 6, SECOND_ORDER = 7, THIRD_ORDER = 8;
    const u32 of_mind = goal::mind(one);
    switch (order_row::number(goal::order_row(one))) {
    case FIRST_ORDER: mind::time_28.set(of_mind, now()); break;
    case SECOND_ORDER: mind::time_32.set(of_mind, now()); break;
    case THIRD_ORDER: mind::time_36.set(of_mind, now()); break;
    }
    return finish_well(c, one);
}

} // namespace

// GAME 800CED34
u32 goal_take_memory(CPU* c) {
    const u32 place = call(c, routine::LIST_TAKE, PLACES_IN_USE);
    mem_write16(PLACE_AT_HAND, (u16)place);
    return mem_read32(PLACES) + mem_read32(PLACE_BYTES) * place;
}

// GAME 800CEE74 (with ENG 80054444): a goal in the memory just taken; it hangs from nothing
void goal_construct(u32 made) {
    goal::older.set(made, 0);
    goal::newer.set(made, 0);
    goal::child.set(made, 0);
    goal::parent.set(made, 0);
    goal::routines.set(made, PLAIN_GOAL_METHODS);
    goal::place.set(made, mem_read16(PLACE_AT_HAND));
}

// GAME 800CEE08: tells it its order and whose it is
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
void goals_let_go(CPU* c, u32 below) {
    const u32 AND_FREE_IT = 3;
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
        goal_method(c, one, goal::DESTROY, AND_FREE_IT);
        one = next;
    }
}

} // namespace ai

// ------------------------------------------------------------------ in the game's place (recomp/ai.inc)
// Each takes the goal from a0 and the rest from a1 on, as the game's routine does, and gives back its answer.
using namespace ai;

u32 ai_goals_make_list(CPU* c) { return make_list(c); }
u32 ai_goals_take_battle_memory(CPU* c) { return take_battle_memory(c); }
void ai_goals_clear_list(CPU*) { clear_list(); }
u32 ai_goal_take_memory(CPU* c) { return goal_take_memory(c); }

u32 ai_goal_construct(CPU* c) {
    const u32 made = c->r[4];
    goal_construct(made);
    return made;
}

void ai_goal_begin(CPU* c) {
    const u32 made = c->r[4];
    const u32 order = c->r[5];
    const u32 of_mind = c->r[6];
    goal_begin(made, order, of_mind);
}

// GAME 800CEF1C: the two together
u32 ai_goal_construct_and_begin(CPU* c) {
    const u32 made = c->r[4];
    const u32 order = c->r[5];
    const u32 of_mind = c->r[6];
    goal_construct(made);
    goal_begin(made, order, of_mind);
    return made;
}

void ai_goal_destroy(CPU* c) {
    const u32 gone = c->r[4];
    const u32 how = c->r[5];
    goal_destroy(c, gone, how);
}

// What a goal of no sort in particular answers. GAME 800CEF78 (never stuck), 800CEF88 (never done before it is told so),
// 800D1EF4 (the root goal has nothing to do); and 800CEF80 (always possible), 800CEFA8 (it did its bit).
u32 ai_goal_says_no(CPU*) { return 0; }
u32 ai_goal_says_yes(CPU*) { return 1; }

// GAME 800D9748: a goal that has nothing to do is over with its first bit
u32 ai_goal_act_nothing(CPU* c) { return goal_finish_well(c, c->r[4]); }

// GAME 800CEF90: from now on it acts
u32 ai_goal_begin_to_act(CPU* c) {
    const u32 one = c->r[4];
    goal_started(one);
    return SUCCESS;
}

// GAME 800D1EFC: the root goal never does: it always waits, so that a mind goes on through it
u32 ai_goal_root_begin_to_act(CPU* c) {
    const u32 root = c->r[4];
    goal::flags.set(root, goal::flags(root) | goal::TO_START);
    return 0;
}

u32 ai_goal_start(CPU* c) { return start(c, c->r[4]); }
u32 ai_goal_step(CPU* c) { return step(c, c->r[4]); }
u32 ai_goal_make_parts(CPU* c) { return make_parts(c, c->r[4]); }
u32 ai_goal_get_free(CPU* c) { return goal_get_free(c, c->r[4]); }
u32 ai_goal_to_start(CPU* c) { return goal_to_start(c->r[4]); }
u32 ai_goal_acting(CPU* c) { return goal_acting(c->r[4]); }
u32 ai_goal_note_the_time(CPU* c) { return note_the_time(c, c->r[4]); }

u32 ai_goal_finish(CPU* c) {
    const u32 one = c->r[4];
    const u32 well = c->r[5];
    return goal_finish(c, one, well);
}
