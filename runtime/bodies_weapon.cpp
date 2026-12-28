// bodies_weapon.cpp - the rewrite, family OURS_BODIES (bodies.h): a weapon comes into the hands of a unit, fires, and
// falls to the ground again. What a weapon does is in weapons_*.cpp.
#include "bodies.h"
#include "weapons.h"

namespace bodies {
namespace {

const u32 ROUTINE_CHOOSE_MOVE = ra(0x8005B5FCu);     // (a unit, unit::UPPER or LEGS): the move that part of its body makes now
constexpr u8 PICKS_NOTHING_UP = 15;                  // steps, from when it let one go

bool is_weapon(CPU* c, u32 the_weapon, u32 number) { return call_game(c, ra(0x80105BA4u), the_weapon) == number; }

// The unit still points to it: its next move looks at that
void end_weapon(CPU* c, u32 one) {
    if (const u32 the_weapon = unit::in_hand(one))
        call_method(c, weapon::routines(the_weapon), shots::END, the_weapon, shots::END_FOR_GOOD);
}

// It looks straight ahead and begins its moves anew
void drop_moves(CPU* c, u32 buddy) {
    const Direction facing = direction_at((u16)unit::facing(buddy));
    unit::facing_sine.set(buddy, (s16)facing.x);
    unit::facing_cosine.set(buddy, (s16)facing.z);
    unit::tilt_sine.set(buddy, 0);
    unit::tilt_cosine.set(buddy, shots::ONE);
    for (u32 part = 0; part < unit::PARTS; part++) {
        unit::busy.set(buddy, part, 0);
        unit::busy_next.set(buddy, part, 0);
        unit::frame.set(buddy, part, -1);
        unit::walk.set(buddy, part, 0);
        unit::clip.set(buddy, part, 0);
        call_game(c, ROUTINE_CHOOSE_MOVE, buddy, part);
    }
}

// out: false when the weapon cannot be had
bool take_new(CPU* c, u32 one, u32 number, u32 is_used) {
    const u32 ROUTINE_NEW_WEAPON = ra(0x80105BE0u);  // (the size of its record): a place for one
    const u32 ROUTINE_MAKE_WEAPON = ra(0x8010474Cu); // (a record, whether the battle is to know of it): the weapon
    const u32 ROUTINE_GIVE_WEAPON = ra(0x80105C20u); // (a weapon, who has it from now on)
    const u32 ROUTINE_WEAPON_BECOMES = ra(0x80104A7Cu); // (a weapon, its type, whether it is a used one): 0 it could not
    const u32 WEAPON_TYPES = ra(0x8011A528u);        // for each number -> the weapon's type
    const u32 the_weapon = call_game(c, ROUTINE_MAKE_WEAPON, call_game(c, ROUTINE_NEW_WEAPON, weapon::SIZE), 1);
    unit::in_hand.set(one, the_weapon);
    call_game(c, ROUTINE_GIVE_WEAPON, the_weapon, one);
    return call_game(c, ROUTINE_WEAPON_BECOMES, the_weapon, mem_read32(WEAPON_TYPES + number * 4), is_used);
}

// Beside the unit, and flying on that way. `for_everyone`: whoever comes by may take it at once
void throw_aside(u32 its_item, u32 buddy, bool for_everyone) {
    constexpr s16 UPWARDS = -10560;
    constexpr u16 PACE = 40;
    constexpr s32 BESIDE = 75;                       // of 1024
    item::speed_y.set(its_item, UPWARDS);
    const u32 ahead = thing::pace(buddy) ? unit::walk_angle(buddy) : (u16)unit::facing(buddy);
    thing::heading.set(its_item, (u16)(ahead + QUARTER_TURN));
    const s16 angle = (s16)thing::heading(its_item);
    add_to(thing::x, its_item, direction_at((u32)angle).x * BESIDE >> 10);
    if (angle < 0) add_to(thing::z, its_item, -1);   // the game takes the sign of the angle here, not its cosine
    thing::pace.set(its_item, PACE);
    if (!for_everyone) item::flags.set(its_item, item::flags(its_item) | item::THROWN);
}

void hop_and_vanish(u32 its_item) {
    constexpr u16 STEPS = 12;
    constexpr s16 UPWARDS = -8960;
    item::flags.set(its_item, item::flags(its_item) | item::TAKEN);
    item::steps_left.set(its_item, STEPS);
    item::speed_y.set(its_item, UPWARDS);
    thing::pace.set(its_item, 0);
}

// out: the item that its weapon has become, 0 none
u32 let_weapon_fall(CPU* c, u32 buddy, bool throws) {
    const u32 ROUTINE_TOY_FOR = ra(0x800EA494u);     // (which weapon, from 0): the toy
    constexpr u32 MAP_OF_THE_BOMB = 15, BOMB = 60;   // there this weapon is always thrown, and it is for everyone
    const u32 the_weapon = unit::in_hand(buddy);
    if (!the_weapon) return 0;
    const auto model_of = [](u32 one) { return figure::model(thing::skeleton(one)); };
    if (model_of(buddy) == model_of(the_weapon)) return 0;     // a part of its body

    unit::takes_nothing.set(buddy, PICKS_NOTHING_UP);
    const u32 its_toy = call_game(c, ROUTINE_TOY_FOR, weapon::game_number(the_weapon) - 1);
    const u32 its_item = call_game(c, ROUTINE_PUT_ITEM, its_toy, 0, buddy + unit::POSITION);
    const bool is_bomb = mem_read16(MISSION) == MAP_OF_THE_BOMB && is_weapon(c, the_weapon, BOMB);
    if (its_item) {
        set_flag(item::state, its_item, item::IN_AIR);
        item::flags.set(its_item, item::flags(its_item) | item::USED);
        if (throws || is_bomb) throw_aside(its_item, buddy, is_bomb);
        else hop_and_vanish(its_item);
    }
    if (kind_of_thing(c, buddy) == KIND_UNIT)
        for (u32 part = 0; part < unit::PARTS; part++) {
            unit::busy_next.set(buddy, part, 0);
            call_game(c, ROUTINE_CHOOSE_MOVE, buddy, part);
        }
    end_weapon(c, buddy);
    unit::in_hand.set(buddy, 0);
    return its_item;
}
}  // namespace

// ENG 80077EC8: a unit loses its weapon. in: the unit; not 0: it throws it away, 0: the weapon hops up and is gone.
// out: the item on the ground, 0 none
u32 drop_weapon(CPU* c) { return let_weapon_fall(c, c->r[4], c->r[5] != 0); }

// ENG 80077C00: a unit takes a weapon in its hands, in the place of the one it has.
// in: the unit, the weapon's number; not 0: a used one; not 0: the one it had is left lying there
void take_weapon(CPU* c) {
    const u32 ROUTINE_SET_ATTITUDE = ra(0x800CCD58u);   // (a mind, an attitude, for how many steps)
    constexpr u32 HAS_A_BARREL = 6, FOR_STEPS = 75;
    const u32 one = c->r[4], number = c->r[5] & 0xFF, is_used = c->r[6], drops_old = c->r[7];
    if (unit::in_hand(one)) {
        if (drops_old) let_weapon_fall(c, one, false);
        else end_weapon(c, one);
        if (kind_of_thing(c, one) == KIND_UNIT) drop_moves(c, one);
    }
    if (game_list::places(weapons::LIST) == game_list::used(weapons::LIST)) {
        unit::in_hand.set(one, 0);
        return;
    }
    if (!take_new(c, one, number, is_used)) {
        end_weapon(c, one);
        unit::in_hand.set(one, 0);
        return;
    }

    // the computer goes and leaves a barrel somewhere at once
    if (!is_weapon(c, unit::in_hand(one), weapons::ARMAGEDDON_BARREL)) return;
    if (kind_of_thing(c, one) != KIND_UNIT || unit::control(one) != unit::BY_COMPUTER) return;
    const u32 its_mind = one + unit::MIND;
    call_game(c, ROUTINE_SET_ATTITUDE, its_mind, HAS_A_BARREL, FOR_STEPS);
    mind::attitude_given.set(its_mind, HAS_A_BARREL);
}

// ENG 80077E74: one with a weapon shoots, if the weapon can, and is seen again. in: the unit
void fire(CPU* c) {
    const u32 ROUTINE_MAY_FIRE = ra(0x80105A04u);    // (a weapon): whether it can shoot now
    const u32 one = c->r[4], the_weapon = unit::in_hand(one);
    if (!the_weapon) return;
    if (call_game(c, ROUTINE_MAY_FIRE, the_weapon)) weapon::fires.set(the_weapon, 1);
    come_in_sight(c, one);
}
}  // namespace bodies
