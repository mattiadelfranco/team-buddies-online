// scenery.h - what the rewrite's scenery_*.cpp share (family OURS_SCENERY, recomp/scenery.inc): houses, trees, fences, the
// teams' bases and their signs. The fields are in game_records.h (scenery, scenery_type).
//
// How it works in the game. A level's scenery stands in one row of records, made as the level loads. What a thing is goes by
// its type, a row of the level's STATICS.BIN, and by the name of its model. Nothing happens to a thing at rest: only what
// moves, swings, burns or is hurt is in a chain and gets a step. Broken, it stays as a wreck if its model has a second mesh,
// or it is gone.
//
// CPU* stays only in what still calls a routine that is not a normal function yet: an effect's, a crate's, a unit's, or the one
// that a thing's own table names.
#pragma once
#include "game/battle/maths/calculations.h"
#include "game/battle/effects/effects.h"
#include "game/battle/memory/game_records.h"
#include "game/battle/memory/lists.h"
#include "game/battle/physics/physics.h"
#include "game/battle/pictures/thing_pictures.h"
#include "game/battle/maths/random_numbers.h"
#include "game/recompiled/region.h"
#include "game/battle/weapons/shots.h"
#include "game/battle/teams/teams.h"
#include "ground.h"
#include "scenery_routines.h"
#include <algorithm>

namespace scenery_ours {

using maths::random_number;
using maths::Vector;
using terrain::ground_under;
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

const u32 BATTLE_CLOCK = ra(0x800C048Cu);        // in steps
const u32 BATTLE_TIME = ra(0x800C0490u);         // in ms
const u32 TEMPERATURE = ra(0x800B57C8u);         // of the place, in degrees
constexpr s32 A_DEGREE = 64;                     // of thing::warmth

// ---- routines of other families that more than one file calls, by their addresses
const u32 ROUTINE_SHOW = ra(0x80084868u);            // (which of the ready-made effects, -> a place, -> its speed or 0)
const u32 ROUTINE_NEW_VEHICLE = ra(0x800F23F4u);     // (its number, -> a place): a vehicle that stands there
constexpr u32 LEAVES = 21, SMOKE = 20;               // two of the ready-made effects

inline Vector place_of(u32 one) { return shots::vector_at(one + thing::POSITION); }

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

// ---- how it begins and ends, and what it answers (scenery_life.cpp)
void make(CPU* c, u32 one, bool in_battle);      // a record without a model yet. in_battle: others may watch it
void end(CPU* c, u32 one);
void leave_battle(CPU* c, u32 one);              // nothing meets it any more and it takes no more steps
u32 sort_of(u32 one);                            // what the computer takes it for (thing::Sort)
u32 points_of(u32 one);                          // what it is worth
void forget(u32 one, u32 gone);                  // something it may point at is no more
void point_out(u32 one, u32 order, u32 steps);   // a player's order is about it, and it flashes to show that
void let_in(u32 one, u32 who);                   // that unit is inside from now on, 0 none
void let_out(u32 one, u32 who);                  // and no longer, if it was

// ---- what is made ready as a level loads (scenery_load.cpp)
void begin_level();
void read_types(u32 file);                       // -> the level's STATICS.BIN
void set_type(u32 one, s32 number);              // it has its model by now
void measure_body(CPU* c, u32 one);              // its body, by its model, whole or in ruins
void ruin_bases();                               // on some maps they are in ruins from the start
void set_up_goals();                             // in a battle with goals each gets a team, and so does what stands around it
void choose_gifts();                             // what broken scenery leaves behind is something the piles of this battle give too

// ---- its step (scenery_step.cpp)
void start_moving(u32 one);                      // it gets a step from now on
void stop_moving(u32 one);
void step_all(CPU* c);                           // a step of all the scenery
bool step(CPU* c, u32 one);                      // -> whether it is at rest, and needs no more steps
void swing(u32 one, u32 axis);
bool spring_up(u32 one);                         // pressed flat it is as much wider as it is lower. -> whether it still springs

// ---- it is hit, and its life is over (scenery_hit.cpp, scenery_break.cpp)
void take_blow(CPU* c, u32 one, u32 what);       // from a shot, a vehicle that rams it, the ball of a Bomb Ball battle
void break_down(CPU* c, u32 one);
void let_crates_out(CPU* c, u32 one);            // those hidden in it
thing_pictures::Row splinter_colours(u32 one);   // each of its splinters has one of these sixteen (scenery_colours.cpp)
// A charger is a base that several teams share
void charger_is_gone(CPU* c, u32 one);           // the computer's teams have another from now on, or lose their pads with the last
void warn_other_chargers(u32 one);               // the teams of the others are told of a blow

// ---- the hangar, and a unit beside a beacon (scenery_hangar.cpp)
void begin_hangar(u32 one);
void mount_turrets(CPU* c, u32 one);             // where its model has places for them, each looking outwards
void leave_hole(u32 one, u32 wreck);             // of one of its turrets; with the last one it can be hurt
void step_hangar(CPU* c, u32 one);
void step_holes(CPU* c, u32 one);
void bring_beside(CPU* c, u32 one, u32 rider);   // the unit, and what it rides, comes to stand by it, on the side it comes from
// A new unit of the level's own, of this type, for one of its groups, that the computer steers. Then it is to be placed, and
// to join
u32 new_guard(CPU* c, u32 type, u32 group);
void join_group(CPU* c, u32 guard, u32 group);

// ---- what is asked about it (scenery_find.cpp)
// The nearest, or the furthest, to a place with any of these flags; 0 none
enum class Which { NEAREST, FURTHEST };
u32 find(const Vector& place, u32 flags, u32 but_not, Which which);
u32 count_with(u32 flags);                       // how many have one of these. The computer's units ask for beacons with it
// Of what has a body of a shape of its own: the nearest that a line meets which goes so high over each, or else `so_far`
physics::Nearest first_met(physics::Nearest so_far, const Vector& from, const Vector& to, u32 but_not, u32 height);
// The push of someone who stands on it and goes some way: something that swings pushes them more, the higher they are the more,
// unless they go against it
Vector pushed_off(u32 one, const Vector& place, const Vector& push, const Vector& going);

} // namespace scenery_ours
