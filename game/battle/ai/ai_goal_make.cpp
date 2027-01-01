// ai_goal_make.cpp - from an order to the goal that carries it out (ai.h).
//
// An order's row says which sort of goal it takes (order_row::sort). The sorts the game has something of its own for are
// in k_sorts; any other makes a plain goal, one that only gathers smaller orders or lets some time go by.
#include "ai.h"

namespace ai {
namespace {

constexpr u32 ORDERS = ra(0x80119ADCu);             // -> the rows of the ACTION table
constexpr u32 POINTER_BYTES = 4, SECOND_POINTER = 44;

struct Sort {
    const Goal& type;
    std::vector<u16> numbers;                       // the orders' sorts it is for
};

const std::vector<Sort>& sorts() {
    static const std::vector<Sort> k_sorts = {
        {ROOT, {2}},
        {NOTE_THE_TIME, {3}},
        {CHOOSE_WHAT_TO_BUILD, {4}},
        {FRIEND_TAKES_OVER, {5}},
        {FIND_VEHICLE, {8}},
        {CARRY, {9}},
        {SHOW_MARK, {10}},
        {CHANGE_STATE, {23}},
        {FIND_ENEMY, {42, 85, 86, 87, 88, 89, 90, 91, 92, 93, 94, 95, 98, 119, 120, 156, 228, 232, 241}},
        {DRIVE, {43, 44, 48, 52, 54, 109, 110, 111, 112, 113, 114, 116, 117, 157, 206, 207, 208, 209, 222, 223, 224}},
        {FIND_PLACE, {45}},
        {SAY_SOMETHING, {46}},
        {FLY_A_PLANE, {47}},
        {FLY, {55, 181, 182, 225}},
        {WALK, {71, 72, 220}},
        {TURN, {73, 74, 183, 226, 245, 246}},
        {FIND_FRIEND, {75, 77, 78, 79, 80, 82, 84, 96, 97, 99, 121, 122, 230}},
        {FIGHT, {101, 102, 103, 104, 105, 106, 107, 108, 217, 218, 227}},
        {GO_WITH_FREE_MEMBER, {118}},
        {OTHERS_TAKE_THING_248, {160}},
        {OTHERS_TAKE_ENEMY, {167}},
        {OTHERS_TAKE_CRATE, {168}},
        {OTHERS_TAKE_ITEM, {169}},
        {OTHERS_TAKE_163, {170}},
        {FIND_WHAT_IT_LOOKS_AT, {171}},
        {ENEMY_AS_VEHICLE, {172}},
        {ENEMY_AS_CRATE, {173}},
        {ENEMY_AS_ITEM, {174}},
        {KEEP_ATTITUDE, {175}},
        {DROP_ATTITUDE, {176}},
        {ENEMY_AS_FRIEND, {184}},
        {FIND_ITEM, {229}},
        {FIND_THING, {233}},
        {TURN_VEHICLE, {234}},
        {SHOW_SIGN, {235}},
        {SHOW_LOOK, {236}},
        {USE_SKILL, {237}},
        {CHOOSE_CRATE, {238}},
        {ORDER_FRIEND, {239}},
        {ORDER_TEAM, {240}},
        {PLAY_A_MOVE, {242}},
        {CHANGE_GAIT, {243}},
        {CHANGE_FLAGS, {244}},
        {LAY_MINE, {249}},                          // ours
    };
    return k_sorts;
}
constexpr u16 SORT_GO = 19;                         // the one the game makes in a single go

u32 sort_of(u32 order) { return order_row::sort(mem_read32(ORDERS) + order_row::SIZE * order); }

const Goal& type_for(u32 number) {
    for (const Sort& sort : sorts())
        for (const u16 its_number : sort.numbers)
            if (its_number == number) return sort.type;
    return PLAIN;
}

// All of them: those of the sorts, and those that are made in a way of their own
std::vector<const Goal*> all_types() {
    std::vector<const Goal*> all = {&NO_GOAL,     &PLAIN,         &TAKE_OVER,      &GO,
                                     &GO_TO_PLACE, &WALK_TO_PLACE, &DRIVE_TO_PLACE, &FLY_TO_PLACE};
    for (const Sort& sort : sorts()) all.push_back(&sort.type);
    return all;
}

} // namespace

const Goal& type_of(u32 one) {
    static const Behaviours<Goal> k_types("goal", all_types(), NO_GOAL);
    return k_types.marked(goal::routines(one));
}

namespace {

u32 behind_two_pointers(u32 memory) {
    const u32 made = memory + POINTER_BYTES;
    mem_write32(memory + SECOND_POINTER, made);
    mem_write32(memory, memory + SECOND_POINTER);
    return made;
}

// Writes the pointers a layout asks for, and gives the goal behind them
u32 lay_out(u32 memory, Layout layout) {
    if (layout == Layout::AT_START) return memory;
    if (layout == Layout::BEHIND_TWO_POINTERS) return behind_two_pointers(memory);
    const u32 made = memory + POINTER_BYTES;
    mem_write32(memory, made);
    return made;
}

} // namespace

u32 goal_make_of(u32 memory, const Goal& type) {
    const u32 made = lay_out(memory, type.layout);
    goal_construct(made);
    goal::routines.set(made, type.mark);
    return made;
}

namespace {

// How the goal to go some way is made, for the sorts that need one: null for the others
struct WayMaker {
    u32 (*make)(CPU* c, u32 memory, u32 order, u32 of_mind, u32 place);
    Layout layout;
};
WayMaker way_maker(u32 sort) {
    if (sort == SORT_GO) return {go_make_to_place, Layout::BEHIND_A_POINTER};
    const bool is_leg_of_vehicle = (sort >= 114 && sort <= 116) || (sort >= 206 && sort <= 209);
    if (is_leg_of_vehicle || sort == 52 || sort == 157 || sort == 223) return {vehicle_make_to_place, Layout::BEHIND_TWO_POINTERS};
    if (sort == 210) return {fly_make_to_place, Layout::BEHIND_TWO_POINTERS};
    const bool is_like_41 = sort == 41 || sort == 50 || sort == 51 || sort == 72 || (sort >= 199 && sort <= 205) || sort == 216;
    if (is_like_41) return {step_make_to_place, Layout::BEHIND_A_POINTER};
    return {nullptr, Layout::AT_START};
}

} // namespace

// GAME 800CF094: makes a goal to go to `place`, below another. When it is `marked` the place keeps which
// point of a route along the ground's end it is. 0 when the order's sort is not one that goes anywhere.
u32 make_on_the_way(CPU* c, u32 parent, u32 order, u32 place, bool marked) {
    const u16 NO_MARK = 0xFFFF;
    const u32 of_mind = goal::mind(parent);
    position::half_6.set(place, marked ? ground_end::point(mind::unit(of_mind) + unit::FOLLOWS) : NO_MARK);
    const WayMaker maker = way_maker(sort_of(order));
    if (!maker.make) return 0;

    const u32 memory = maker.make(c, goal_take_memory(), order, of_mind, place);
    const u32 made = maker.layout == Layout::BEHIND_TWO_POINTERS ? goal_behind(memory) : goal_at(memory);
    goal_put_under(parent, made);
    return made;
}

namespace {

// The goal for an order, which hangs from nothing yet
u32 goal_for(CPU* c, u32 of_mind, u32 order) {
    const u32 number = sort_of(order);
    const u32 memory = goal_take_memory();
    if (number == SORT_GO) return goal_at(go_make(memory, order, of_mind));
    const Goal& type = type_for(number);
    const u32 made = goal_make_of(memory, type);
    type.begin(c, made, order, of_mind);
    return made;
}

} // namespace

// GAME 800CF2DC: makes the goal for an order, below another
u32 goal_make(CPU* c, u32 parent, u32 order) {
    const u32 made = goal_for(c, goal::mind(parent), order);
    goal_put_under(parent, made);
    return made;
}

// Makes one that is to be carried out before `waiting`, a brother of it. The game has no routine for this.
u32 goal_make_before(CPU* c, u32 waiting, u32 order) {
    const u32 made = goal_for(c, goal::mind(waiting), order);
    goal_put_before(waiting, made);
    return made;
}

// GAME 800CEFB0: the same for an order about someone or something. Only one sort of order is: with any other nothing is made.
u32 goal_make_about(u32 parent, u32 order, u32 about) {
    const u32 SORT_7 = 7;
    if (sort_of(order) != SORT_7) return 0;
    const u32 made = goal_make_of(goal_take_memory(), TAKE_OVER);
    take_over_begin(made, order, goal::mind(parent), about);
    goal_put_under(parent, made);
    return made;
}

} // namespace ai

// ------------------------------------------------------------------ as the game called them, with their arguments in the registers (game/tests)
using namespace ai;

u32 ai_goal_make(CPU* c) { return goal_make(c, c->r[4], c->r[5]); }                                          // GAME 800CF2DC
u32 ai_goal_make_about(CPU* c) { return goal_make_about(c->r[4], c->r[5], c->r[6]); }                        // GAME 800CEFB0
u32 ai_goal_make_on_the_way(CPU* c) { return make_on_the_way(c, c->r[4], c->r[5], c->r[6], c->r[7] != 0); }  // GAME 800CF094
