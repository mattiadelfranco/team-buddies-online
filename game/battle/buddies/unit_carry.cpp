// unit_carry.cpp - the rewrite's units family: where what a unit carries is, where it would come down, and where the unit is
// that it holds up.
#include "game/battle/crates/big_pad_routines.h"
#include "game/battle/memory/game_records.h"
#include "game/battle/weapons/shots.h"
#include "game/battle/teams/teams.h"
#include "game/battle/memory/stack_room.h"
#include "units.h"
#include <algorithm>

namespace {

const u32 ROUTINE_POSE_OF_BONE = ra(0x800ADED8u);    // (a pose file, a frame, -> its angles and place, which bone)
const u32 ROUTINE_PUT_DOWN_AT = ra(0x800ABA10u);     // (a unit, -> the place its load would come down at)
const u32 ROUTINE_SQUARE_PLACE = ra(0x800E939Cu);    // (a stacking pad, -> the middle of one of its squares, which)
const u32 ROUTINE_HANDS_OVERHEAD = ra(0x80059784u);  // (a unit): with its load up over its head, its hands are there at once
const u32 ROUTINE_FIND_CLIP = ra(0x80095F4Cu);       // (a unit's moves, a place, a category) -> the clip there
const u32 ROUTINE_BODY_RADIUS = ra(0x80081428u);     // (a body)
const u32 POSE_FILES = ra(0x800BFFECu);              // -> each pose file in memory

constexpr s32 AHEAD = 170;                           // how far in front of it, besides where its hands are
constexpr u32 FIRST_ARM_BONE = 5, SECOND_ARM_BONE = 7, BONES = 9;   // the arms and all that hangs from them

Space place_at(u32 record) { return {position::x(record), position::y(record), position::z(record)}; }

// Where a hand is in a frame of a file of poses, before the unit is turned; the console reads it from the file
Space hand_in_pose(CPU* c, u32 buddy, u32 hand, u32 file_number, u32 frame) {
    constexpr u32 PLACE = 8, ANSWER = 16;            // of what ROUTINE_POSE_OF_BONE writes
    const StackRoom answer(c, ANSWER);
    c->r[6] = answer.address();
    c->r[7] = unit::striking_bones(buddy, hand);
    call_game(c, ROUTINE_POSE_OF_BONE, mem_read32(POSE_FILES + 4 * file_number), frame);
    return place_at(answer.at(PLACE));
}

s32 half_way(s32 from, s32 to) { return (s16)(from + ((s16)(to - from) >> 1)); }

Space middle_in_pose(CPU* c, u32 buddy, u32 file_number, u32 frame) {
    const Space first = hand_in_pose(c, buddy, 0, file_number, frame), second = hand_in_pose(c, buddy, 1, file_number, frame);
    return {half_way(second.x, first.x), half_way(second.y, first.y), half_way(second.z, first.z)};
}

Space shown_hand(u32 buddy, u32 hand) { return place_at(unit::hands(buddy, hand) + unit::POSITION); }

Space middle_of_shown_hands(u32 buddy) {
    const Space first = shown_hand(buddy, 0), second = shown_hand(buddy, 1);
    const auto half = [](s32 from, s32 to) { return (s16)(from + ((s16)map_sub16((u32)to, (u32)from) >> 1)); };   // on a big map these could overflow
    return {half(second.x, first.x), half(second.y, first.y), half(second.z, first.z)};
}

bool is_in_a_move(u32 buddy) {
    return unit::busy(buddy, unit::UPPER) && (unit::clip(buddy, unit::UPPER) || unit::walk(buddy, unit::UPPER));
}

u32 pose_file_of_move(u32 buddy) {
    const u32 its_clip = unit::clip(buddy, unit::UPPER);
    return its_clip ? clip::poses(its_clip) : gait::poses(unit::walk(buddy, unit::UPPER));
}

u32 frame_of_move(u32 buddy) { return (u16)unit::frame(buddy, unit::UPPER); }

Space between_hands(CPU* c, u32 buddy) {
    return is_in_a_move(buddy) ? middle_in_pose(c, buddy, pose_file_of_move(buddy), frame_of_move(buddy)) : middle_of_shown_hands(buddy);
}

// Out of a move the game takes the other hand than in one
Space in_one_hand(CPU* c, u32 buddy) {
    return is_in_a_move(buddy) ? hand_in_pose(c, buddy, 0, pose_file_of_move(buddy), frame_of_move(buddy)) : shown_hand(buddy, 1);
}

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

// ---------------------------------------------------------------- a unit it holds up
// While its arms do something else that unit stays where they are as it holds a load over its head
Space middle_of_holding_hands(CPU* c, u32 buddy) {
    constexpr u32 LAST_LADEN = 7;                    // in the chain of those moves
    if (!unit::busy(buddy, unit::UPPER)) return middle_of_shown_hands(buddy);
    c->r[6] = moveset::LADEN;
    c->r[7] = 0;
    const u32 its_clip = call_game(c, ROUTINE_FIND_CLIP, unit_type::moves(unit::type(buddy)), LAST_LADEN);
    return middle_in_pose(c, buddy, clip::poses(its_clip), (u16)clip::first(its_clip));
}

// Between its holder's hands, and as far ahead of them as that one is wide
void hold_between_hands(u32 holder, u32 held, Space hands, s32 width) {
    const Flat facing = direction_at((u32)unit::facing(holder));
    unit::x.set(held, (s16)(clamp_16(unit::x(holder) + ((facing.z * hands.x + facing.x * hands.z) >> 12)) + (product(facing.x, width) >> 12)));
    unit::y.set(held, (s16)clamp_16(unit::y(holder) + hands.y));
    unit::z.set(held, (s16)(clamp_16(unit::z(holder) + ((facing.z * hands.z - facing.x * hands.x) >> 12)) + (product(facing.z, width) >> 12)));
    mem_write32(held + unit::ANGLES, mem_read32(holder + unit::ANGLES));
    mem_write32(held + unit::ANGLES + 4, mem_read32(holder + unit::ANGLES + 4));
}

// How far back both have to go when the held one would be beyond the edge in its holder's next step
s32 way_back(s32 speed, bool beyond_far_edge) {
    constexpr s32 LEAST = 64;
    const s32 step = speed >> 6, back = speed > 0 ? std::max(step, LEAST) : std::min(step, -LEAST);
    return beyond_far_edge && back < 0 ? -back : back;
}

struct Edges { s32 least, most; };

// Along x or along z: keeps the held one inside -> whether it already was
bool keep_inside(u32 holder, u32 held, const Field<s16>& place, const Field<s16>& speed, s32 next, Edges edges) {
    if (edges.least < next && next < edges.most) return true;
    const s32 back = way_back(speed(holder), next >= edges.most);
    speed.set(holder, (s16)-speed(holder));
    place.set(holder, (s16)(place(holder) - back));
    place.set(held, (s16)(place(held) - back));
    return false;
}

// ---------------------------------------------------------------- where its load would come down
const u32 ROUTINE_EDGE_AT = ra(0x80080F24u);         // (a body, an angle) -> how far its edge is from its middle that way
const u32 ROUTINE_GROUND_HEIGHT = ra(0x800AB6B0u);   // (-> a place)
const u32 WEST = ra(0x800C04FCu), NORTH = ra(0x800C0504u), EAST = ra(0x800C0510u), SOUTH = ra(0x800C0518u);   // the edges of the map
constexpr s32 SQUARE = 256, HALF_SQUARE = SQUARE / 2, BY_PAD = SQUARE / 4, NEARER_ON_PAD = SQUARE / 4;
constexpr s32 OVER_GROUND = 512;

struct OnGround { s32 x, z; };
OnGround place_on_ground(u32 place) { return {position::x(place), position::z(place)}; }
void put_at(u32 place, OnGround at) {
    position::x.set(place, (s16)at.x);
    position::z.set(place, (s16)at.z);
}
s32 middle_of_square(s32 at) { return (at | HALF_SQUARE) & -HALF_SQUARE; }

OnGround in_front_of(u32 buddy, s32 ahead) {
    const s32 angle = unit::facing(buddy);
    return {(s16)(unit::x(buddy) + (shots::sine(angle) * ahead >> 12)), (s16)(unit::z(buddy) + (shots::cosine(angle) * ahead >> 12))};
}

bool is_by_pad(OnGround at, u32 its_pad) {
    const auto is_by = [](s32 place, s32 begins, s32 size) { return begins - BY_PAD < place && place < begins + size + BY_PAD; };
    return is_by(at.x, pad::x(its_pad), (u16)pad::width(its_pad)) && is_by(at.z, pad::z(its_pad), (u16)pad::depth(its_pad));
}

// The game's own pads are two squares wide and deep
OnGround square_of_pad(u32 its_pad, OnGround by) {
    const auto middle_by = [](s32 place, s32 begins, s32 size) {
        return begins + size / 2 < place ? begins + size - HALF_SQUARE : begins + HALF_SQUARE;
    };
    return {middle_by(by.x, pad::x(its_pad), (u16)pad::width(its_pad)), middle_by(by.z, pad::z(its_pad), (u16)pad::depth(its_pad))};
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
void unit_place_load(CPU* c) {
    hide_load_while_looking(c->r[4]);
    hold_load(c, c->r[4], IN_BOTH_HANDS);
}

// ENG 800ABA10 (unit, -> where to write it): the place where what it carries would come down if it put it down now. That is the
// middle of a square of 256, in front of it or, by its team's pad, the pad's one that is nearest to there
void unit_place_to_put_down(CPU* c) {
    const u32 buddy = c->r[4], answer = c->r[5];
    const s32 ahead = (s16)(call_game(c, ROUTINE_EDGE_AT, buddy + thing::BODY, 0) + SQUARE);
    put_at(answer, in_front_of(buddy, ahead));
    if (!big_pad_put_down(buddy, ahead, answer))     // the port's: a pad of 3 x 3 squares
        if (const u32 its_pad = team::pad(unit::team(buddy)); its_pad && is_by_pad(place_on_ground(answer), its_pad))
            put_at(answer, square_of_pad(its_pad, in_front_of(buddy, ahead - NEARER_ON_PAD)));

    const auto kept_between = [](s32 at, u32 least, u32 most) {
        if (at <= (s16)mem_read16(least)) return (s16)mem_read16(least) + HALF_SQUARE;
        return at < (s16)mem_read16(most) ? at : (s16)mem_read16(most) - HALF_SQUARE;
    };
    const OnGround at = place_on_ground(answer), on_map = {kept_between(at.x, WEST, EAST), kept_between(at.z, NORTH, SOUTH)};
    put_at(answer, on_map);
    u32 x = (u32)middle_of_square(on_map.x), z = (u32)middle_of_square(on_map.z);
    big_pad_settle(answer, x, z);                    // the port's again
    put_at(answer, {(s32)x, (s32)z});
    position::y.set(answer, (s16)(call_game(c, ROUTINE_GROUND_HEIGHT, answer) - OVER_GROUND));
}

// ENG 8005A31C (unit, a square of its team's pad) -> 1: put down now, what it carries would come down on that square
u32 unit_is_at_square(CPU* c) {
    const u32 buddy = c->r[4], square = c->r[5];
    c->r[29] -= 2 * position::SIZE;
    const u32 down_at = c->r[29], middle = down_at + position::SIZE;
    call_game(c, ROUTINE_PUT_DOWN_AT, buddy, down_at);
    c->r[6] = square;
    call_game(c, ROUTINE_SQUARE_PLACE, team::pad(unit::team(buddy)), middle);
    const bool is_there = position::x(down_at) == position::x(middle) && position::z(down_at) == position::z(middle);
    c->r[29] += 2 * position::SIZE;
    return is_there;
}

// ENG 8006319C (unit): the unit it holds up, if any, goes along with its hands. At the edge of the battlefield both are sent back
void unit_hold_up(CPU* c) {
    const u32 buddy = c->r[4], held = unit::grabbed(buddy);
    if (!held) return;
    if (unit::state_flags(held) & unit::GONE) {
        grab(c, buddy, 0);
        return;
    }
    const s32 width = (s32)call_game(c, ROUTINE_BODY_RADIUS, buddy + unit::BODY) * 2;
    hold_between_hands(buddy, held, middle_of_holding_hands(c, buddy), width);

    const s32 next_x = (s16)(unit::x(held) + (unit::speed_x(buddy) >> 6)), next_z = (s16)(unit::z(held) + (unit::speed_z(buddy) >> 6));
    const bool inside_x = keep_inside(buddy, held, unit::x, unit::speed_x, next_x, {position::x(MAP_LEAST), position::x(MAP_MOST)});
    const bool inside_z = keep_inside(buddy, held, unit::z, unit::speed_z, next_z, {position::z(MAP_LEAST), position::z(MAP_MOST)});
    if (!inside_x || !inside_z) show_edge_glow(c, next_x, unit::y(buddy), next_z);
}
