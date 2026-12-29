// species_types.cpp - the species of units (species_types.h).
#include "species_types.h"
#include "game/battle/physics/bodies.h"
#include "game/recompiled/region.h"
#include "species.h"
#include "units.h"

// ---------------------------------------------------------------- what all units do
void Unit::end(CPU* c, u32 one, bool) const { unit_end_as_walker(c, one); }
void Unit::forget(CPU* c, u32 one, u32 gone) const { unit_forget_as_walker(c, one, gone); }
void Unit::be_hit(CPU* c, u32 one, u32 by) const { unit_struck(c, one, by); }
bool Unit::lose_life(CPU* c, u32 one, u32 how_much) const { return unit_take_harm(c, one, how_much); }
u32 Unit::warmth_kept(CPU*, u32 one) const { return unit_warmth_kept(one); }
bool Unit::hidden_from(u32 one, u32 who, bool even_laden) const { return unit_hidden_from(one, who, even_laden); }

void Unit::turn(CPU* c, u32 one) const { unit_round(c, one); }
void Unit::dying_step(CPU* c, u32 one) const { unit_fall_and_vanish(c, one); }
void Unit::hurt_step(CPU* c, u32 one) const { unit_pain_step(c, one); }

void Unit::new_picture(u32 one) const { unit_new_picture(one); }
void Unit::find_bones(u32 one) const { unit_find_bones(one); }
void Unit::idle_move(u32 one) const { unit_idle_move(one); }
u32 Unit::say(CPU* c, u32 one, u32 sound, u32 loudness, u32 place) const { return unit_say(c, one, sound, loudness, place); }

void Unit::steer(u32 one) const { unit_steer(one); }
void Unit::sidestep(u32 one) const { unit_sidestep(one); }
void Unit::no_push(u32 one) const { unit_no_push(one); }
u32 Unit::hop(CPU*, u32 one) const { return unit_jump(one); }
void Unit::aim(u32 one, bool keeps_facing) const { unit_aim(one, keeps_facing); }
u32 Unit::strike(CPU* c, u32 one) const { return unit_strike(c, one); }
bool Unit::take_order(CPU* c, u32 one, u32 giver, u32 order, u32 vote) const { return unit_take_order(c, one, giver, order, vote); }
void Unit::hold_load(CPU*, u32 one) const { unit_hands_overhead(one); }

