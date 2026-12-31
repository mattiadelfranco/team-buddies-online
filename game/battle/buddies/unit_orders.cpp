// unit_orders.cpp - the orders a unit takes from another of its side, and short answers
// about it that the rest of the game asks of any thing.
#include "game/battle/physics/bodies.h"
#include "game/battle/memory/game_records.h"
#include "game/battle/ai/minds.h"
#include "game/battle/models/models.h"
#include "units.h"

namespace {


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

// It gives another this order -> that one takes it. One of another team never does
bool unit_give_order(CPU* c, u32 buddy, u32 other, u32 order, u32 vote) {
    if (!same_team(buddy, other)) return false;
    models::show_order(order, other);
    return type_of_unit(other).take_order(c, other, buddy, order, vote);
}

// Not if its player steers it, or if it hears no one
bool unit_hears_orders(u32 buddy) {
    return unit::control(buddy) != unit::BY_PLAYER && mind::attitude_given(buddy + unit::MIND) != HEARS_NO_ONE;
}

// It is given an order -> its mind has it, if it hears
bool unit_take_order(CPU* c, u32 buddy, u32 giver, u32 order, u32 vote) {
    const u32 its_mind = buddy + unit::MIND;
    const bool hears = unit_hears_orders(buddy);
    if (hears) {
        if (is_command(order)) ai::give_order_about(c, its_mind, (u16)order, giver, vote);
        else ai::give_order(c, its_mind, (u16)order, vote);
    }
    return hears;
}

// -> it is invisible to who_looks. Its own team always sees it, and so does everyone while its arms are full, unless even_laden
bool unit_hidden_from(u32 buddy, u32 who_looks, bool even_laden) {
    if (same_team(buddy, who_looks)) return 0;
    if (even_laden) return bodies::is_invisible_to(buddy, who_looks);
    return !unit_carries(buddy) && bodies::is_invisible_to(buddy, who_looks);
}

// ---------------------------------------------------------------- as the game called them, with their arguments in the registers (game/tests)
u32 unit_give_order(CPU* c) { return unit_give_order(c, c->r[4], c->r[5], c->r[6], c->r[7]); }   // ENG 800580E4
u32 unit_take_order(CPU* c) { return unit_take_order(c, c->r[4], c->r[5], c->r[6], c->r[7]); }   // ENG 80058170
u32 unit_hidden_from(CPU* c) { return unit_hidden_from(c->r[4], c->r[5], c->r[6] != 0); }   // ENG 8005CCFC
u32 unit_is_on_foot(CPU* c) { return !unit::vehicle(c->r[4]); }   // ENG 80057CB4
u32 unit_kind(CPU* c) { return KIND_UNIT; }   // ENG 8005F420
u32 unit_sort(CPU* c) { return thing::UNIT; }   // ENG 8005F428
