// species_birth.cpp - how units of each species are made and unmade, and those of their
// answers that never change.
#include "game/battle/ai/minds.h"
#include "game/battle/memory/lists.h"
#include "game/battle/memory/unit_places.h"
#include "game/battle/physics/physics.h"
#include "species.h"

namespace species {
namespace {

void become(u32 one, const Unit& species) { unit::routines.set(one, species.mark); }

void steered_by_computer(CPU* c, u32 one) { unit_set_control(c, one, unit::BY_COMPUTER); }

// ---------------------------------------------------------------- Buddies
u32 begin_buddy(CPU* c, u32 buddy, bool in_battle, const Unit& species) {
    unit_begin(c, buddy, in_battle);
    become(buddy, species);
    return buddy;
}

// ---------------------------------------------------------------- animals
u32 make_bare(u32 one, const Unit& species) {
    lists::make_bare(one);
    physics::make_new(one + unit::BODY);
    ai::mind_make(one + unit::MIND);
    become(one, species);
    return one;
}

// It stands and is awake at once: animals do not arrive as Buddies do
void begin_animal(CPU* c, u32 one, bool in_battle, const Unit& species) {
    begin_any_unit(c, one, in_battle);
    become(one, species);
    set_flag(unit::body_flags, one, unit::ON_FOOT);
    clear_flag(unit::state_flags, one, unit::HELPLESS | unit::JUST_BORN | unit::GONE | unit::STUNNED);
    set_flag(unit::state_flags, one, unit::AIM_ARRIVED | unit::AIM_POSSIBLE);
}

// The rest of the end of any animal, whatever it was
void end_animal(CPU* c, u32 one, const Unit& species) {
    become(one, species);
    lists::take_out_of_battle(c, one);
    unit_end_as_walker(c, one);
}

}  // namespace

u32 quadruped_make_bare(u32 one) { return make_bare(one, QUADRUPED); }
u32 biped_make_bare(u32 one) { return make_bare(one, BIPED); }

// ---------------------------------------------------------------- Buddies: the beginning and the end
u32 plain_buddy_begin(CPU* c, u32 buddy, bool in_battle) { return unit_begin(c, buddy, in_battle); }
u32 commando_begin(CPU* c, u32 buddy, bool in_battle) { return begin_buddy(c, buddy, in_battle, COMMANDO); }
u32 cyborg_begin(CPU* c, u32 buddy, bool in_battle) { return begin_buddy(c, buddy, in_battle, CYBORG); }
u32 ninja_begin(CPU* c, u32 buddy, bool in_battle) { return begin_buddy(c, buddy, in_battle, NINJA); }
u32 sneak_begin(CPU* c, u32 buddy, bool in_battle) { return begin_buddy(c, buddy, in_battle, SNEAK); }
u32 superbuddy_begin(CPU* c, u32 buddy, bool in_battle) { return begin_buddy(c, buddy, in_battle, SUPERBUDDY); }

u32 medic_begin(CPU* c, u32 medic, bool in_battle) {
    constexpr u16 UNKNOWN_24 = 24;
    begin_buddy(c, medic, in_battle, MEDIC);
    unit::half_706.set(medic, UNKNOWN_24);
    return medic;
}

// Everything goes through a ghost, nothing hurts it and it floats without legs
u32 ghost_begin(CPU* c, u32 ghost, bool in_battle) {
    begin_buddy(c, ghost, in_battle, GHOST);
    body::shape.set(ghost + unit::BODY, body::NONE);
    set_flag(unit::state_flags, ghost, unit::UNHARMED);
    clear_flag(unit::state_flags, ghost, unit::LEGS_SHOWN);
    return ghost;
}

// As it ends a unit goes back through the types it had while it was made, for what the last parts of its end ask of it.
// free_memory, here and in the ends of animals: its place in memory can be another's
void end_buddy(CPU* c, u32 buddy, bool free_memory, const Unit& species) {
    become(buddy, species);
    unit_end_picture(buddy);
    lists::take_out_of_battle(c, buddy);
    unit_end(c, buddy, free_memory);
}

// Its picture is left to the rest of a Buddy's end
void ghost_end(CPU* c, u32 ghost, bool free_memory) {
    become(ghost, GHOST);
    unit_end(c, ghost, free_memory);
}

// ---------------------------------------------------------------- animals on four legs
u32 quadruped_begin(CPU* c, u32 one, bool in_battle) {
    begin_animal(c, one, in_battle, QUADRUPED);
    quadruped::deeds.set(one, quadruped::SNIFFS);
    quadruped::fuse.set(one, 0);
    quadruped::can_carry.set(one, 0);
    steered_by_computer(c, one);
    return one;
}

// Its body is not moved up to where its middle is until its picture is measured (four_find_bones)
u32 kicker_begin(CPU* c, u32 one, bool in_battle) {
    quadruped_begin(c, one, in_battle);
    become(one, KICKER);
    steered_by_computer(c, one);
    give_body_size(one);
    return one;
}

// It carries crates on its back, and eats them there
u32 pack_animal_begin(CPU* c, u32 one, bool in_battle) {
    kicker_begin(c, one, in_battle);
    become(one, PACK_ANIMAL);
    quadruped::can_carry.set(one, 1);
    quadruped::deeds.set(one, quadruped::deeds(one) | quadruped::EATS_CRATES);
    return one;
}

// The end of one that has no picture
void quadruped_end(CPU* c, u32 one, bool free_memory) {
    end_animal(c, one, QUADRUPED);
    if (free_memory) unit_places::animal_is_gone(one);
}

void four_end(CPU* c, u32 one, bool free_memory) {
    unit_end_picture(one);
    quadruped_end(c, one, free_memory);
}

// ---------------------------------------------------------------- and on two
u32 biped_begin(CPU* c, u32 one, bool in_battle) {
    begin_animal(c, one, in_battle, BIPED);
    unit::half_706.set(one, 0);
    biped::flags.set(one, 0);
    biped::action.set(one, 0);
    biped::can_carry.set(one, 0);
    steered_by_computer(c, one);
    give_body(one);
    return one;
}

u32 puncher_begin(CPU* c, u32 one, bool in_battle) {
    biped_begin(c, one, in_battle);
    become(one, PUNCHER);
    return one;
}

u32 careful_puncher_begin(CPU* c, u32 one, bool in_battle) {
    puncher_begin(c, one, in_battle);
    become(one, CAREFUL_PUNCHER);
    give_body(one);
    return one;
}

u32 house_animal_begin(CPU* c, u32 one, bool in_battle) {
    biped_begin(c, one, in_battle);
    become(one, HOUSE_ANIMAL);
    biped::can_carry.set(one, 1);
    return one;
}

u32 fighter_begin(CPU* c, u32 one, bool in_battle) {
    constexpr s16 NONE = -1;
    biped_begin(c, one, in_battle);
    become(one, FIGHTER);
    steered_by_computer(c, one);
    biped::action.set(one, 0);
    for (u32 part = 0; part < unit::PARTS; part++) {
        unit::forwards.set(one, part, 1);
        unit::frame.set(one, part, 0);
        unit::frame_first.set(one, part, NONE);
        unit::frame_last.set(one, part, NONE);
    }
    figure::bones.set(unit::skeleton(one), 0);
    for (u32 hand = 0; hand < unit::hands.count; hand++) unit::hands.set(one, hand, 0);
    return one;
}

void two_end(CPU* c, u32 one, bool free_memory) {
    unit_end_picture(one);
    end_animal(c, one, BIPED);
    if (free_memory) unit_places::placed_is_gone(one);
}

void careful_puncher_end(CPU* c, u32 one, bool free_memory) {
    constexpr u16 UNKNOWN_20 = 20;
    unit::half_706.set(one, UNKNOWN_20);
    two_end(c, one, free_memory);
}

// ---------------------------------------------------------------- as the game called them, with their arguments in the registers (game/tests)
// The beginning of each species: a record, whether it is in the battle -> the record
u32 commando_begin(CPU* c) { return commando_begin(c, c->r[4], c->r[5] != 0); }                 // ENG 80065250
u32 cyborg_begin(CPU* c) { return cyborg_begin(c, c->r[4], c->r[5] != 0); }                     // ENG 80065324
u32 ninja_begin(CPU* c) { return ninja_begin(c, c->r[4], c->r[5] != 0); }                       // ENG 8006585C
u32 medic_begin(CPU* c) { return medic_begin(c, c->r[4], c->r[5] != 0); }                       // ENG 80065EEC
u32 sneak_begin(CPU* c) { return sneak_begin(c, c->r[4], c->r[5] != 0); }                       // ENG 80066234
u32 superbuddy_begin(CPU* c) { return superbuddy_begin(c, c->r[4], c->r[5] != 0); }             // ENG 80066464
u32 ghost_begin(CPU* c) { return ghost_begin(c, c->r[4], c->r[5] != 0); }                       // ENG 80066F90
u32 quadruped_begin(CPU* c) { return quadruped_begin(c, c->r[4], c->r[5] != 0); }               // ENG 80067444
u32 kicker_begin(CPU* c) { return kicker_begin(c, c->r[4], c->r[5] != 0); }                     // ENG 800689BC
u32 pack_animal_begin(CPU* c) { return pack_animal_begin(c, c->r[4], c->r[5] != 0); }           // ENG 800694B8
u32 careful_puncher_begin(CPU* c) { return careful_puncher_begin(c, c->r[4], c->r[5] != 0); }   // ENG 80069A00
u32 puncher_begin(CPU* c) { return puncher_begin(c, c->r[4], c->r[5] != 0); }                   // ENG 80069C24
u32 house_animal_begin(CPU* c) { return house_animal_begin(c, c->r[4], c->r[5] != 0); }         // ENG 80069D84
u32 biped_begin(CPU* c) { return biped_begin(c, c->r[4], c->r[5] != 0); }                       // ENG 8006A758
u32 fighter_begin(CPU* c) { return fighter_begin(c, c->r[4], c->r[5] != 0); }                   // ENG 8006BFE8

// The end of each: the unit, whether its place in memory is free again
void cyborg_end(CPU* c) { end_buddy(c, c->r[4], lists::frees_memory(c->r[5]), CYBORG); }        // ENG 80065284
void ninja_end(CPU* c) { end_buddy(c, c->r[4], lists::frees_memory(c->r[5]), NINJA); }          // ENG 800657BC
void medic_end(CPU* c) { end_buddy(c, c->r[4], lists::frees_memory(c->r[5]), MEDIC); }          // ENG 80065E4C
void sneak_end(CPU* c) { end_buddy(c, c->r[4], lists::frees_memory(c->r[5]), SNEAK); }          // ENG 80066194
void superbuddy_end(CPU* c) { end_buddy(c, c->r[4], lists::frees_memory(c->r[5]), SUPERBUDDY); }    // ENG 800663C4
void ghost_end(CPU* c) { ghost_end(c, c->r[4], lists::frees_memory(c->r[5])); }                 // ENG 80066F3C
void quadruped_end(CPU* c) { quadruped_end(c, c->r[4], lists::frees_memory(c->r[5])); }         // ENG 80067708
void kicker_end(CPU* c) { four_end(c, c->r[4], lists::frees_memory(c->r[5])); }        // ENG 80068924
void pack_animal_end(CPU* c) { four_end(c, c->r[4], lists::frees_memory(c->r[5])); }   // ENG 80069420
void careful_puncher_end(CPU* c) { careful_puncher_end(c, c->r[4], lists::frees_memory(c->r[5])); }      // ENG 80069960
void puncher_end(CPU* c) { two_end(c, c->r[4], lists::frees_memory(c->r[5])); }           // ENG 80069B8C
void house_animal_end(CPU* c) { two_end(c, c->r[4], lists::frees_memory(c->r[5])); }      // ENG 80069DC0
void biped_end(CPU* c) { two_end(c, c->r[4], lists::frees_memory(c->r[5])); }             // ENG 8006AA74
void fighter_end(CPU* c) { two_end(c, c->r[4], lists::frees_memory(c->r[5])); }           // ENG 8006C068

u32 quadruped_make_bare(CPU* c) { return quadruped_make_bare(c->r[4]); }    // ENG 800673E8
u32 biped_make_bare(CPU* c) { return biped_make_bare(c->r[4]); }            // ENG 8006A6FC

// An animal leaves the ground's square, and no one points at it any more
void animal_leaves(CPU* c) { lists::take_out_of_battle(c, c->r[4]); }        // ENG 80067774, 8006AB1C

// The answers that never change
u32 answers_unit(CPU*) { return KIND_UNIT; }          // ENG 80067764, 8006AB0C: what it is
u32 sorted_as_ghost(CPU*) { return thing::GHOST; }    // ENG 8006776C, 80069C58: what the computer takes it for. It lets those alone,
u32 sorted_as_animal(CPU*) { return thing::ANIMAL; }  // ENG 80069E58, 8006AB14: and not these
u32 can_do_nothing(CPU*) { return 0; }                // ENG 800673D8, 800673E0: a ghost with a crate. ENG 8006871C, 8006ACAC: a blow of an
                                                      // animal without one. ENG 80069B84, 80069D7C: a puncher puts nothing down
u32 always_can(CPU*) { return 1; }                    // ENG 80069B7C, 80069D74: a puncher opens nothing, but says it did;
                                                      // ENG 80069120: a kicker is always on foot
void spends_nothing(CPU*) {}                          // ENG 8006BC74: animals never run out of ammunition

}  // namespace species
