// species.h - what the rewrite's species_*.cpp share (family OURS_SPECIES, recomp/species.inc): the units that are more than
// a plain Buddy. Each species has a table of the game's routines (own_routine, units.h) that begins as the Buddy's, and
// puts its own in some of the places: how it is born, strikes, arrives, dies, what it does with a crate.
//   species_new.cpp          a new unit of a type, by the species that type is of
//   species_birth.cpp        how each of them is made and unmade
//   species_buddies.cpp      cyborgs, ninjas, medics and the ones that sneak
//   species_superbuddy.cpp   the superbuddy, which flies in
//   species_ghost.cpp        the ghost that comes in place of a team's last Buddy
//   species_animals.cpp      what all animals do: crates, dying, blows
//   species_touch.cpp        what an animal walks into
//   species_four_legs.cpp    the animals on four legs,
//   species_two_legs.cpp     and those on two
//   species_house.cpp        those of the latter that live in a house
#pragma once
#include "game/battle/maths/calculations.h"
#include "game/battle/memory/game_records.h"
#include "game/battle/maths/random_numbers.h"
#include "game/recompiled/region.h"
#include "game/battle/weapons/shots.h"
#include "game/battle/memory/stack_room.h"
#include "species_routines.h"
#include "units.h"

namespace species {

using maths::random_number;
using maths::Vector;
using shots::clear_flag;
using shots::set_flag;

inline void end_for_good(CPU* c, u32 thing) { call_own(c, thing, own_routine::END, shots::END_FOR_GOOD); }

// ---------------------------------------------------------------- the game's routines and places that several of them use
const u32 ROUTINE_FREE_FIGURE = ra(0x800AE058u);      // (an animated figure)
const u32 ROUTINE_FREE_DRAWN = ra(0x800ADAB0u);       // (what was drawn for a thing)
const u32 ROUTINE_SET_CONTROL = ra(0x80057FB4u);      // (a unit, unit::BY_PLAYER or BY_COMPUTER, 0)
const u32 ROUTINE_DIE = ra(0x80061440u);              // (a unit): as a Buddy does
const u32 ROUTINE_ROUND = ra(0x80055600u);            // (a unit): its step, but for what only Buddies do
const u32 ROUTINE_TURN = ra(0x8005F4E8u);             // (a unit): a Buddy's step
const u32 ROUTINE_FIND_CLIP = ra(0x80095F4Cu);        // (moves, which of them, a category) -> the move (clip), 0 none
const u32 ROUTINE_BACK_IN_PLACE = ra(0x80076970u);    // (a unit): if it was launched it is not any more
const u32 ROUTINE_SHOW_AGAIN = ra(0x800779A8u);       // (a thing): it was invisible and comes in sight in a ring of puffs
const u32 ROUTINE_WEAPON_READY = ra(0x80105A04u);     // (what is in a hand) -> not 0: it could shoot now
const u32 ROUTINE_GROUND_HEIGHT = ra(0x800AB6B0u);    // (-> a place) -> how high the ground is there
const u32 ROUTINE_POSE_OF_BONE = ra(0x800ADED8u);     // (a pose file, a frame, -> its angles and its place, a bone)
const u32 ROUTINE_EFFECT_AT = ra(0x80084868u);        // (which, -> where, -> which way, 0 none)
const u32 ROUTINE_NEW_EFFECT = ra(0x80084314u);       // () -> a free place for an effect, 0 none
const u32 ROUTINE_NEW_SPARK = ra(0x800843E4u);        // () -> a free place for a small one, 0 none
const u32 ROUTINE_TAKE_PLACE = ra(0x80106E34u);       // () -> a free place of the list of shots, 0 none
const u32 ROUTINE_TIE = ra(0x800725A4u), ROUTINE_UNTIE = ra(0x80074B50u); // (who points, at what)
const u32 POSE_FILES = ra(0x800BFFECu);               // -> each pose file in memory
const u32 STEPS_NOW = ra(0x800BDF98u);                // the steps of the rules since the battle began

// ---------------------------------------------------------------- how they begin and end (species_birth.cpp)
// A free record becomes a new unit of the species. in_battle: others may watch it. -> the same record
using Begin = u32(CPU* c, u32 record, bool in_battle);
Begin plain_buddy_begin, commando_begin, cyborg_begin, ninja_begin, medic_begin, sneak_begin, superbuddy_begin, ghost_begin;
Begin quadruped_begin, kicker_begin, pack_animal_begin;
Begin biped_begin, puncher_begin, careful_puncher_begin, house_animal_begin, fighter_begin;
// It is no more. free_memory: its place in memory can be another's
void ghost_end(CPU* c, u32 ghost, bool free_memory);
void quadruped_end(CPU* c, u32 one, bool free_memory);
void careful_puncher_end(CPU* c, u32 one, bool free_memory);

// ---------------------------------------------------------------- what they say
constexpr u32 HURTS_ANOTHER = 53, EFFORT = 54;        // sounds: Buddies strike a crate or pump up an enemy; heal, and fly up
constexpr u32 ANIMAL_CRY = 56, ANIMAL_DIES = 58, STRIKES = 59;

// ---------------------------------------------------------------- what several of them ask (species_animals.cpp)
inline u32 type_number(u32 one) { return unit_type::number(unit::type(one)); }
inline bool is_dying(u32 one) { return unit::state_flags(one) & unit::DYING; }
inline s32 life_left(u32 one) { return (s16)(unit::life(one) - unit::hurt(one)); }
inline bool is_in_the_dark(u32 one) { return unit::effect_flags(one) & unit::OUT_OF_SIGHT; }
u32 crate_ahead(CPU* c, u32 one, s32 aside);          // -> the crate in front of it, or so far round to one side; 0 none
bool first_crate_ahead(CPU* c, u32 one, bool (*is_wanted)(u32 crate), u32& found); // straight ahead, then to both sides: whether
                                                      // one is wanted. `found`: the last that was looked at, 0 none
void view_goes_back(CPU* c, u32 followed);            // from whom it showed arriving, to whom the player steers (species_buddies.cpp)
void view_goes_back_from(CPU* c, u32 arrived, u32 followed);      // if it does show that one
void put_load_away(CPU* c, u32 one);                  // it does not point at what it carries any more
u32 pose_file_of(u32 one);                            // the file with all its poses
void show_spark(CPU* c, u32 from, u32 to, u32 size, u32 steps);   // a flash between two places

// ---------------------------------------------------------------- blows
struct Bones { u32 first, second; };
inline Bones hands_of(u32 one) { return {unit::striking_bones(one, 0), unit::striking_bones(one, 1)}; }
inline Bones feet_of(u32 one) { return {unit::striking_bones(one, 2), unit::striking_bones(one, 3)}; }
void throw_both(CPU* c, u32 one, Bones bones, u32 its_part);      // two blows at once
void go_on_to_next_blow(u32 one);

// ---------------------------------------------------------------- what it walks into (species_touch.cpp)
void meet_things_on_four_legs(CPU* c, u32 one);
void meet_things_on_two_legs(CPU* c, u32 one);
void step_on_two_legs(CPU* c, u32 one);               // all of its step (species_two_legs.cpp)

// ---------------------------------------------------------------- a new one of a type (species_new.cpp)
u32 new_buddy(CPU* c, u32 type);                      // 0: no Buddy is of that type
u32 new_placed_unit(CPU* c, u32 type);                // that the level places. 0: none can be made
bool is_placed_as_animal(u32 type);                   // does the level's unit of this type take a place among the animals?

// ---------------------------------------------------------------- its house (species_house.cpp)
// The scenery an animal of the kinds that have one lives in, 0 none: the place where others keep whom they are after
inline u32 house_of(u32 one) { return unit::goal_unit(one); }
bool can_be_lived_in(CPU* c, u32 thing);

// ---------------------------------------------------------------- what stands in the tables of routines (own_routine, units.h)
// ARRIVE, a step of its way into the battle: whether it is in it now
bool cyborg_arrive(CPU* c, u32 cyborg);
bool ninja_arrive(CPU* c, u32 ninja);
bool sneak_arrive(CPU* c, u32 sneak);
bool superbuddy_arrive(CPU* c, u32 superbuddy);

// TURN, its step
void medic_step(CPU* c, u32 medic);
void superbuddy_step(CPU* c, u32 superbuddy);
void ghost_step(CPU* c, u32 ghost);
void four_step(CPU* c, u32 one);
void house_animal_step(CPU* c, u32 one);
void cyborg_hurt_step(CPU* c, u32 cyborg);            // HURT_STEP, when it is hurt

// BLOW -> which move it strikes with (activity), 0 none
u32 ninja_strike(CPU* c, u32 ninja);
u32 medic_strike(CPU* c, u32 medic);                  // or treats whom it holds with
u32 four_strike(CPU* c, u32 one);
u32 pack_animal_strike(CPU* c, u32 one);
u32 two_strike(CPU* c, u32 one);
u32 two_strike_loud(CPU* c, u32 one);
u32 fighter_strike(CPU* c, u32 one);

// HOP, it jumps -> which move its legs do (activity)
u32 ninja_hop(CPU* c, u32 ninja);
u32 superbuddy_hop(CPU* c, u32 superbuddy);           // it flies up; 1: with no move of its own

// LIFT, PUT_DOWN and HOLD_LOAD, with a crate or whatever it carries
bool ninja_lift(CPU* c, u32 ninja);
bool four_lift(CPU* c, u32 one);
u32 two_lift(CPU* c, u32 one);                        // -> not 0: it has it, or found one it can't take
void four_put_down(CPU* c, u32 one);
u32 two_put_down(CPU* c, u32 one);                    // -> how that went
u32 house_animal_put_down(CPU* c, u32 one);           // -> the same
void superbuddy_hold_load(CPU* c, u32 superbuddy);    // in its hand
void pack_animal_hold_load(CPU* c, u32 one);          // on its back

// OPEN_CRATE, and what an animal does with the one in front of it instead: whether it has
bool four_use_crate(CPU* c, u32 one);
u32 two_use_crate(CPU* c, u32 one);
bool two_open_crate(CPU* c, u32 one);
bool sniff_crate(CPU* c, u32 one);
bool toss_crate(CPU* c, u32 one);
bool smash_crate(CPU* c, u32 one);

// DIE
void die_with_weapon(CPU* c, u32 one);                // a superbuddy or a ghost: what it has in its hands is gone with it
void quadruped_die(CPU* c, u32 one);
void four_die(CPU* c, u32 one);
void two_die(CPU* c, u32 one);

void four_find_bones(CPU* c, u32 one);                // FIND_BONES, when it has a new picture

}  // namespace species
