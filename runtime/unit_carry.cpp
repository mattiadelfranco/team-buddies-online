// unit_carry.cpp - the rewrite's units family: where what a unit carries is, and where it would come down.
#include "game_records.h"
#include "stack_room.h"
#include "units.h"

namespace {

const u32 ROUTINE_POSE_OF_BONE = ra(0x800ADED8u);    // (a pose file, a frame, -> its angles and place, which bone)
const u32 ROUTINE_PUT_DOWN_AT = ra(0x800ABA10u);     // (a unit, -> the place its load would come down at)
const u32 ROUTINE_SQUARE_PLACE = ra(0x800E939Cu);    // (a stacking pad, -> the middle of one of its squares, which)
const u32 ROUTINE_HANDS_OVERHEAD = ra(0x80059784u);  // (a unit): with its load up over its head, its hands are there at once
const u32 POSE_FILES = ra(0x800BFFECu);              // -> each pose file in memory

constexpr s32 AHEAD = 170;                           // how far in front of it, besides where its hands are
constexpr u32 FIRST_ARM_BONE = 5, SECOND_ARM_BONE = 7, BONES = 9;   // the arms and all that hangs from them

struct Hands { Space first, second; };

bool is_in_a_move(u32 buddy) {
    return unit::busy(buddy, unit::UPPER) && (unit::clip(buddy, unit::UPPER) || unit::walk(buddy, unit::UPPER));
}

u32 pose_file_of_move(u32 buddy) {
    const u32 its_clip = unit::clip(buddy, unit::UPPER);
    return mem_read32(POSE_FILES + 4 * (its_clip ? clip::poses(its_clip) : gait::poses(unit::walk(buddy, unit::UPPER))));
}

Space place_at(u32 record) { return {position::x(record), position::y(record), position::z(record)}; }

// Where a hand is in the frame its upper part shows, before the unit is turned; the console reads it from the file
Space hand_in_pose(CPU* c, u32 buddy, u32 hand) {
    constexpr u32 PLACE = 8, ANSWER = 16;            // of what ROUTINE_POSE_OF_BONE writes
    const StackRoom answer(c, ANSWER);
    c->r[6] = answer.address();
    c->r[7] = unit::striking_bones(buddy, hand);
    call_game(c, ROUTINE_POSE_OF_BONE, pose_file_of_move(buddy), (u16)unit::frame(buddy, unit::UPPER));
    return place_at(answer.at(PLACE));
}

Space hand_at_rest(u32 buddy, u32 hand) { return place_at(unit::hands(buddy, hand) + unit::POSITION); }

s32 half_way(s32 from, s32 to) { return (s16)(from + ((s16)(to - from) >> 1)); }

Space between_hands(CPU* c, u32 buddy) {
    if (is_in_a_move(buddy)) {
        const Hands hands = {hand_in_pose(c, buddy, 0), hand_in_pose(c, buddy, 1)};
        return {half_way(hands.second.x, hands.first.x), half_way(hands.second.y, hands.first.y), half_way(hands.second.z, hands.first.z)};
    }
    const Space first = hand_at_rest(buddy, 0), second = hand_at_rest(buddy, 1);
    const auto half = [](s32 from, s32 to) { return (s16)(from + ((s16)map_sub16((u32)to, (u32)from) >> 1)); };   // on a big map these could overflow
    return {half(second.x, first.x), half(second.y, first.y), half(second.z, first.z)};
}

// At rest the game takes the other hand than in a move
Space in_one_hand(CPU* c, u32 buddy) { return is_in_a_move(buddy) ? hand_in_pose(c, buddy, 0) : hand_at_rest(buddy, 1); }

void move_by(u32 thing, Space way) {
    unit::x.set(thing, (s16)(unit::x(thing) + way.x));
    unit::y.set(thing, (s16)(unit::y(thing) + way.y));
    unit::z.set(thing, (s16)(unit::z(thing) + way.z));
}

// Over its team's pad its load is held where it would come down, and its arms are drawn that far away from where their pose has them
void leave_behind(u32 buddy, u32 load, u32 first_arm_bone) {
    const Space before = place_at(buddy + unit::CARRIED_AT);
    const Space way = {(s16)(before.x - unit::x(load)), (s16)(before.y - unit::y(load)), (s16)(before.z - unit::z(load))};
    position::first_half.set(load + unit::POSITION, position::first_half(buddy + unit::CARRIED_AT));
    position::second_half.set(load + unit::POSITION, position::second_half(buddy + unit::CARRIED_AT));
    const Space own_way = turned(way, direction_at((u32)-unit::facing(buddy)));
    const s32 parts[] = {own_way.x, own_way.y, own_way.z};
    for (u32 number = first_arm_bone; number < BONES; number++) {
        const u32 its_bone = figure::bones(unit::skeleton(buddy)) + number * bone::SIZE;
        for (u32 i = 0; i < 3; i++) bone::place.set(its_bone, i, bone::place(its_bone, i) + parts[i]);
    }
}

}  // namespace

void hide_load_while_looking(u32 buddy) {
    const u32 load = unit::carries(buddy);
    const u32 flags = unit::body_flags(load);        // SHOWN is the same bit for all that can be carried
    unit::body_flags.set(load, unit::state_flags(buddy) & unit::LOOKS_ABOUT ? flags & ~weapon::SHOWN : flags | weapon::SHOWN);
}

void hold_load(CPU* c, u32 buddy, LoadGrip grip) {
    const u32 load = unit::carries(buddy);
    call_game(c, ROUTINE_HANDS_OVERHEAD, buddy);
    const Flat facing = direction_at((u32)unit::facing(buddy));
    const Space hands = turned(grip == IN_BOTH_HANDS ? between_hands(c, buddy) : in_one_hand(c, buddy), facing);

    position::first_half.set(load + unit::POSITION, position::first_half(buddy + unit::POSITION));
    position::second_half.set(load + unit::POSITION, position::second_half(buddy + unit::POSITION));
    move_by(load, {facing.x * AHEAD >> 12, 0, facing.z * AHEAD >> 12});
    move_by(load, hands);
    mem_write32(load + unit::ANGLES, mem_read32(buddy + unit::ANGLES));
    mem_write32(load + unit::ANGLES + 4, mem_read32(buddy + unit::ANGLES + 4));
    const u32 before = buddy + unit::CARRIED_AT;
    if (position::first_half(before) || position::z(before)) leave_behind(buddy, load, grip == IN_BOTH_HANDS ? FIRST_ARM_BONE : SECOND_ARM_BONE);
}

// ---------------------------------------------------------------- the routines
// ENG 80061BE8 (unit that carries something): puts that between its hands, turned as it is
bool unit_place_load(CPU* c) {
    hide_load_while_looking(c->r[4]);
    hold_load(c, c->r[4], IN_BOTH_HANDS);
    return true;
}

// ENG 8005A31C (unit, a square of its team's pad) -> 1: put down now, what it carries would come down on that square
bool unit_is_at_square(CPU* c) {
    const u32 buddy = c->r[4], square = c->r[5];
    c->r[29] -= 2 * position::SIZE;
    const u32 down_at = c->r[29], middle = down_at + position::SIZE;
    call_game(c, ROUTINE_PUT_DOWN_AT, buddy, down_at);
    c->r[6] = square;
    call_game(c, ROUTINE_SQUARE_PLACE, team::pad(unit::team(buddy)), middle);
    const bool is_there = position::x(down_at) == position::x(middle) && position::z(down_at) == position::z(middle);
    c->r[29] += 2 * position::SIZE;
    c->r[2] = is_there;
    return true;
}