namespace species {
namespace {

// ---------------------------------------------------------------- those of the teams
struct Buddy : Unit {
    using Unit::Unit;
    void end(CPU* c, u32 one, bool free_its_place) const override { unit_end(c, one, free_its_place); }
    void forget(CPU* c, u32 one, u32 gone) const override { unit_forget(c, one, gone); }
    u32 sort(CPU*, u32) const override { return thing::UNIT; }
    void be_hit(CPU* c, u32 one, u32 by) const override { unit_hit(c, one, by); }
    void turn(CPU* c, u32 one) const override { unit_turn(c, one); }
    void die(CPU* c, u32 one) const override { unit_die(c, one); }
    void dying_step(CPU* c, u32 one) const override { unit_dying_step(c, one); }
    bool arrive(CPU* c, u32 one) const override { return unit_arrive(c, one); }
    void idle_move(u32 one) const override { unit_stand_idle(one); }
    u32 strike(CPU* c, u32 one) const override { return unit_strike_in_turn(c, one); }
    bool lift(CPU* c, u32 one) const override { return unit_lift_crate(c, one); }
    void hold_load(CPU* c, u32 one) const override { unit_place_load(c, one); }
    u32 put_down(CPU* c, u32 one) const override { return unit_put_down(c, one); }
    bool open_crate(CPU* c, u32 one) const override { return unit_open_crate(c, one); }
};

// One that is more than a plain Buddy, if only by its name
struct Commando : Buddy {
    using Buddy::Buddy;
    void end(CPU* c, u32 one, bool free_its_place) const override { end_buddy(c, one, free_its_place, *this); }
};

struct Cyborg final : Commando {
    using Commando::Commando;
    void hurt_step(CPU* c, u32 one) const override { cyborg_hurt_step(c, one); }
    bool arrive(CPU* c, u32 one) const override { return cyborg_arrive(c, one); }
};

struct Ninja final : Commando {
    using Commando::Commando;
    bool arrive(CPU* c, u32 one) const override { return ninja_arrive(c, one); }
    u32 hop(CPU* c, u32 one) const override { return ninja_hop(c, one); }
    u32 strike(CPU* c, u32 one) const override { return ninja_strike(c, one); }
    bool lift(CPU* c, u32 one) const override { return ninja_lift(c, one); }
};

struct Medic final : Commando {
    using Commando::Commando;
    void turn(CPU* c, u32 one) const override { medic_step(c, one); }
    u32 strike(CPU* c, u32 one) const override { return medic_strike(c, one); }
};

struct Sneak final : Commando {
    using Commando::Commando;
    bool arrive(CPU* c, u32 one) const override { return sneak_arrive(c, one); }
};

struct Superbuddy final : Commando {
    using Commando::Commando;
    void turn(CPU* c, u32 one) const override { superbuddy_step(c, one); }
    void die(CPU* c, u32 one) const override { die_with_weapon(c, one); }
    bool arrive(CPU* c, u32 one) const override { return superbuddy_arrive(c, one); }
    u32 hop(CPU* c, u32 one) const override { return superbuddy_hop(c, one); }
    void hold_load(CPU* c, u32 one) const override { superbuddy_hold_load(c, one); }
};

struct Ghost final : Buddy {
    using Buddy::Buddy;
    void end(CPU* c, u32 one, bool free_its_place) const override { ghost_end(c, one, free_its_place); }
    void turn(CPU* c, u32 one) const override { ghost_step(c, one); }
    void die(CPU* c, u32 one) const override { die_with_weapon(c, one); }
    bool lift(CPU*, u32) const override { return false; }
    bool open_crate(CPU*, u32) const override { return false; }
};

// ---------------------------------------------------------------- on four legs
struct Quadruped : Unit {
    using Unit::Unit;
    void end(CPU* c, u32 one, bool free_its_place) const override { quadruped_end(c, one, free_its_place); }
    u32 sort(CPU*, u32) const override { return thing::GHOST; }         // the computer lets those alone
    void turn(CPU* c, u32 one) const override { quadruped_round(c, one); }
    void die(CPU* c, u32 one) const override { quadruped_die(c, one); }
    void find_bones(u32 one) const override { four_find_bones(one); }
    u32 strike(CPU*, u32) const override { return 0; }
    bool lift(CPU* c, u32 one) const override { return four_lift(c, one); }
    u32 put_down(CPU* c, u32 one) const override { four_put_down(c, one); return 0; }
    bool open_crate(CPU* c, u32 one) const override { return four_use_crate(c, one); }
};

struct Kicker : Quadruped {
    using Quadruped::Quadruped;
    void end(CPU* c, u32 one, bool free_its_place) const override { four_end(c, one, free_its_place); }
    bool stands_alone(CPU*, u32) const override { return true; }
    void turn(CPU* c, u32 one) const override { four_step(c, one); }
    void die(CPU* c, u32 one) const override { four_die(c, one); }
    u32 strike(CPU* c, u32 one) const override { return four_strike(c, one); }
};

struct PackAnimal final : Kicker {
    using Kicker::Kicker;
    u32 strike(CPU* c, u32 one) const override { return pack_animal_strike(c, one); }
    void hold_load(CPU* c, u32 one) const override { pack_animal_hold_load(c, one); }
};

// ---------------------------------------------------------------- on two
struct Biped : Unit {
    using Unit::Unit;
    void end(CPU* c, u32 one, bool free_its_place) const override { two_end(c, one, free_its_place); }
    void use_ammunition(u32, u32) const override {}                     // it never runs out
    void turn(CPU* c, u32 one) const override { step_on_two_legs(c, one); }
    void die(CPU* c, u32 one) const override { two_die(c, one); }
    u32 strike(CPU*, u32) const override { return 0; }
    bool lift(CPU* c, u32 one) const override { return two_lift(c, one) != 0; }
    u32 put_down(CPU* c, u32 one) const override { return two_put_down(c, one); }
    bool open_crate(CPU* c, u32 one) const override { return two_use_crate(c, one); }
};

struct Puncher : Biped {
    using Biped::Biped;
    u32 sort(CPU*, u32) const override { return thing::GHOST; }
    u32 strike(CPU* c, u32 one) const override { return two_strike_loud(c, one); }
    u32 put_down(CPU*, u32) const override { return 0; }
    bool open_crate(CPU*, u32) const override { return true; }          // it opens nothing, but says it did
};

struct CarefulPuncher final : Puncher {
    using Puncher::Puncher;
    void end(CPU* c, u32 one, bool free_its_place) const override { careful_puncher_end(c, one, free_its_place); }
    u32 strike(CPU* c, u32 one) const override { return two_strike(c, one); }
};

struct HouseAnimal final : Biped {
    using Biped::Biped;
    void turn(CPU* c, u32 one) const override { house_animal_step(c, one); }
    u32 strike(CPU* c, u32 one) const override { return two_strike(c, one); }
    void hold_load(CPU* c, u32 one) const override { ::hold_load(c, one, IN_BOTH_HANDS); }
    u32 put_down(CPU* c, u32 one) const override { return house_animal_put_down(c, one); }
};

struct Fighter final : Biped {
    using Biped::Biped;
    u32 strike(CPU* c, u32 one) const override { return fighter_strike(c, one); }
};

} // namespace

const Unit& ANY_UNIT = Unit{ra(0x80051C94u)};
const Unit& BUDDY = Buddy{ra(0x80051E34u)};
const Unit& COMMANDO = Commando{ra(0x80051F5Cu)};
const Unit& CYBORG = Cyborg{ra(0x80052084u)};
const Unit& NINJA = Ninja{ra(0x800521ACu)};
const Unit& MEDIC = Medic{ra(0x800522D4u)};
const Unit& SNEAK = Sneak{ra(0x800523FCu)};
const Unit& SUPERBUDDY = Superbuddy{ra(0x80052524u)};
const Unit& GHOST = Ghost{ra(0x8005264Cu)};
const Unit& QUADRUPED = Quadruped{ra(0x800527F4u)};
const Unit& KICKER = Kicker{ra(0x80052914u)};
const Unit& PACK_ANIMAL = PackAnimal{ra(0x80052A34u)};
const Unit& BIPED = Biped{ra(0x80052F0Cu)};
const Unit& PUNCHER = Puncher{ra(0x80052C94u)};
const Unit& CAREFUL_PUNCHER = CarefulPuncher{ra(0x80052B5Cu)};
const Unit& HOUSE_ANIMAL = HouseAnimal{ra(0x80052DCCu)};
const Unit& FIGHTER = Fighter{ra(0x80053044u)};

const std::vector<const Unit*>& types() {
    static const std::vector<const Unit*> k_all = {&ANY_UNIT, &BUDDY, &COMMANDO, &CYBORG, &NINJA, &MEDIC, &SNEAK, &SUPERBUDDY, &GHOST,
                                                   &QUADRUPED, &KICKER, &PACK_ANIMAL,
                                                   &BIPED, &PUNCHER, &CAREFUL_PUNCHER, &HOUSE_ANIMAL, &FIGHTER};
    return k_all;
}

} // namespace species

const Unit& type_of_unit(u32 one) {
    static const Behaviours<Unit> k_types("unit", species::types(), species::ANY_UNIT);
    return k_types.marked(unit::routines(one));
}
