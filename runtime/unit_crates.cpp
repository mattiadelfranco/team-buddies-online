// unit_crates.cpp - the rewrite's units family: a unit lifts the crate in front of it, puts it down, or opens it.
#include "game_records.h"
#include "stack_room.h"
#include "teams.h"
#include "units.h"
#include <cstdlib>

namespace {

// ---------------------------------------------------------------- the game's routines used here
const u32 ROUTINE_FIRST_AHEAD = ra(0x8005A480u);     // (a unit, how far, how near, to each side, kinds, one that does not count, 0): the thing, or 0
const u32 ROUTINE_TAKE_CRATE = ra(0x800E6904u);      // (the crate, a unit)
const u32 ROUTINE_CRATE_RESTS = ra(0x800E75A4u);     // (the crate, whether it slid): it has come down
const u32 ROUTINE_LET_CRATE_GO = ra(0x800E69D0u);    // (the crate, -> where) -> how high it came to be
const u32 ROUTINE_OPEN_CRATE = ra(0x800E6CB4u);      // (the crate, who opened it)
const u32 ROUTINE_PUT_DOWN_AT = ra(0x800ABA10u);     // (a unit, -> the place its load would come down at)
const u32 ROUTINE_TIE = ra(0x80074B30u), ROUTINE_UNTIE = ra(0x80074B50u); // (who points, at what)
const u32 ROUTINE_RANDOM = ra(0x800209DCu);

// ---------------------------------------------------------------- the game's numbers
constexpr s32 AS_HIGH_AS_IT = 512;                   // a crate no further up or down than this can be lifted,
constexpr s32 AS_HIGH_AS_IT_FOR_STAYING = 256;       // and one that joins no pile only from here

u32 crate_ahead(CPU* c, u32 buddy) {
    constexpr u32 HOW_FAR = 640, TO_EACH_SIDE = 900, CRATES = 1u << KIND_CRATE;
    StackRoom room(c, 8 * 4);                        // three of its seven arguments go there
    c->r[6] = 0;
    c->r[7] = TO_EACH_SIDE;
    mem_write32(room.at(16), CRATES);
    mem_write32(room.at(20), 0);
    mem_write32(room.at(24), 0);
    c->r[4] = buddy;
    c->r[5] = HOW_FAR;
    rt_call(c, ROUTINE_FIRST_AHEAD);
    return c->r[2];
}

// Between the middles of their bodies
s32 height_between(u32 buddy, u32 the_crate) { return std::abs(body::y(the_crate + crate::BODY) - body::y(buddy + unit::BODY)); }

// ---------------------------------------------------------------- lifting
// One crate by itself: a pile stays where it is, a black one is too heavy, one in the air has to come down first
bool can_be_lifted(u32 buddy, u32 the_crate) {
    if (crate::sides(the_crate) != crate::SINGLE || crate::state(the_crate) & crate::LOOSE) return false;
    if (crate::flags(the_crate) & (crate::PARACHUTE | crate::BLACK)) return false;
    return height_between(buddy, the_crate) < AS_HIGH_AS_IT;
}

// The ball of a Bomb Ball battle, and what else joins no pile, is caught even as it falls
bool can_be_caught(u32 buddy, u32 the_crate) {
    return crate::flags(the_crate) & crate::STAYS && height_between(buddy, the_crate) < AS_HIGH_AS_IT_FOR_STAYING;
}

void stop_falling(CPU* c, u32 the_crate) {
    crate::state.set(the_crate, crate::state(the_crate) & ~crate::LOOSE);
    clear_vector(the_crate + crate::SPEED);
    crate::flags.set(the_crate, crate::flags(the_crate) & ~crate::PARACHUTE);
    call_game(c, ROUTINE_CRATE_RESTS, the_crate, 0);
}

void take_in_arms(CPU* c, u32 buddy, u32 the_crate) {
    call_game(c, ROUTINE_TAKE_CRATE, the_crate, buddy);
    call_game(c, ROUTINE_TIE, buddy, the_crate);
    unit::carries.set(buddy, the_crate);
}

// ---------------------------------------------------------------- opening
bool can_open(u32 buddy, u32 the_crate) {
    if (crate::holder(the_crate) || crate::state(the_crate) & crate::LOOSE || crate::flags(the_crate) & crate::PARACHUTE) return false;
    return !(unit::body_flags(buddy) & (unit::IN_AIR | unit::JUMPED));
}

// A pile on another team's pad is that team's
bool may_open(u32 buddy, u32 the_crate) {
    const u32 its_pad = crate::on_pad(the_crate);
    return its_pad == crate::NO_PAD || pad_at(its_pad) == team::pad(unit::team(buddy));
}

// What joins no pile is not opened but kicked away: the ball, and its fuse burns from then on
void kick_away(CPU* c, u32 buddy, u32 the_crate) {
    constexpr u32 MOST = 63, LEAST_UPWARDS = 3;
    const u32 speed = call_game(c, ROUTINE_RANDOM) & MOST;
    const s32 upwards = -(s32)((call_game(c, ROUTINE_RANDOM) + LEAST_UPWARDS) & MOST);   // which can still be none
    c->r[6] = speed;
    c->r[7] = (u32)upwards;
    call_own(c, the_crate, own_routine::THROW, (u16)unit::facing(buddy));
    crate::flags.set(the_crate, crate::flags(the_crate) | crate::LIT);
}

}  // namespace

// ---------------------------------------------------------------- the routines
// ENG 80061064 (unit) -> 1: it has the crate in front of it in its arms
bool unit_lift_crate(CPU* c) {
    const u32 buddy = c->r[4], the_crate = crate_ahead(c, buddy);
    const bool lifted = the_crate && can_be_lifted(buddy, the_crate);
    const bool caught = the_crate && !lifted && can_be_caught(buddy, the_crate);
    if (caught) stop_falling(c, the_crate);
    if (lifted || caught) take_in_arms(c, buddy, the_crate);
    c->r[2] = lifted || caught;
    return true;
}

// ENG 800611FC (unit that carries something) -> how high that came to be, for the move its arms make
bool unit_put_down(CPU* c) {
    const u32 buddy = c->r[4];
    StackRoom place(c, position::SIZE);
    call_game(c, ROUTINE_PUT_DOWN_AT, buddy, place.address());
    const u32 load = unit::carries(buddy);
    position::y.set(place.address(), crate::y(load));
    unit::body_flags.set(load, unit::body_flags(load) | unit::SHOWN);
    call_game(c, ROUTINE_UNTIE, buddy, load);
    unit::walk_angle.set(load, (u16)unit::facing(buddy));
    const u32 height = call_game(c, ROUTINE_LET_CRATE_GO, load, place.address());
    unit::carries.set(buddy, 0);
    unit::holds_up.set(buddy, 0);
    clear_vector(buddy + unit::CARRIED_AT);
    c->r[2] = height;
    return true;
}

// ENG 80061280 (unit) -> 1: it has opened the crate or the pile in front of it
bool unit_open_crate(CPU* c) {
    const u32 buddy = c->r[4], the_crate = crate_ahead(c, buddy);
    c->r[2] = 0;
    if (!the_crate || !can_open(buddy, the_crate)) return true;
    const bool stays = crate::flags(the_crate) & crate::STAYS, opens = !stays && may_open(buddy, the_crate);
    if (stays) kick_away(c, buddy, the_crate);
    if (opens) {
        call_game(c, ROUTINE_OPEN_CRATE, the_crate, buddy);
        call_own(c, the_crate, own_routine::END, FREE_ITS_PLACE);
    }
    c->r[2] = opens;
    return true;
}
