// unit_orders.cpp - the rewrite's units family: the orders a unit takes from another of its side, and short answers
// about it that the rest of the game asks of any thing.
#include "game/battle/physics/bodies.h"
#include "game/battle/memory/game_records.h"
#include "units.h"

namespace {

const u32 ROUTINE_SHOW_ORDER = ra(0x80096638u);      // (an order, a unit): that one makes the move with which it takes it
const u32 ROUTINE_THINK_OF = ra(0x800CCDB8u);        // (a mind, an order, a vote): one more thing it could do, as good as that
const u32 ROUTINE_OBEY = ra(0x800CCE40u);            // (a mind, an order, who gives it): it does that now
const u32 ROUTINE_CARRIES = ra(0x800546F8u);         // (a unit) -> not 0: its arms are full

constexpr u32 HEARS_NO_ONE = 6;                      // an attitude it can be given

// These are obeyed at once, the others are weighed against what its mind has in view itself
bool is_command(u32 order) {
    switch (order) {
    case 157: case 159: case 161: case 163: case 178: case 567: case 616: return true;
    }
    return false;
}

bool same_team(u32 buddy, u32 other) { return unit::team(buddy) == unit::team(other); }

}  // namespace

// ENG 800580E4 (unit, another, order, vote) -> 0: that one does not take it, for it is not of the same team
u32 unit_give_order(CPU* c) {
    const u32 buddy = c->r[4], other = c->r[5], order = c->r[6], vote = c->r[7];
    if (!same_team(buddy, other)) return 0;
    call_game(c, ROUTINE_SHOW_ORDER, order, other);
    c->r[6] = order;
    c->r[7] = vote;
    return call_own(c, other, own_routine::TAKE_ORDER, buddy);
}

// ENG 80058170 (unit, who gives it, order, vote) -> 1: its mind has it, 0: its player steers it, or it hears no one
u32 unit_take_order(CPU* c) {
    const u32 buddy = c->r[4], giver = c->r[5], order = c->r[6], vote = c->r[7], its_mind = buddy + unit::MIND;
    const bool hears = unit::control(buddy) != unit::BY_PLAYER && mind::attitude_given(its_mind) != HEARS_NO_ONE;
    if (hears) {
        const bool at_once = is_command(order);
        c->r[6] = at_once ? giver : vote;
        call_game(c, at_once ? ROUTINE_OBEY : ROUTINE_THINK_OF, its_mind, (u16)order);
    }
    return hears;
}

// ENG 8005CCFC (unit, who looks, 1: even with its arms full) -> not 0: it is invisible to them. Its own team always sees it
u32 unit_hidden_from(CPU* c) {
    const u32 buddy = c->r[4], who_looks = c->r[5];
    const bool even_laden = c->r[6] != 0;
    if (same_team(buddy, who_looks)) return 0;
    if (even_laden) return bodies::is_invisible_to(buddy, who_looks);
    return !call_game(c, ROUTINE_CARRIES, buddy) && bodies::is_invisible_to(buddy, who_looks);
}

// ENG 80057CB4 (unit) -> 1: it is on foot
u32 unit_is_on_foot(CPU* c) {
    return !unit::vehicle(c->r[4]);
}

// ENG 8005F420 (): what kind of thing a unit is
u32 unit_kind(CPU* c) {
    return KIND_UNIT;
}

// ENG 8005F428 (): that it is of the teams, not one the level placed
u32 unit_sort(CPU* c) {
    return SORT_BUDDY;
}
