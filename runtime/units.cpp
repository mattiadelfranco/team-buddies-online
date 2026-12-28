// units.cpp - the rewrite's units family (rec.h, OURS_UNITS; TB_OURS=units): how a Buddy, or any other unit on foot,
// moves. The game's records stay as they are: every routine here leaves in RAM what the game's own leaves there.
//
// How a unit moves. Its type says how fast it is, the ground under it how well its feet hold. Whoever steers it, a pad
// or the computer, writes a direction. A routine here turns that into the way it walks and a push along it, and the
// unit's step then adds the push to its speed and the speed to its place.
//
// The game's numbers: 4096 angles to a turn; a share where 4096 is all of it; places in map units, 512 to a tile.
#include "psx.h"
#include "region.h"
#include "game_records.h"

namespace {

// ---------------------------------------------------------------- the ground
// The game's table of how the ground takes a unit: rows of four 16-bit numbers, copied into the unit as they are
// (unit::grip and the three after it).
const u32 FOOTINGS = ra(0x800BD918u);
constexpr u32 FOOTING_BYTES = 8;
enum FootingRow : u32 {
    FOOTING_GROUND = 0,       // nine rows by the kind of ground
    FOOTING_AIR = 8,          // the ninth kind is also how a unit moves while in the air
    FOOTING_ROCKET_BOOTS = 9, // these two power-ups have a row of their own, whatever is underfoot
    FOOTING_JET_PACK = 10
};
constexpr u32 GROUND_KINDS = 9, GROUND_KIND_MASK = 0x1F;
constexpr u32 GROUND_MUD = 3;       // the kind the Fishy power-up is quicker on
constexpr u32 FISHY_MOST_GRIP = 350;   // and on any other it slips

// the power-ups that change how a unit moves, by their number among the game's toys
constexpr s16 TOY_SPEED = 64, TOY_JET_PACK = 69, TOY_ROCKET_BOOTS = 70, TOY_PHREAK = 79, TOY_FISHY = 80, TOY_HEAVY_BOOTS = 81;

// ---------------------------------------------------------------- the game's routines and tables used here
const u32 SINE_AND_COSINE = ra(0x80014E9Cu);   // for each angle two 16-bit numbers, 4096 = 1
const u32 ROUTINE_ANGLE_OF = ra(0x80022E5Cu);  // (x, z) -> the angle of that direction
const u32 ROUTINE_GROUND_AT = ra(0x800AC6C4u); // (-> a place) -> the kind of ground there, with flags above it
constexpr s32 ANGLE_MASK = 0xFFF, HALF_TURN = 2048;
constexpr u32 STACK_FOR_CALL = 24;             // what a routine may use of its caller's stack, as the console's compiler left it

u32 call_game(CPU* c, u32 routine, u32 first, u32 second = 0) {
    c->r[4] = first;
    c->r[5] = second;
    c->r[29] -= STACK_FOR_CALL;
    rt_call(c, routine);
    c->r[29] += STACK_FOR_CALL;
    return c->r[2];
}

// The console keeps the low 32 bits of a product, and some of these overflow on purpose or not: the same here.
s32 product(s32 a, s32 b) { return (s32)((u32)a * (u32)b); }

// ---------------------------------------------------------------- what the routines share
// One step of a turn towards an angle the short way round, `most` at a time. Near enough it is the wanted angle.
s32 turn_towards(s32 angle, s32 wanted, s32 most) {
    const s32 difference = wanted - angle;
    const s32 distance = difference < 0 ? -difference : difference;
    if (distance <= most) return wanted;
    const bool upwards = difference >= 0 ? difference < HALF_TURN : difference < -HALF_TURN;
    return (angle + (upwards ? most : -most)) & ANGLE_MASK;
}

s32 steered_angle(CPU* c, u32 buddy) {
    const u32 angle = call_game(c, ROUTINE_ANGLE_OF, (u32)(s32)unit::walk_x(buddy), (u32)(s32)unit::walk_z(buddy));
    return (s32)angle & ANGLE_MASK;
}

// A unit gets a push only the way it already moves, or from rest: one that still moves against the direction it is
// steered in must brake first, which its step does.
void set_push(u32 buddy) {
    const u32 way = SINE_AND_COSINE + (unit::walk_angle(buddy) & ANGLE_MASK) * 4;
    const s32 sine = (s16)mem_read16(way), cosine = (s16)mem_read16(way + 2);
    const s32 along = product(unit::speed_x(buddy), sine) + product(unit::speed_z(buddy), cosine);
    const bool against = (s32)((u32)along << 4) < 0;   // the game looks at the sign after this shift: great speeds overflow
    if (against) {
        unit::push.set(buddy, 0);
        return;
    }
    const s32 held = product(unit_type::push(unit::type(buddy)), unit::grip(buddy));
    const s32 share = (s32)((u32)held << 10) >> 16;    // the grip as a share of 64, kept to 16 bits
    unit::push.set(buddy, (u32)(product(share, unit::push_share(buddy)) >> 12));
}

// Notes the kind of ground under a unit; one the game has no numbers for counts as plain ground
u32 note_ground(CPU* c, u32 buddy) {
    u32 kind = call_game(c, ROUTINE_GROUND_AT, unit::x.at(buddy)) & GROUND_KIND_MASK;
    if (kind >= GROUND_KINDS) kind = 0;
    unit::ground.set(buddy, kind);
    return kind;
}

void take_footing(u32 buddy, u32 row) {
    const u32 footing = FOOTINGS + row * FOOTING_BYTES;
    unit::grip.set(buddy, mem_read16(footing));
    unit::push_share.set(buddy, mem_read16(footing + 2));
    unit::brake_share.set(buddy, mem_read16(footing + 4));
    unit::top_share.set(buddy, mem_read16(footing + 6));
}

// What a unit's hands let it run at
u32 speed_by_hands(u32 buddy) {
    const u32 type = unit::type(buddy);
    const u32 carried = unit::carries(buddy);
    if (carried) return crate::flags(carried) & crate::HEAVY ? unit_type::top_speed_heavy(type) : unit_type::top_speed_carrying(type);
    if (unit::grabbed(buddy)) return unit_type::top_speed_carrying(type);
    const u32 speed = unit_type::top_speed(type);
    return unit::state_flags(buddy) & unit::QUICK ? (u16)(speed * 5 / 4) : speed;
}

}  // namespace

