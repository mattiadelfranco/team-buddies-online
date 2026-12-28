// unit_burst.cpp - the rewrite's units family: the last moment of a unit. A Buddy bursts and its hands fly away
// (unit_dying.cpp has the steps before and after); whatever else walks falls down and is gone in a burst of debris.
#include "game/battle/memory/game_records.h"
#include "game/battle/memory/stack_room.h"
#include "units.h"

namespace {

// ---------------------------------------------------------------- the game's routines and places used here
const u32 ROUTINE_TAKE_PLACE = ra(0x80106E34u);      // () -> a free place of the list of shots
const u32 ROUTINE_MAKE_SHOT = ra(0x8010779Cu);       // (that place, 1: the battle is to know of it) -> the shot
const u32 ROUTINE_SEND_OFF = ra(0x8010C12Cu);        // (a shot, -> its direction, how fast)
const u32 ROUTINE_TIE = ra(0x80074B30u);             // (who points, at what): it learns when that is gone
const u32 ROUTINE_WARM_STEP = ra(0x80076214u);       // (a thing): its warmth goes on towards that of the place it is in
const u32 ROUTINE_SOUND = ra(0x800402E0u);           // (which, -> where, how loud)
const u32 ROUTINE_NEW_EFFECT = ra(0x80084314u);      // () -> the record of a new effect, 0 when there are too many
const u32 ROUTINE_MAKE_SPARK = ra(0x80086F1Cu);      // (an effect, -> where, -> how it moves, its size) -> the same, 0 none
const u32 ROUTINE_RANDOM = ra(0x80020984u);
const u32 LIST_OF_SHOTS = ra(0x801198F8u);           // (game_list)
const u32 TYPE_OF_FLYING_HAND = ra(0x80119918u);     // a shot_type that no file has
const u32 TEAM_COLOURS = ra(0x800BCAA8u);            // a word for each colour of a team
const u32 COLOURS_OF_TYPES = ra(0x800B28F0u);        // and for each type of unit

// ---------------------------------------------------------------- the game's numbers
constexpr u32 HANDS = 2, HAND_SPEED = 128;
constexpr u32 ANGLE_OF_HANDS = 1234;                 // how steeply they fly, from straight up
constexpr u32 PIECES = 15, PIECES_OF_ICE = 40;
constexpr s32 WIDTH_OF_DEBRIS = 384;                 // so far from the middle it begins, and up to so far down
constexpr u8 PIECE_OF_BODY = 87;                     // of seen_effect::look
constexpr u32 SOUND_OF_END = 2;

// A number by chance; `power_of_two` is how many there are
s32 random_below(CPU* c, u32 power_of_two) { return (s32)(call_game(c, ROUTINE_RANDOM) & (power_of_two - 1)); }

u32 ending_of(u32 buddy) { return unit::effect_flags(buddy) & unit::ENDING; }

// ---------------------------------------------------------------- debris
void write_place(u32 at, Space place) {
    position::x.set(at, (s16)place.x);
    position::y.set(at, (s16)place.y);
    position::z.set(at, (s16)place.z);
}

// One piece that flies this way -> it, 0 when there are too many effects
u32 throw_piece(CPU* c, Space from, Space speed) {
    constexpr s32 SMALLEST = 150;
    const StackRoom room(c, 2 * position::SIZE);
    const u32 place = room.address(), way = room.at(position::SIZE);
    write_place(place, from);
    write_place(way, speed);
    const u32 effect = call_game(c, ROUTINE_NEW_EFFECT);
    const s32 size = SMALLEST + random_below(c, 64);
    c->r[6] = way;
    c->r[7] = (u32)size;
    return call_game(c, ROUTINE_MAKE_SPARK, effect, place);
}

// Splinters fly every way. The game wants them to begin anywhere within the body, but that has no size any more: two of the
// numbers it draws for each are of no use
void throw_splinters(CPU* c, Space middle) {
    for (u32 i = 0; i < PIECES_OF_ICE; i++) {
        const Flat way = direction_at((u32)random_below(c, ANGLE_MASK + 1));
        call_game(c, ROUTINE_RANDOM);
        call_game(c, ROUTINE_RANDOM);
        const s32 speed = random_below(c, 64), upwards = 15 + random_below(c, 64);
        throw_piece(c, middle, {speed * way.x >> 12, -upwards, speed * way.z >> 12});
    }
}

// Pieces of the body in its colour, from a ring round its lower end
void throw_debris(CPU* c, Space lower_end, u32 colour) {
    constexpr u32 HALF_AS_BRIGHT = 0x7F7F7F;
    for (u32 i = 0; i < PIECES; i++) {
        const Flat way = direction_at((u32)random_below(c, ANGLE_MASK + 1));
        const s32 down = random_below(c, 4096) * WIDTH_OF_DEBRIS >> 12;
        const Space from = {lower_end.x + (WIDTH_OF_DEBRIS * way.x >> 12), lower_end.y + down, lower_end.z + (WIDTH_OF_DEBRIS * way.z >> 12)};
        s32 speed = random_below(c, 64);
        speed += random_below(c, 64);
        const s32 upwards = 15 + random_below(c, 128);
        const u32 piece = throw_piece(c, from, {speed * way.x >> 12, -upwards, speed * way.z >> 12});
        if (!piece) continue;
        seen_effect::primitive.set(piece, (u8)(seen_effect::primitive(piece) & ~seen_effect::SEE_THROUGH));
        seen_effect::colour.set(piece, colour >> 1 & HALF_AS_BRIGHT);
        seen_effect::look.set(piece, PIECE_OF_BODY);
    }
}

constexpr u32 SOOT_BLACK = 0;
u32 colour_of_debris(u32 buddy, u32 its_own) { return ending_of(buddy) == unit::BURNT ? SOOT_BLACK : its_own; }

Space lower_end_of(u32 its_body) {
    const s32 x = body::x(its_body), y = body::y(its_body), z = body::z(its_body);
    switch (body::shape(its_body)) {
    case body::BALL: return {x, y + body::radius(its_body), z};
    case body::PILLAR: return {x, y + body::pillar_height(its_body) / 2, z};
    case body::BOX: return {x, y + body::box_height(its_body) / 2, z};
    case body::NONE: return {x, y, z};
    }
    return {x, 0, z};
}

// ---------------------------------------------------------------- the hands
// Nothing touches it from now on
void lose_body(u32 its_body) {
    body::shape.set(its_body, body::PILLAR);
    body::radius.set(its_body, 0);
    body::radius_squared.set(its_body, 0);
    body::pillar_height.set(its_body, 0);
}

Space place_of_hand(u32 buddy, u32 hand) {
    const u32 its_bone = figure::bones(unit::skeleton(buddy)) + unit::striking_bones(buddy, hand) * bone::SIZE;
    const s32 way[] = {(s16)bone::place(its_bone, 0), (s16)bone::place(its_bone, 1), (s16)bone::place(its_bone, 2)};
    const auto along = [&](u32 row) {                // the unit's own axes, turned as it is
        s32 sum = 0;
        for (u32 i = 0; i < 3; i++) sum += unit::turned(buddy, row * 3 + i) * way[i];
        return sum >> 12;
    };
    return {unit::x(buddy) + along(0), unit::y(buddy) + along(1), unit::z(buddy) + along(2)};
}

// It flies as a shot does that no one sees: what is drawn is the unit's own hand, which goes where that is
void let_hand_fly(CPU* c, u32 buddy, u32 hand, Space direction) {
    const bool has_room = game_list::used(LIST_OF_SHOTS) < shots_most();
    const u32 flying = has_room ? call_game(c, ROUTINE_MAKE_SHOT, call_game(c, ROUTINE_TAKE_PLACE), 1) : 0;
    unit::lost_hands.set(buddy, hand, flying);
    if (!flying) return;
    c->r[6] = buddy;
    call_own(c, flying, own_routine::FIRE, TYPE_OF_FLYING_HAND);
    const StackRoom way(c, position::SIZE);
    write_place(way.address(), direction);
    c->r[6] = HAND_SPEED;
    call_game(c, ROUTINE_SEND_OFF, flying, way.address());
    shot::body_flags.set(flying, shot::body_flags(flying) & ~shot::SHOWN);
    call_game(c, ROUTINE_TIE, buddy, flying);
    write_place(flying + unit::POSITION, place_of_hand(buddy, hand));
}

// One to each side of it, and up
void let_hands_fly(CPU* c, u32 buddy) {
    const Flat facing = direction_at((u32)unit::facing(buddy)), steep = direction_at(ANGLE_OF_HANDS);
    const s32 x = facing.z * steep.x >> 12, z = -(facing.x * steep.x) >> 12;
    let_hand_fly(c, buddy, 0, {x, steep.z, z});
    let_hand_fly(c, buddy, 1, {-x, steep.z, -z});
}

// ---------------------------------------------------------------- a Buddy
void drop_load(CPU* c, u32 buddy) {
    constexpr u32 PACE = 64;
    constexpr s32 UPWARDS = -64;
    if (!unit::carries(buddy)) return;
    fling_carried(c, buddy, PACE, UPWARDS);
    unit::carries.set(buddy, 0);
}

// Its dying steps count the frames of a move, so it needs one
void be_in_a_move(u32 buddy) {
    if (unit::busy(buddy, unit::UPPER)) return;
    unit::busy.set(buddy, unit::UPPER, activity::IDLE);
    unit::frame.set(buddy, unit::UPPER, 0);
    unit::frame.set(buddy, unit::LEGS, 0);
}

void burst(CPU* c, u32 buddy) {
    const u32 its_body = buddy + unit::BODY;
    unit::state_flags.set(buddy, unit::state_flags(buddy) | unit::DYING);
    lose_body(its_body);
    be_in_a_move(buddy);
    let_hands_fly(c, buddy);
    unit::blink_steps.set(buddy, 0);                 // from now on they count its dying steps
    drop_load(c, buddy);
    const Space middle = {body::x(its_body), body::y(its_body), body::z(its_body)};
    switch (ending_of(buddy)) {
    case unit::UNSEEN: return;
    case unit::IN_PIECES: return throw_splinters(c, middle);
    }
    throw_debris(c, middle, colour_of_debris(buddy, mem_read32(TEAM_COLOURS + 4 * team::colour(unit::team(buddy)))));
}

// ---------------------------------------------------------------- what else walks
bool still_falls(u32 buddy, u32 its_fall) {
    return its_fall && unit::clip(buddy, unit::UPPER) == its_fall && unit::frame(buddy, unit::UPPER) < (u16)clip::last(its_fall);
}

void fall_and_vanish(CPU* c, u32 buddy) {
    constexpr u32 LIGHT = 3, SIZE_OF_LIGHT = 256;
    call_own(c, buddy, own_routine::NO_PUSH);
    unit::speed_z.set(buddy, 0);
    unit::speed_x.set(buddy, 0);
    unit::pace.set(buddy, 0);
    const u32 its_fall = find_clip(unit_type::moves(unit::type(buddy)), 0, moveset::DEATH);
    call_game(c, ROUTINE_WARM_STEP, buddy);
    if (still_falls(buddy, its_fall)) return;
    unit::state_flags.set(buddy, unit::state_flags(buddy) | unit::REMOVED);
    c->r[6] = LOUDEST;
    call_game(c, ROUTINE_SOUND, SOUND_OF_END, buddy + unit::POSITION);
    show_burst_of_light(c, buddy + unit::BODY + body::POSITION, LIGHT, SIZE_OF_LIGHT);
    const u32 its_colour = mem_read32(COLOURS_OF_TYPES + 4 * unit_type::number(unit::type(buddy)));
    throw_debris(c, lower_end_of(buddy + unit::BODY), colour_of_debris(buddy, its_colour));
}

}  // namespace

// ---------------------------------------------------------------- the routines
// ENG 80064678 (unit): it bursts, in the way its effect_flags say (unit::ENDING)
void unit_burst(CPU* c) {
    burst(c, c->r[4]);
}

// ENG 8005CD88 (a unit that is dying, no Buddy): one step of it, until it lies there
void unit_fall_step(CPU* c) {
    fall_and_vanish(c, c->r[4]);
}
