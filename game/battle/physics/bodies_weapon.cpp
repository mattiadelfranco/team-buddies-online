// bodies_weapon.cpp - the rewrite, family OURS_BODIES (bodies.h): a weapon comes into the hands of a unit, fires, and
// falls to the ground again. What a weapon does is in weapons_*.cpp.
#include "bodies.h"
#include "game/battle/weapons/weapons.h"
#include "game/battle/ai/minds.h"
#include "game/battle/crates/crates.h"
#include "game/battle/items/items.h"
#include "game/battle/buddies/units.h"

namespace bodies {
namespace {

constexpr u8 PICKS_NOTHING_UP = 15;                  // steps, from when it let one go

// The unit still points to it: its next move looks at that
void end_weapon(CPU* c, u32 one) {
    if (const u32 the_weapon = unit::in_hand(one))
        type_of_thing(the_weapon).end(c, the_weapon, true);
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
        unit_choose_move(c, buddy, part);
    }
}

// out: false when the weapon cannot be had
bool take_new(CPU* c, u32 one, u32 number, bool is_used) {
    const u32 WEAPON_TYPES = ra(0x8011A528u);        // for each number -> the weapon's type
    const u32 the_weapon = weapons::make(c, weapons::take_place(), true);
    unit::in_hand.set(one, the_weapon);
    weapons::give_to(the_weapon, one);
    return weapons::become(c, the_weapon, mem_read32(WEAPON_TYPES + number * 4), is_used);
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

}  // namespace

u32 drop_weapon(CPU* c, u32 buddy, bool throws) {
    constexpr u32 MAP_OF_THE_BOMB = 15, BOMB = 60;   // there this weapon is always thrown, and it is for everyone
    const u32 the_weapon = unit::in_hand(buddy);
    if (!the_weapon) return 0;
    const auto model_of = [](u32 one) { return figure::model(thing::skeleton(one)); };
    if (model_of(buddy) == model_of(the_weapon)) return 0;     // a part of its body

    unit::takes_nothing.set(buddy, PICKS_NOTHING_UP);
    const u32 its_toy = crates::toy_of_pile(weapon::game_number(the_weapon) - 1, false);
    const u32 its_item = items::put(c, its_toy, 0, buddy + unit::POSITION);
    const bool is_bomb = mem_read16(MISSION) == MAP_OF_THE_BOMB && weapons::number_of(the_weapon) == BOMB;
    if (its_item) {
        set_flag(item::state, its_item, item::IN_AIR);
        item::flags.set(its_item, item::flags(its_item) | item::USED);
        if (throws || is_bomb) throw_aside(its_item, buddy, is_bomb);
        else hop_and_vanish(its_item);
    }
    if (kind_of_thing(c, buddy) == KIND_UNIT)
        for (u32 part = 0; part < unit::PARTS; part++) {
            unit::busy_next.set(buddy, part, 0);
            unit_choose_move(c, buddy, part);
        }
    end_weapon(c, buddy);
    unit::in_hand.set(buddy, 0);
    return its_item;
}

void take_weapon(CPU* c, u32 one, u32 number, bool is_used, bool drops_old) {
    constexpr u32 HAS_A_BARREL = 6, FOR_STEPS = 75;
    if (unit::in_hand(one)) {
        if (drops_old) drop_weapon(c, one, false);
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
    if (weapons::number_of(unit::in_hand(one)) != weapons::ARMAGEDDON_BARREL) return;
    if (kind_of_thing(c, one) != KIND_UNIT || unit::control(one) != unit::BY_COMPUTER) return;
    const u32 its_mind = one + unit::MIND;
    ai::enter_state(its_mind, HAS_A_BARREL, FOR_STEPS);
    mind::attitude_given.set(its_mind, HAS_A_BARREL);
}

void fire(CPU* c, u32 one) {
    const u32 the_weapon = unit::in_hand(one);
    if (!the_weapon) return;
    if (weapons::may_fire(c, the_weapon)) weapon::fires.set(the_weapon, 1);
    come_in_sight(c, one);
}

// ---------------------------------------------------------------- still called by their addresses (recomp/bodies.inc)
u32 drop_weapon(CPU* c) { return drop_weapon(c, c->r[4], c->r[5] != 0); }               // ENG 80077EC8
void take_weapon(CPU* c) { take_weapon(c, c->r[4], (u8)c->r[5], c->r[6] != 0, c->r[7] != 0); }   // ENG 80077C00
void fire(CPU* c) { fire(c, c->r[4]); }                                                 // ENG 80077E74
}  // namespace bodies
