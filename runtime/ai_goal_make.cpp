// ai_goal_make.cpp - from an order to the goal that carries it out (ai.h).
//
// An order's row says which sort of goal it takes (order_row::sort). The sorts the game has something of its own for are
// in k_sorts; any other makes a plain goal, one that only gathers smaller orders or lets some time go by.
#include "ai.h"
#include <initializer_list>

namespace ai {
namespace {

namespace routine {
// The game's routines that begin a goal of some sorts: memory, order, mind. What they do beyond goal_begin is mostly to
// give it more time. They go by the first of the sorts they are for, until they are rewritten and get a better name.
constexpr u32 BEGIN_7 = ra(0x800D7FDCu);            // ... and whom it is about
constexpr u32 BEGIN_9 = ra(0x800D4A68u);
constexpr u32 BEGIN_43 = ra(0x800DA018u);
constexpr u32 BEGIN_47 = ra(0x800E1D18u);
constexpr u32 BEGIN_55 = ra(0x800DD730u);
constexpr u32 BEGIN_71 = ra(0x800D6464u);
constexpr u32 BEGIN_73 = ra(0x800D7AC4u);
constexpr u32 BEGIN_101 = ra(0x800D8834u);
constexpr u32 BEGIN_234 = ra(0x800DC888u);
constexpr u32 BEGIN_237 = ra(0x800D8198u);
constexpr u32 BEGIN_242 = ra(0x800E1204u);
// These make it in a single go: memory, 1, order, mind; and, but for the first, the place it is to go to
constexpr u32 MAKE_19 = ra(0x800D2014u);
constexpr u32 MAKE_19_TO_PLACE = ra(0x800D4708u);
constexpr u32 MAKE_41_TO_PLACE = ra(0x800D7750u);
constexpr u32 MAKE_52_TO_PLACE = ra(0x800DD234u);
constexpr u32 MAKE_210_TO_PLACE = ra(0x800DE400u);
}

constexpr u32 ORDERS = ra(0x80119ADCu);             // -> the rows of the ACTION table
constexpr u32 PLAIN_BEGIN = 0;                      // goal_begin is enough

// Where a goal is in its memory. The sorts that share a part with others keep a pointer to that part first: the goal
// comes 4 bytes in, and with two such steps the first points to the second, which is behind the goal.
enum Layout { AT_START, BEHIND_A_POINTER, BEHIND_TWO_POINTERS };
constexpr u32 POINTER_BYTES = 4, SECOND_POINTER = 44;

struct Sort {
    Layout layout;
    u32 methods;                                    // the table of its routines
    u32 begin;
    std::initializer_list<u16> numbers;             // the orders' sorts it is for
};

const Sort k_sorts[] = {
    {AT_START, ra(0x800C4B9Cu), PLAIN_BEGIN, {2}},
    {AT_START, ra(0x800C4BFCu), PLAIN_BEGIN, {3}},
    {AT_START, ra(0x800C4F3Cu), PLAIN_BEGIN, {4}},
    {AT_START, ra(0x800C5ADCu), PLAIN_BEGIN, {5}},
    {AT_START, ra(0x800C5D1Cu), PLAIN_BEGIN, {8}},
    {AT_START, ra(0x800C4F9Cu), routine::BEGIN_9, {9}},
    {AT_START, ra(0x800C619Cu), PLAIN_BEGIN, {10}},
    {AT_START, ra(0x800C52FCu), PLAIN_BEGIN, {23}},
    {AT_START, ra(0x800C5E9Cu), PLAIN_BEGIN,
     {42, 85, 86, 87, 88, 89, 90, 91, 92, 93, 94, 95, 98, 119, 120, 156, 228, 232, 241}},
    {BEHIND_TWO_POINTERS, ra(0x800C56BCu), routine::BEGIN_43,
     {43, 44, 48, 52, 54, 109, 110, 111, 112, 113, 114, 116, 117, 157, 206, 207, 208, 209, 222, 223, 224}},
    {AT_START, ra(0x800C5E3Cu), PLAIN_BEGIN, {45}},
    {AT_START, ra(0x800C529Cu), PLAIN_BEGIN, {46}},
    {BEHIND_TWO_POINTERS, ra(0x800C613Cu), routine::BEGIN_47, {47}},
    {BEHIND_TWO_POINTERS, ra(0x800C577Cu), routine::BEGIN_55, {55, 181, 182, 225}},
    {BEHIND_A_POINTER, ra(0x800C505Cu), routine::BEGIN_71, {71, 72, 220}},
    {AT_START, ra(0x800C511Cu), routine::BEGIN_73, {73, 74, 183, 226, 245, 246}},
    {AT_START, ra(0x800C5EFCu), PLAIN_BEGIN, {75, 77, 78, 79, 80, 82, 84, 96, 97, 99, 121, 122, 230}},
    {AT_START, ra(0x800C51DCu), routine::BEGIN_101, {101, 102, 103, 104, 105, 106, 107, 108, 217, 218, 227}},
    {AT_START, ra(0x800C54DCu), PLAIN_BEGIN, {118}},
    {AT_START, ra(0x800C589Cu), PLAIN_BEGIN, {160}},
    {AT_START, ra(0x800C5A7Cu), PLAIN_BEGIN, {167}},
    {AT_START, ra(0x800C59BCu), PLAIN_BEGIN, {168}},
    {AT_START, ra(0x800C595Cu), PLAIN_BEGIN, {169}},
    {AT_START, ra(0x800C5A1Cu), PLAIN_BEGIN, {170}},
    {AT_START, ra(0x800C5CBCu), PLAIN_BEGIN, {171}},
    {AT_START, ra(0x800C5B3Cu), PLAIN_BEGIN, {172}},
    {AT_START, ra(0x800C5B9Cu), PLAIN_BEGIN, {173}},
    {AT_START, ra(0x800C5BFCu), PLAIN_BEGIN, {174}},
    {AT_START, ra(0x800C53BCu), PLAIN_BEGIN, {175}},
    {AT_START, ra(0x800C535Cu), PLAIN_BEGIN, {176}},
    {AT_START, ra(0x800C5C5Cu), PLAIN_BEGIN, {184}},
    {AT_START, ra(0x800C5DDCu), PLAIN_BEGIN, {229}},
    {AT_START, ra(0x800C5D7Cu), PLAIN_BEGIN, {233}},
    {BEHIND_TWO_POINTERS, ra(0x800C565Cu), routine::BEGIN_234, {234}},
    {AT_START, ra(0x800C583Cu), PLAIN_BEGIN, {235}},
    {AT_START, ra(0x800C57DCu), PLAIN_BEGIN, {236}},
    {AT_START, ra(0x800C517Cu), routine::BEGIN_237, {237}},
    {AT_START, ra(0x800C4EDCu), PLAIN_BEGIN, {238}},
    {AT_START, ra(0x800C547Cu), PLAIN_BEGIN, {239}},
    {AT_START, ra(0x800C541Cu), PLAIN_BEGIN, {240}},
    {AT_START, ra(0x800C5FBCu), routine::BEGIN_242, {242}},
    {AT_START, ra(0x800C5F5Cu), PLAIN_BEGIN, {243}},
    {AT_START, ra(0x800C61FCu), PLAIN_BEGIN, {244}},
};
constexpr u16 SORT_19 = 19;                         // the one the game makes in a single go

u32 sort_of(u32 order) { return order_row::sort(mem_read32(ORDERS) + order_row::SIZE * order); }

const Sort* find_sort(u32 number) {
    for (const Sort& sort : k_sorts)
        for (const u16 its_number : sort.numbers)
            if (its_number == number) return &sort;
    return nullptr;
}

// Writes the pointers a layout asks for, and gives the goal behind them
u32 lay_out(u32 memory, Layout layout) {
    if (layout == AT_START) return memory;
    const u32 made = memory + POINTER_BYTES;
    if (layout == BEHIND_A_POINTER) {
        mem_write32(memory, made);
    } else {
        mem_write32(memory + SECOND_POINTER, made);
        mem_write32(memory, memory + SECOND_POINTER);
    }
    return made;
}

u32 make_of_sort(CPU* c, u32 memory, const Sort& sort, u32 order, u32 of_mind) {
    const u32 made = lay_out(memory, sort.layout);
    goal_construct(made);
    goal::routines.set(made, sort.methods);
    if (sort.begin == PLAIN_BEGIN) goal_begin(made, order, of_mind);
    else call(c, sort.begin, memory, order, of_mind);
    return made;
}

// The game's routine that makes the goal to go some way, for the sorts that need one: 0 for the others
struct WayMaker {
    u32 routine;
    Layout layout;
};
WayMaker way_maker(u32 sort) {
    const bool is_like_52 = (sort >= 114 && sort <= 116) || (sort >= 206 && sort <= 209);
    if (is_like_52 || sort == 52 || sort == 157 || sort == 223) return {routine::MAKE_52_TO_PLACE, BEHIND_TWO_POINTERS};
    if (sort == 210) return {routine::MAKE_210_TO_PLACE, BEHIND_TWO_POINTERS};
    if (sort == SORT_19) return {routine::MAKE_19_TO_PLACE, BEHIND_A_POINTER};
    const bool is_like_41 = sort == 41 || sort == 50 || sort == 51 || sort == 72 || (sort >= 199 && sort <= 205) || sort == 216;
    if (is_like_41) return {routine::MAKE_41_TO_PLACE, BEHIND_A_POINTER};
    return {0, AT_START};
}

// GAME 800CF094: makes a goal to go to `place`, below another. The place is marked with a number of the unit, when it is
// `marked`. 0 when the order's sort is not one that goes anywhere.
u32 make_on_the_way(CPU* c, u32 parent, u32 order, u32 place, bool marked) {
    const u32 IN_ONE_GO = 1;
    const u16 NO_MARK = 0xFFFF;
    const u32 of_mind = goal::mind(parent);
    position::half_6.set(place, marked ? unit::byte_880(mind::unit(of_mind)) : NO_MARK);
    const WayMaker maker = way_maker(sort_of(order));
    if (!maker.routine) return 0;

    const u32 memory = goal_take_memory(c);
    call_with_six(c, maker.routine, memory, IN_ONE_GO, order, goal::mind(parent), place, 0);
    u32 made = mem_read32(memory);
    if (maker.layout == BEHIND_TWO_POINTERS) made = mem_read32(made);
    goal_put_under(parent, made);
    return made;
}

} // namespace

// GAME 800CF2DC: makes the goal for an order, below another
u32 goal_make(CPU* c, u32 parent, u32 order) {
    const u32 IN_ONE_GO = 1;
    const u32 number = sort_of(order);
    const u32 memory = goal_take_memory(c);
    const u32 of_mind = goal::mind(parent);
    u32 made = memory;
    if (number == SORT_19) {
        call(c, routine::MAKE_19, memory, IN_ONE_GO, order, of_mind);
        made = mem_read32(memory);
    } else if (const Sort* sort = find_sort(number)) {
        made = make_of_sort(c, memory, *sort, order, of_mind);
    } else {
        goal_construct(memory);
        goal_begin(memory, order, of_mind);
    }
    goal_put_under(parent, made);
    return made;
}

// GAME 800CEFB0: the same for an order about someone or something. Only one sort of order is: with any other nothing is made.
u32 goal_make_about(CPU* c, u32 parent, u32 order, u32 about) {
    const u32 SORT_7 = 7;
    const u32 METHODS_7 = ra(0x800C50BCu);
    if (sort_of(order) != SORT_7) return 0;
    const u32 made = goal_take_memory(c);
    goal_construct(made);
    goal::routines.set(made, METHODS_7);
    call(c, routine::BEGIN_7, made, order, goal::mind(parent), about);
    goal_put_under(parent, made);
    return made;
}

} // namespace ai

// ------------------------------------------------------------------ in the game's place (recomp/ai.inc)
u32 ai_goal_make(CPU* c) {
    const u32 parent = c->r[4];
    const u32 order = c->r[5];
    return ai::goal_make(c, parent, order);
}

u32 ai_goal_make_about(CPU* c) {
    const u32 parent = c->r[4];
    const u32 order = c->r[5];
    const u32 about = c->r[6];
    return ai::goal_make_about(c, parent, order, about);
}

u32 ai_goal_make_on_the_way(CPU* c) {
    const u32 parent = c->r[4];
    const u32 order = c->r[5];
    const u32 place = c->r[6];
    const bool marked = c->r[7] != 0;
    return ai::make_on_the_way(c, parent, order, place, marked);
}
