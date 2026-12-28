// ai_aim.cpp - whether a mind can hit what it fights from where it is, and how its unit fires at it (ai.h).
#include "ai.h"

namespace ai {
namespace {

namespace routine {
// the game's routines these call: what each takes, and what it answers
constexpr u32 CARRIES = ra(0x800546F8u);            // unit: what it carries, 0 nothing
constexpr u32 LEAST_DISTANCE = ra(0x8010660Cu);     // a weapon in someone's hands: nearer it can't be used, or hurts its owner too
constexpr u32 LINE_MEETS_BODY = ra(0x80080DE0u);    // body, from, to, where to write the place or 0: 1 if it does
}

constexpr u32 STEERED_WEAPON = ra(0x8011A68Cu);     // -> the weapon whose shots their gunner steers, 0 none in this battle

// ------------------------------------------------------------------ how it fires
u32 sort_of(CPU* c, u32 what) { return method(c, what, thing::routines.offset, thing::SORT); }

bool far_above(u32 what, u32 buddy) {
    const s32 A_SQUARE = 512;
    return thing::y(what) < unit::y(buddy) - A_SQUARE;
}

// To and fro in front of its enemy, turning after so many thoughts; the first time sooner, for it starts in the middle
void begin_strafing(u32 of_mind) {
    const u16 FIRST_TURN = 12, EACH_TURN = 25;
    mind::firing.set(of_mind, mind::STRAFES | mind::TO_LOW_X);
    mind::strafe_left.set(of_mind, FIRST_TURN);
    mind::strafe_full.set(of_mind, EACH_TURN);
}

// GAME 800CDBE8: chooses how its unit is to fire at the mind's enemy, by what that is. In a vehicle there is only one
// choice, for the one whose shots are steered.
void choose_firing(CPU* c, u32 of_mind) {
    const u32 STEERED_VEHICLE = 80; // its row in the game's table of vehicles
    const u32 enemy = mind::enemy(of_mind);
    const u32 buddy = mind::unit(of_mind);
    const u32 its_vehicle = unit::vehicle(buddy);
    mind::firing.set(of_mind, mind::DOES_NOT_FIRE);
    if (!enemy) return;
    if (its_vehicle) {
        if (vehicle::number(its_vehicle) != STEERED_VEHICLE) return;
        if (sort_of(c, enemy) == thing::GHOST) mind::firing.set(of_mind, mind::STEERS);
        return;
    }
    switch (sort_of(c, enemy)) {
    case thing::UNIT:
    case thing::ANIMAL:
        begin_strafing(of_mind);
        break;
    case thing::VEHICLE:
        mind::firing.set(of_mind, vehicle::weapon_manned(enemy) ? mind::JUMPS : mind::STANDS);
        break;
    case thing::STRUCTURE:
        mind::firing.set(of_mind, far_above(enemy, buddy) ? mind::JUMPS : mind::STANDS);
        break;
    default:
        mind::firing.set(of_mind, mind::STANDS);
    }
}

// One thought's worth of strafing: gives back how it fires, with the side it goes to now
u32 strafe(u32 of_mind, u32 firing) {
    const s16 FULL = 127; // a stick pushed as far as it goes
    const u32 buddy = mind::unit(of_mind);
    unit::buttons_held.set(buddy, unit::KEEP_FACING | unit::FIRE_BUTTON);
    if (mind::strafe_left(of_mind) == 0) {
        const bool was_low = (firing & mind::TO_LOW_X) != 0;
        firing &= was_low ? ~mind::TO_LOW_X : ~mind::TO_HIGH_X;
        firing |= was_low ? mind::TO_HIGH_X : mind::TO_LOW_X;
        mind::strafe_left.set(of_mind, mind::strafe_full(of_mind));
    }
    mind::strafe_left.set(of_mind, (u16)(mind::strafe_left(of_mind) - 1));
    unit::walk_x.set(buddy, (firing & mind::TO_LOW_X) ? -FULL : FULL);
    return firing;
}

void also_press(u32 buddy, u16 button) { unit::buttons_held.set(buddy, unit::buttons_held(buddy) | button); }

// It jumps and fires once as it comes down
u32 jump_and_fire(u32 buddy, u32 firing) {
    if (!(unit::body_flags(buddy) & unit::IN_AIR)) {
        also_press(buddy, unit::JUMP_BUTTON);
        return firing & ~mind::FIRED_IN_THIS_JUMP;
    }
    const bool rises = unit::speed_y(buddy) < 0;
    if (rises || (firing & mind::FIRED_IN_THIS_JUMP)) return firing;
    also_press(buddy, unit::FIRE_BUTTON);
    return firing | mind::FIRED_IN_THIS_JUMP;
}

// GAME 800CDD3C: presses the pad's buttons for one thought of firing. Who carries something has no hand for a
// weapon: whatever was chosen, it jumps and presses the button on its way down.
//
// The game chooses anew once the thing is gone, and then writes the old way back over that choice, so a unit that has
// carried something goes on jumping until its next order. Kept as it is.
void press_to_fire(CPU* c, u32 of_mind) {
    const u32 WAY = 0xFFFF; // without its flags
    const u32 buddy = mind::unit(of_mind);
    u32 firing = mind::firing(of_mind);
    if (call(c, routine::CARRIES, buddy) && (firing & WAY) != mind::JUMPS) firing = mind::CARRIES;

    switch (firing & WAY) {
    case mind::STRAFES:
        firing = strafe(of_mind, firing);
        break;
    case mind::CARRIES:
        if (!call(c, routine::CARRIES, buddy)) choose_firing(c, of_mind);
        firing = jump_and_fire(buddy, firing);
        break;
    case mind::JUMPS:
        firing = jump_and_fire(buddy, firing);
        break;
    case mind::STEERS: {
        const u32 steered = mem_read32(STEERED_WEAPON);
        if (steered && !weapon::steered_shot(steered)) also_press(buddy, unit::FIRE_BUTTON);
        break;
    }
    default:
        unit::buttons_held.set(buddy, unit::FIRE_BUTTON);
    }
    mind::firing.set(of_mind, firing);
}

// ------------------------------------------------------------------ whether it can hit
// The weapon it would use: what it holds, or that of its vehicle; 0 bare hands
u32 weapon_used(u32 buddy) {
    const u32 held = unit::in_hand(buddy);
    if (held) return held;
    const u32 its_vehicle = unit::vehicle(buddy);
    return its_vehicle ? vehicle::weapon_manned(its_vehicle) : 0;
}

// GAME 800CDF00: the place a unit hits `what` from: its weapon's, or its own with bare hands; 0 when it touches it
u32 hits_from(u32 buddy, u32 what) {
    const u32 used = weapon_used(buddy);
    if (used) return used + weapon::PLACE;
    if (what && unit::touched(buddy) == what) return 0;
    return buddy + unit::POSITION;
}

// Squared; from a vehicle the height counts too. Along x the port does not stop the difference at what 16 bits hold on
// a map larger than the game's own, along the other two it does.
u32 distance_to_hit(u32 from, u32 to, bool with_height) {
    const s32 across = (s16)(position::x(from) - position::x(to));
    const s32 up = with_height ? (s16)map_sub16(position::y(from), position::y(to)) : 0;
    const s32 along = (s16)map_sub16(position::z(from), position::z(to));
    return (u32)(across * across) + (u32)(up * up) + (u32)(along * along);
}

// Whether the tower or the house of its own team's base stands between
bool own_base_between(CPU* c, u32 buddy, u32 enemy) {
    const u32 its_pad = team::pad(unit::team(buddy));
    const u32 base_thing = its_pad ? pad::base_thing(its_pad) : 0;
    if (!base_thing) return false;
    const u32 NO_PLACE_WANTED = 0;
    return call(c, routine::LINE_MEETS_BODY, base_thing + thing::BODY, buddy + unit::POSITION, enemy + thing::POSITION, NO_PLACE_WANTED) != 0;
}

} // namespace

// GAME 800CDF60: whether a mind's unit could hit its enemy from where it stands: 1 yes, 0 no, -1 it is too near for
// its weapon. `sixteenths` of its reach count, 0 all of it.
//
// The game asks the last only when one of the processor's registers, s3, is 0. It means the unit's vehicle, but it
// reads that only for a unit with empty hands; for the others the register has what the routines before this one left
// in it: 0 in a vote that so far the first way out wins, else mostly not 0. Kept as it is: those of our routines that
// lead here leave there what the game's do (LeftForAim, ai.h).
u32 can_hit(CPU* c, u32 of_mind, u32 sixteenths) {
    const u32 YES = 1, NO = 0, TOO_NEAR = ~0u;
    const u32 S3 = 19;
    const u32 buddy = mind::unit(of_mind);
    const u32 enemy = mind::enemy(of_mind);
    const u32 from = hits_from(buddy, enemy);
    if (!from) return YES;

    const bool in_vehicle = unit::vehicle(buddy) != 0;
    const u32 distance = distance_to_hit(from, enemy + thing::BODY + body::POSITION, in_vehicle);
    const u32 whole_reach = attack_reach(of_mind);
    const u32 reach = sixteenths ? whole_reach * sixteenths / 16 : whole_reach;
    if (reach * reach < distance) return NO;

    const u32 held = unit::in_hand(buddy);
    if (held && c->r[S3] == 0) {
        const u32 A_LITTLE_MORE = 64 * 64;
        const u32 least = call(c, routine::LEAST_DISTANCE, held);
        if (distance < least * least + A_LITTLE_MORE) return TOO_NEAR;
    }
    return own_base_between(c, buddy, enemy) ? NO : YES;
}

} // namespace ai

// ------------------------------------------------------------------ in the game's place (recomp/ai.inc)
using namespace ai;

void ai_choose_firing(CPU* c) { choose_firing(c, c->r[4]); }
void ai_press_to_fire(CPU* c) { press_to_fire(c, c->r[4]); }

u32 ai_hits_from(CPU* c) {
    const u32 buddy = c->r[5];
    const u32 what = c->r[6];
    return hits_from(buddy, what);
}

u32 ai_can_hit(CPU* c) {
    const u32 of_mind = c->r[4];
    const u32 sixteenths = c->r[5];
    return can_hit(c, of_mind, sixteenths);
}