// ---------------------------------------------------------------- the routines
// ENG 800546F8 (unit) -> 1 if it carries a crate
bool unit_carries(CPU* c) {
    const u32 buddy = c->r[4];
    c->r[2] = unit::carries(buddy) != 0;
    return true;
}

// ENG 80054704 (unit) -> how fast it may run, before the ground has its say
bool unit_top_speed(CPU* c) {
    const u32 buddy = c->r[4];
    u32 speed = speed_by_hands(buddy);
    if (unit::buttons_held(buddy) & unit::WALK_SLOWLY) speed /= 2;
    const s16 toy = (s16)powerup_slot(buddy, TOY_SPEED, TOY_PHREAK);
    if (toy == TOY_SPEED) speed = (u16)(speed * 2);
    else if (toy == TOY_PHREAK) speed = (u16)(speed + speed / 2);
    c->r[2] = powerup_speed(buddy, speed);
    return true;
}

// ENG 800574C4 (unit): how the ground takes a unit that stands on it, and what its power-up makes of that
bool unit_footing_on_ground(CPU* c) {
    const u32 buddy = c->r[4];
    const u32 kind = note_ground(c, buddy);
    const bool rocket_boots = (s16)powerup_slot(buddy, TOY_ROCKET_BOOTS) == TOY_ROCKET_BOOTS;
    take_footing(buddy, rocket_boots ? (u32)FOOTING_ROCKET_BOOTS : FOOTING_GROUND + kind);

    const u32 grip = unit::grip(buddy), top = unit::top_share(buddy);
    switch ((s16)powerup_slot(buddy, TOY_SPEED, TOY_FISHY, TOY_HEAVY_BOOTS)) {
    case TOY_SPEED:          // twice as fast (unit_top_speed), so half the grip keeps it as nimble as before
        unit::grip.set(buddy, grip / 2);
        break;
    case TOY_FISHY:
        if (kind == GROUND_MUD) unit::top_share.set(buddy, top + top / 2);
        else if (grip > FISHY_MOST_GRIP) unit::grip.set(buddy, FISHY_MOST_GRIP);
        break;
    case TOY_HEAVY_BOOTS:
        unit::top_share.set(buddy, top / 2);
        break;
    }
    return true;
}

