// unit_types.cpp - what is laid out for the units before a battle begins: the numbers of each
// type of them.
#include "game/battle/memory/game_records.h"
#include "game/battle/memory/unit_places.h"
#include "game/battle/items/toys.h"
#include "game/recompiled/game_call.h"
#include "units.h"
#include <algorithm>

namespace {

const u32 SETUP = ra(0x8004B394u);                   // how the match was set up (setup)
const u32 UNIT_TYPES = ra(0x80119B00u);              // -> the numbers of each type (unit_type)

constexpr u32 TOY_BUDDY = 3;                         // toy::kind
constexpr u32 USUAL_STUN_LIMIT = 40, STUN_UNIT = 64; // the disc has the limit in 64ths of what the game counts
constexpr u32 USUAL_STUN_STEPS = 25, USUAL_STRENGTH = 4000, USUAL_PAUSE = 8, USUAL_PRESSES = 10;
constexpr s32 WHOLE = 4096;

u32 unless_zero(u32 number, u32 usual) { return number ? number : usual; }

// Two numbers are kept in 4096ths while one is divided by the other, and the game drops those again: a whole number is left
u32 worn_off_in_a_step(u32 limit, u32 steps) { return (u32)((s32)(limit << 12) / (s32)steps) >> 12; }

// ---------------------------------------------------------------- the numbers of a type
void set_speeds(u32 type, u32 row) {
    unit_type::top_speed.set(type, (u16)unit_row::top_speed(row));
    unit_type::half_10.set(type, (u16)unit_row::half_10(row));
    unit_type::top_speed_carrying.set(type, (u16)unit_row::top_speed_carrying(row));
    unit_type::half_14.set(type, (u16)unit_row::half_14(row));
    unit_type::top_speed_heavy.set(type, (u16)unit_row::top_speed_heavy(row));
    unit_type::half_18.set(type, (u16)unit_row::half_18(row));
    unit_type::jump.set(type, (s16)unit_row::jump(row));
    unit_type::half_22.set(type, (u16)unit_row::half_22(row));
    unit_type::push.set(type, (u16)unit_row::push(row));
    unit_type::brake.set(type, (u16)unit_row::brake(row));
    unit_type::turn.set(type, (u16)unit_row::turn(row));
    unit_type::warmth_kept.set(type, (u16)unit_row::warmth_kept(row));
}

void set_fighting(u32 type, u32 row) {
    unit_type::never_grabs.set(type, unit_row::never_grabs(row));
    unit_type::life.set(type, (u16)unit_row::life(row));
    unit_type::blow_damage.set(type, (u16)unit_row::blow_damage(row));
    unit_type::sneaks.set(type, unit_row::sneaks(row));
    unit_type::own_weapon.set(type, (s16)unit_row::own_weapon(row));
    unit_type::own_vehicle.set(type, (s16)unit_row::own_vehicle(row));
    unit_type::look_distance.set(type, unit_row::look_distance(row));
    unit_type::aim_quickness.set(type, unit_row::aim_quickness(row));
    unit_type::aim_freedom.set(type, unit_row::aim_freedom(row));
    unit_type::throw_strength.set(type, unless_zero(unit_row::throw_strength(row), USUAL_STRENGTH));
}

void set_stunning(u32 type, u32 limit, u32 steps) {
    unit_type::stun_limit.set(type, (u16)limit);
    unit_type::stun_steps.set(type, (u16)steps);
    unit_type::stun_recovery.set(type, worn_off_in_a_step((u16)limit, (u16)steps));
}

void set_struggle(u32 type, u32 row) {
    unit_type::struggle_pause.set(type, (u16)unless_zero(unit_row::struggle_pause(row), USUAL_PAUSE));
    unit_type::struggle_presses.set(type, (u16)unless_zero(unit_row::struggle_presses(row), USUAL_PRESSES));
}

void set_picture(u32 type, u32 row) {
    unit_type::alike.set(type, unit_row::alike(row));
    unit_type::model.set(type, (s16)unit_row::model(row));
    unit_type::body_shape.set(type, body::NONE);
}

// What the game sets without the disc's having a say, or takes over without using it
void set_the_rest(u32 type, u32 row) {
    unit_type::half_36.set(type, (u16)unit_row::half_36(row));
    unit_type::in_battle.set(type, 0);
    unit_type::flags_68.set(type, unit_type::GREETS);
    unit_type::second_figure.set(type, 0);
    unit_type::word_88.set(type, WHOLE);
    unit_type::comes_back_after.set(type, unit_type::NEVER_BACK);
    unit_type::placed.set(type, 0);
    unit_type::route_and_next.set(type, 0);
    unit_type::group_count.set(type, 0);
}

// The types a Capture battle has for animals: there they live longer and are stunned by the first blows
bool is_captured(u32 number) {
    switch (number) {
    case 13: case 22: case 26: case 32: case 58: case 59: case 60: case 61: return true;
    default: return false;
    }
}

void prepare_for_capture(u32 type, u32 row) {
    constexpr u32 LIFE_TIMES = 5, LEAST_LIFE = 100, FEW_BLOWS = 5, LEAST_STEPS = 25;
    unit_type::life.set(type, (u16)std::max(unit_row::life(row) * LIFE_TIMES, LEAST_LIFE));
    set_stunning(type, FEW_BLOWS, std::max((u32)unit_type::stun_steps(type), LEAST_STEPS));
    unit_type::comes_back_after.set(type, 0);
}

// On one map of the story the big enemy comes down as it does on no other
void prepare_boss(u32 type) {
    constexpr s32 MORE = 248, MOST = 4000;
    const s32 kept = unit_type::warmth_kept(type);
    unit_type::warmth_kept.set(type, (u16)(kept + std::min(kept + MORE, MOST)));
}

}  // namespace

// row: -> the type's row of BUDDIES.BIN. Makes the numbers its units have in this battle
void unit_type_from_disc(u32 number, u32 row) {
    constexpr u32 BOSS_MAP = 4;
    const u32 type = mem_read32(UNIT_TYPES + 4 * number);
    unit_type::number.set(type, number);
    unit_type::toy.set(type, toys::find(TOY_BUDDY, number));
    set_speeds(type, row);
    set_fighting(type, row);
    const u32 limit = unit_row::stun_limit(row);
    set_stunning(type, (limit ? limit : USUAL_STUN_LIMIT) * STUN_UNIT, unless_zero(unit_row::stun_steps(row), USUAL_STUN_STEPS));
    set_struggle(type, row);
    set_picture(type, row);
    set_the_rest(type, row);
    if (setup::has(SETUP, battle_trait::CAPTIVES) && is_captured(number)) prepare_for_capture(type, row);
    if (number == unit_type::BOSS && setup::map(SETUP) == BOSS_MAP) prepare_boss(type);
}

// ---------------------------------------------------------------- as the game called them, with their arguments in the registers (game/tests)
void unit_type_from_disc(CPU* c) { unit_type_from_disc(c->r[4], c->r[5]); }   // GAME 800E2EBC
