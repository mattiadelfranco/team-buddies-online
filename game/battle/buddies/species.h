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
#include "game/battle/memory/game_records.h"
#include "game/recompiled/region.h"
#include "game/battle/weapons/shots.h"
#include "game/battle/memory/stack_room.h"
#include "units.h"

namespace species {

using shots::set_flag;
using shots::clear_flag;
using shots::Vector;
using shots::random_number;

// ---------------------------------------------------------------- calling the game's routines
// The registers stay as they were
inline u32 ask(CPU* c, u32 routine, u32 first = 0, u32 second = 0, u32 third = 0, u32 fourth = 0) {
    return shots::call_game(c, routine, first, second, third, fourth);
}
// One of the routines in the table of who is asked
inline u32 ask_own(CPU* c, u32 one, const Field<u32>& routine, u32 first = 0, u32 second = 0, u32 third = 0) {
    const u32 routines = thing::routines(one);
    const s32 adjust = (s16)mem_read16(routine.at(routines) - 4);
    return ask(c, routine(routines), one + adjust, first, second, third);
}
inline void end_for_good(CPU* c, u32 thing) { ask_own(c, thing, own_routine::END, shots::END_FOR_GOOD); }

// ---------------------------------------------------------------- the game's routines and places that several of them use
const u32 ROUTINE_BEGIN_BUDDY = ra(0x8005EFA8u);      // (a record, is it in the battle): unit_begin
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
const u32 ROUTINE_ANGLE_OF = ra(0x80022E5Cu);         // (x, z) -> the angle of that direction
const u32 ROUTINE_GROUND_HEIGHT = ra(0x800AB6B0u);    // (-> a place) -> how high the ground is there
const u32 ROUTINE_POSE_OF_BONE = ra(0x800ADED8u);     // (a pose file, a frame, -> its angles and its place, a bone)
const u32 ROUTINE_SOUND = ra(0x800402E0u);            // (which, -> where, how loud) -> that sound
const u32 ROUTINE_STOP_SOUND = ra(0x8003E4B4u);       // (a sound)
const u32 ROUTINE_EFFECT_AT = ra(0x80084868u);        // (which, -> where, -> which way, 0 none)
const u32 ROUTINE_NEW_EFFECT = ra(0x80084314u);       // () -> a free place for an effect, 0 none
const u32 ROUTINE_NEW_SPARK = ra(0x800843E4u);        // () -> a free place for a small one, 0 none
const u32 ROUTINE_TAKE_PLACE = ra(0x80106E34u);       // () -> a free place of the list of shots, 0 none
const u32 ROUTINE_TIE = ra(0x800725A4u), ROUTINE_UNTIE = ra(0x80074B50u); // (who points, at what)
const u32 POSE_FILES = ra(0x800BFFECu);               // -> each pose file in memory
const u32 STEPS_NOW = ra(0x800BDF98u);                // the steps of the rules since the battle began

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

bool is_placed_as_animal(u32 type);                   // a new one that the level places (species_new.cpp)

// ---------------------------------------------------------------- its house (species_house.cpp)
// The scenery an animal of the kinds that have one lives in, 0 none: the place where others keep whom they are after
inline u32 house_of(u32 one) { return unit::goal_unit(one); }
bool can_be_lived_in(CPU* c, u32 thing);

}  // namespace species
