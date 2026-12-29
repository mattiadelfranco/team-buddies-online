// vehicles_legs.cpp - the rewrite, family OURS_VEHICLES: the moves of the legs of the walker (vehicles_walker.cpp) and of
// the boss (vehicles_boss.cpp). Both have the same moves, each kept in a place of its own of the vehicle's record.
#include "game/battle/sounds/battle_sounds.h"
#include "vehicles.h"

namespace vehicles_ours {
namespace {
const u32 MOVES = ra(0x80119858u);                // the first and the last frame of each move, u16
u16 first_frame(u32 move) { return mem_read16(MOVES + 4 * move); }
u16 last_frame(u32 move) { return mem_read16(MOVES + 4 * move + 2); }
}  // namespace

void Legs::begin(u32 the_vehicle, walker::Part part, u32 move, AtTheEnd at_the_end, Direction direction) const {
    if (move == walker::WALKS && moves(the_vehicle, part) == move) return;       // its steps go on
    moves.set(the_vehicle, part, move);
    frame.set(the_vehicle, part, direction == FORWARDS ? first_frame(move) : last_frame(move));
    goes_on.set(the_vehicle, part, at_the_end);
    forwards.set(the_vehicle, part, direction);
}

void Legs::step(u32 the_vehicle, walker::Part part) const {
    const u32 move = moves(the_vehicle, part);
    const bool ahead = forwards(the_vehicle, part);
    const s16 next = (s16)(frame(the_vehicle, part) + (ahead ? 1 : -1));
    frame.set(the_vehicle, part, (u16)next);
    if (ahead ? next <= last_frame(move) : next >= first_frame(move)) return;
    if (goes_on(the_vehicle, part)) frame.set(the_vehicle, part, ahead ? first_frame(move) : last_frame(move));
    else begin(the_vehicle, part, walker::STANDS, GOES_ON, FORWARDS);
}

bool Legs::is_at_end(u32 the_vehicle, walker::Part part) const {
    return (s16)frame(the_vehicle, part) == last_frame(moves(the_vehicle, part));
}

void Legs::sound_of_steps(u32 the_vehicle) const {
    constexpr u32 FOOTSTEP = 13;
    const u16 now = frame(the_vehicle, walker::LEGS);
    for (const u16 foot_comes_down : {18, 28, 38, 48})
        if (now == foot_comes_down) sounds::play_of_vehicle(FOOTSTEP, the_vehicle + vehicle::POSITION);
}

void Legs::walk(u32 the_vehicle) const {
    constexpr u32 WALKS_FOR = vehicle::GO | vehicle::PAD_LEFT | vehicle::PAD_RIGHT;
    constexpr u16 INTO_ITS_STRIDE = 20;           // the frame of SETS_OFF
    constexpr s32 SLOW = 50, TURNS_LITTLE = 10;
    const u32 move = moves(the_vehicle, walker::LEGS);
    if (vehicle::controls(the_vehicle) & WALKS_FOR) {
        if (move == walker::STANDS) begin(the_vehicle, walker::LEGS, walker::SETS_OFF, STANDS_AGAIN, FORWARDS);
        if (move == walker::SETS_OFF && frame(the_vehicle, walker::LEGS) == INTO_ITS_STRIDE)
            begin(the_vehicle, walker::LEGS, walker::WALKS, GOES_ON, FORWARDS);
    } else if (vehicle::driving_speed(the_vehicle) < SLOW && hovering::turns_by(the_vehicle) < TURNS_LITTLE && move != walker::GETS_UP) {
        begin(the_vehicle, walker::LEGS, walker::STANDS, GOES_ON, FORWARDS);
    }
}

void Legs::move_as_driven(u32 the_vehicle) const {
    constexpr u16 COUNTED = 15;
    const u16 steps = driven_steps(the_vehicle);
    if (steps < COUNTED) driven_steps.set(the_vehicle, steps + 1);
    if (steps == 0) begin(the_vehicle, walker::LEGS, walker::GETS_UP, STANDS_AGAIN, FORWARDS);
    if (vehicle::controls(the_vehicle) & vehicle::HAND_BRAKE)
        faced_at_brake.set(the_vehicle, mem_read16(the_vehicle + vehicle::ANGLES + 2));
    walk(the_vehicle);
}

void Legs::crouch(u32 the_vehicle) const {
    if (driven_steps(the_vehicle)) {
        driven_steps.set(the_vehicle, 0);
        begin(the_vehicle, walker::LEGS, walker::GETS_UP, STANDS_AGAIN, BACKWARDS);
    }
    if (moves(the_vehicle, walker::LEGS) == walker::GETS_UP && frame(the_vehicle, walker::LEGS) == first_frame(walker::GETS_UP))
        begin(the_vehicle, walker::LEGS, walker::CROUCHES, GOES_ON, FORWARDS);
}

}  // namespace vehicles_ours
