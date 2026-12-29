// scenery.h - what the rewrite's scenery_*.cpp share (family OURS_SCENERY, recomp/scenery.inc): houses, trees, fences, the
// teams' bases and their signs. The fields are in game_records.h (scenery, scenery_type).
//
// How it works in the game. A level's scenery stands in one row of records, made as the level loads. What a thing is goes by
// its type, a row of the level's STATICS.BIN, and by the name of its model. Nothing happens to a thing at rest: only what
// moves, swings, burns or is hurt is in a chain and gets a step. Broken, it stays as a wreck if its model has a second mesh,
// or it is gone.
#pragma once
#include "game/battle/maths/calculations.h"
#include "game/battle/effects/effects.h"
#include "game/battle/memory/game_records.h"
#include "game/battle/memory/lists.h"
#include "game/battle/physics/physics.h"
#include "game/battle/maths/random_numbers.h"
#include "game/recompiled/region.h"
#include "game/battle/weapons/shots.h"
#include "game/battle/teams/teams.h"
#include <algorithm>

namespace scenery_ours {

using maths::random_number;
using maths::Vector;
using shots::clear_flag;
using shots::copy_place;
using shots::set_flag;
using shots::write_vector;

const u32 FIRST = ra(0x800BD900u);               // -> the first of the scenery; the others follow it
const u32 COUNT = ra(0x800C04F4u);               // s16: how many there are
const u32 HANGAR_AT = ra(0x800BCAD0u);           // -> the battle's hangar, 0 none; known once the ground is read
u32 team_of_hangar(u32 from_the_end);            // -> the team of its units: one of the level's last groups
const u32 HOLE_COUNT = ra(0x800BCAD4u);          // how many holes its wrecked turrets have left,
const u32 HOLES = ra(0x800BFF8Cu);               // and where they are, a position each
constexpr u32 MOST_HOLES = 4;                    // as many as it has turrets
const u32 FIRST_MOVING = ra(0x800BFF84u);        // -> the first of the chain of what moves, 0 none
const u32 LOOKED_AT = ra(0x800BFF88u);           // which was looked at last for whether it hangs in the air
const u32 SPECIAL_COUNT = ra(0x800BFF38u), SPECIAL = ra(0x800BFF3Cu);   // those whose body is a shape of its own: how many, -> each
const u32 TYPE_COUNT = ra(0x800BFFACu), TYPES = ra(0x800BFFB0u);        // how many types, -> the first
const u32 SIREN_STEPS = ra(0x800BFF54u);         // for each team: how long the siren of its base has sounded, 0 it does not,
const u32 SIREN_SOUND = ra(0x800BFF64u);         // -> and its sound, 0 none
const u32 TEAM_COLOURS = ra(0x8004CF5Eu);        // for each team, the colour it plays with

const u32 BATTLE_CLOCK = ra(0x800C048Cu);        // in steps
const u32 BATTLE_TIME = ra(0x800C0490u);         // in ms
const u32 TEMPERATURE = ra(0x800B57C8u);         // of the place, in degrees
constexpr s32 A_DEGREE = 64;                     // of thing::warmth

// ---- the game's routines that more than one file calls
const u32 ROUTINE_GROUND_HEIGHT = ra(0x800AB6B0u);   // (-> a place)
const u32 ROUTINE_BODY_FOLLOWS = ra(0x80081BE8u);    // (a thing): its body goes where it is
const u32 ROUTINE_BODY_OFFSET = ra(0x8007E978u);     // (a body, -> the way from the thing's position to its middle)
const u32 ROUTINE_TURN_BODY = ra(0x80081318u);       // (a body, -> three angles)
const u32 ROUTINE_MATRIX_OF_ANGLES = ra(0x800B1000u); // (-> three angles, -> the 3 x 3 matrix to make of them)
const u32 ROUTINE_SHOW = ra(0x80084868u);            // (which of the ready-made effects, -> a place, -> its speed or 0)
const u32 ROUTINE_TOY_OF_ROW = ra(0x8007409Cu);      // (toy::row): the toy
const u32 ROUTINE_NEW_VEHICLE = ra(0x800F23F4u);     // (its number, -> a place): a vehicle that stands there
const u32 ROUTINE_CRATES_ON_PAD = ra(0x800E9CA0u);
const u32 ROUTINE_PAD_DESTROYED = ra(0x800E98ACu);   // (a pad): its base is gone, and its crates burst
const u32 ROUTINE_DROP_PILE = ra(0x800E500Cu);       // (a pad, a recipe, 1): the crates for it come down there
constexpr u32 LEAVES = 21, SMOKE = 20;               // two of the ready-made effects

inline s16 ground_height(CPU* c, u32 place) { return (s16)shots::call_game(c, ROUTINE_GROUND_HEIGHT, place); }

inline u32 count() { return (u32)(s16)mem_read16(COUNT); }
inline u32 at_place(u32 number) { return mem_read32(FIRST) + number * scenery::SIZE; }

// Every thing of the scenery, one after the other
template <class Do> void for_each(Do what) {
    const u32 all = count();
    for (u32 i = 0; i < all; i++) what(at_place(i));
}

inline bool has(u32 one, u32 flags) { return scenery::flags(one) & flags; }
inline bool is_of_type_with(u32 one, u32 type_flags) { return scenery_type::flags(scenery::type(one)) & type_flags; }
inline s32 life_left(u32 one) { return (s16)(thing::life(one) - thing::hurt(one)); }
inline u32 mesh_of(u32 one) { return model::mesh(figure::model(thing::skeleton(one))); }
// -> the team whose base it is, 0 none
inline u32 team_of_base(u32 one) { return scenery::base(one) ? pad::team(scenery::base(one)) : 0; }
// Only the teams that people play have sirens, and those have the first numbers: the game has room for eight, and what lies
// behind them is the chain of what moves
constexpr u32 SIRENS = 8;
static_assert(MOST_PLAYERS <= SIRENS);
inline bool can_have_siren(u32 its_team) { return its_team && team::number(its_team) < SIRENS; }
inline u32 siren_sound_at(u32 team_number) { return SIREN_SOUND + 4 * team_number; }
inline u32 siren_steps_at(u32 team_number) { return SIREN_STEPS + 2 * team_number; }
inline s32 middle_height(u32 body) { return (physics::top_of(body) + physics::bottom_of(body)) / 2; }

// ---- what one file asks of another
void start_moving(u32 one);                      // scenery_step.cpp: it gets a step from now on
void stop_moving(u32 one);
void measure_body(CPU* c, u32 one);              // scenery_load.cpp: by its model, whole or in ruins
void break_down(CPU* c, u32 one);                // scenery_break.cpp: its life is over
void leave_battle(CPU* c, u32 one);              // scenery_life.cpp
void begin_hangar(u32 one);                      // scenery_hangar.cpp
void step_hangar(CPU* c, u32 one);
void warn_other_chargers(u32 one);               // scenery_break.cpp: the teams of the other chargers are told of a blow
// The nearest, or the furthest, to a place with any of these flags; 0 none
enum class Which { NEAREST, FURTHEST };
u32 find(u32 place, u32 flags, u32 but_not, Which which);   // scenery_find.cpp
// A new unit of the level's own, of this type, for one of its groups, that the computer steers. Then it is to be placed, and
// to join (scenery_hangar.cpp)
u32 new_guard(CPU* c, u32 type, u32 group);
void join_group(CPU* c, u32 guard, u32 group);

} // namespace scenery_ours