// ENG 800575D8 (unit): the same for a unit in the air
bool unit_footing_in_air(CPU* c) {
    const u32 buddy = c->r[4];
    note_ground(c, buddy);
    const s16 toy = (s16)powerup_slot(buddy, TOY_ROCKET_BOOTS, TOY_JET_PACK);
    const FootingRow row = toy == TOY_ROCKET_BOOTS ? FOOTING_ROCKET_BOOTS : toy == TOY_JET_PACK ? FOOTING_JET_PACK : FOOTING_AIR;
    take_footing(buddy, row);
    return true;
}

// ENG 8005AFAC (unit): nobody steers it, so nothing pushes it
bool unit_no_push(CPU* c) {
    const u32 buddy = c->r[4];
    unit::push.set(buddy, 0);
    return true;
}

// ENG 8005AFB4 (unit) -> 0x8000: it jumps, straight up from level ground, away from a slope it is sliding down
bool unit_jump(CPU* c) {
    const u32 buddy = c->r[4];
    const s32 jump = unit_type::jump(unit::type(buddy));
    if (unit::state_flags(buddy) & unit::SLIDING) {   // the normal points down into the ground, hence the minus
        unit::thrown_x.set(buddy, unit::thrown_x(buddy) - (u32)(product(unit::slope_x(buddy), jump) >> 6));
        unit::thrown_y.set(buddy, unit::thrown_y(buddy) - (u32)(product(unit::slope_y(buddy), jump) >> 8));
        unit::thrown_z.set(buddy, unit::thrown_z(buddy) - (u32)(product(unit::slope_z(buddy), jump) >> 6));
    } else {
        unit::speed_y.set(buddy, (u32)jump << 6);
    }
    const u32 body = unit::body_flags(buddy) | unit::IN_AIR | unit::JUMPED;
    unit::body_flags.set(buddy, body & ~unit::ON_THING);
    c->r[2] = 0x8000;
    return true;
}

// ENG 8005B074 (unit) -> its type's swing_kept
bool unit_swing_kept(CPU* c) {
    const u32 buddy = c->r[4];
    c->r[2] = unit_type::swing_kept(unit::type(buddy));
    return true;
}

// ENG 8005B088 (unit) -> its type's push
bool unit_type_push(CPU* c) {
    const u32 buddy = c->r[4];
    c->r[2] = unit_type::push(unit::type(buddy));
    return true;
}

// ENG 8005AD74 (unit): steered, it walks the way it is steered and turns to look there
bool unit_steer(CPU* c) {
    const u32 buddy = c->r[4];
    const s32 wanted = steered_angle(c, buddy);
    const s32 most = unit_type::turn(unit::type(buddy));
    unit::walk_angle.set(buddy, (u32)wanted);
    unit::facing_wanted.set(buddy, (u32)wanted);
    unit::facing.set(buddy, (u32)turn_towards(unit::facing(buddy), wanted, most));

    const u32 notes = unit::effect_flags(buddy);
    if (notes & unit::KEEP_PUSH) unit::effect_flags.set(buddy, notes & ~unit::KEEP_PUSH);
    else set_push(buddy);
    return true;
}

// ENG 8005AEC0 (unit): steered while it aims, it walks that way and goes on looking where it did. The computer steers
// its units by where they look, a pad by the map.
bool unit_sidestep(CPU* c) {
    const u32 buddy = c->r[4];
    s32 angle = steered_angle(c, buddy);
    if (unit::control(buddy) == unit::BY_COMPUTER) angle = (unit::facing(buddy) + angle) & ANGLE_MASK;
    unit::walk_angle.set(buddy, (u32)angle);
    set_push(buddy);
    return true;
}
