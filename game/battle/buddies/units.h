// units.h - shared by the files of the units family (units.cpp and unit_*.cpp): the game's arithmetic on directions, and
// what one file asks of another.
#pragma once
#include "game/battle/crates/crates.h"
#include "game/battle/items/powerup_routines.h"
#include "game/battle/maths/calculations.h"
#include "game/battle/memory/game_records.h"
#include "game/console/psx.h"
#include "game/recompiled/region.h"
#include "species_types.h"
#include "unit_routines.h"

constexpr u32 LOUDEST = 4095;
// -> 0: it says something else already
inline u32 say(CPU* c, u32 buddy, u32 sound) {
    return type_of_unit(buddy).say(c, buddy, sound, LOUDEST);
}

// The crate in its arms flies off the way the unit looks; the unit still points at it
inline void fling_carried(CPU* c, u32 buddy, u32 speed, s32 upwards) {
    crates::fly_off(c, unit::carries(buddy), (u16)unit::facing(buddy), (s16)speed, (s16)upwards);
}

constexpr s16 SHIELD = 68;                     // a power-up, as a toy
inline bool is_unharmed(u32 buddy) {
    return (s16)powerup_slot(buddy, SHIELD) == SHIELD || unit::state_flags(buddy) & unit::UNHARMED ||
           unit::effect_flags(buddy) & unit::TELEPORTS;
}

// ---------------------------------------------------------------- angles and directions
constexpr s32 ANGLE_MASK = 0xFFF, HALF_TURN = 2048;

struct Flat { s32 x, z; };                     // a direction, a speed or a push over the ground, without its height

// The console keeps the low 32 bits of a product, and some of these overflow on purpose or not: the same here.
inline s32 product(s32 a, s32 b) { return (s32)((u32)a * (u32)b); }
inline s32 dot(Flat a, Flat b) { return product(a.x, b.x) + product(a.z, b.z); }

inline Flat direction_at(u32 angle) { return {maths::sine((s32)angle), maths::cosine((s32)angle)}; }

struct Space { s32 x, y, z; };                 // the same with its height, up is negative

inline s32 clamp_16(s32 number) { return number > 32767 ? 32767 : number < -32768 ? -32768 : number; }

// A way turned round the upright axis, as the console's coprocessor does it
inline Space turned(Space way, Flat angle) {
    return {clamp_16((angle.z * way.x + angle.x * way.z) >> 12), way.y, clamp_16((angle.z * way.z - angle.x * way.x) >> 12)};
}

// The console squares three numbers of 16 bits; what does not fit is cut off
inline u32 length_squared(Space way) {
    const s32 x = (s16)way.x, y = (s16)way.y, z = (s16)way.z;
    return (u32)(x * x) + (u32)(y * y) + (u32)(z * z);
}

// The game keeps a place or a speed in four 16-bit numbers, the last unused, and clears them two at a time
inline void clear_vector(u32 vector) {
    mem_write32(vector, 0);
    mem_write32(vector + 4, 0);
}

const u32 MAP_LEAST = ra(0x80119BF8u), MAP_MOST = MAP_LEAST + 8;   // the battlefield's first and last place, a position each

// One step of a turn towards an angle the short way round, `most` at a time. Near enough it is the wanted angle.
inline s32 turn_towards(s32 angle, s32 wanted, s32 most) {
    const s32 difference = wanted - angle;
    const s32 distance = difference < 0 ? -difference : difference;
    if (distance <= most) return wanted;
    const bool upwards = difference >= 0 ? difference < HALF_TURN : difference < -HALF_TURN;
    return (angle + (upwards ? most : -most)) & ANGLE_MASK;
}

// ---------------------------------------------------------------- a unit's hands and feet (units.cpp)
u32 top_speed_of(u32 buddy);                   // how fast it may run, before the ground has its say
void find_footing_on_ground(u32 buddy); // notes how the ground takes a unit that stands on it, and what its power-up makes of that
void find_footing_in_air(u32 buddy);   // the same for a unit in the air

// ---------------------------------------------------------------- a unit's target (unit_target.cpp)
constexpr s32 ARMS_LENGTH = 640;               // nearer than this is near enough for any weapon, and for none

// In some moves, once begun, a target stays in reach whatever it does
inline bool keeps_reach(u32 buddy) {
    return (unit::busy(buddy, unit::UPPER) & activity::ATTACKS_ABOVE) || (unit::busy(buddy, unit::LEGS) & activity::KICK);
}
void set_in_reach(u32 buddy, bool in_reach);
s32 reach_of(u32 weapon);                      // how near its target must be for a unit with this weapon to use it
void let_target_go(u32 buddy);                 // from its next aim on it turns back to look ahead

// ---------------------------------------------------------------- holding another unit (unit_hold.cpp)
void grab(CPU* c, u32 buddy, u32 other);       // it catches the other, 0 none, and lets go the one it had

// ---------------------------------------------------------------- a unit's moves (unit_moves.cpp)
// The clip at a place of its category's chain (moveset). Where there is none the category's first, or else the first idle
// move; only of the deaths there may be none, 0
u32 find_clip(u32 moves, u32 place, u32 category);
void play_whole_body(u32 buddy, u32 the_clip); // it makes this move from now on, with all of its body, and does nothing else meanwhile

// ---------------------------------------------------------------- what is seen of a unit
struct Cloud { u32 look, size, colour, last_colour, picture = 3; };   // from the first of these colours it goes to the last as it fades
// -> what is drawn of it, 0 nothing. `speed`: -> where it drifts, 0 nowhere (unit_ground.cpp)
u32 show_cloud(u32 effect, u32 place, u32 speed, const Cloud& cloud);
// A sign with this icon (toy::icon) over a place, for whoever sees it. `movement`: one of the ways the game lets a sign
// drift; `last_colour`: from white it fades to that (unit_ground.cpp)
void show_sign(CPU* c, u32 place, u32 icon, u32 movement, u32 last_colour);
void follow_in_view(CPU* c, u32 view, u32 one); // a view follows this unit from now on, 0 no one, with all its panels (team_views.cpp)
void show_burst_of_light(u32 place, u32 look, u32 size);   // (unit_dying.cpp)
void free_picture(u32 picture);                 // what a unit is drawn from (figure) is no more (unit_end.cpp)
void give_view_back(CPU* c, u32 followed);     // the view of its team follows this unit again, with all its panels (unit_hit.cpp)

// ---------------------------------------------------------------- what units of other species do as well (species.h)
void begin_any_unit(CPU* c, u32 one, u32 in_battle);   // all that Buddies and animals have, as in a new one (unit_birth.cpp)
void give_body_size(u32 one);                  // a pillar, as thick and as high as a Buddy,
void give_body(u32 one);                       // with its middle that much over its feet (both the same file)
bool is_late_for_next_blow(u32 one);           // its last one was so long ago that it begins with the first again (unit_strike.cpp)
void note_time_of_blow(u32 one);
void hide_weapon(u32 one);                     // what it has in its hands is not seen while it strikes
void throw_blow(CPU* c, u32 one, u32 bone, u32 its_part);  // the blow is a shot, there is none when the battle has too many;
                                               // `its_part` moves for it, unit::UPPER or LEGS (the same file)
enum LoadGrip { IN_BOTH_HANDS, IN_ONE_HAND };
void hold_load(CPU* c, u32 buddy, LoadGrip grip);      // puts what it carries where its hands are (unit_carry.cpp)
void hide_load_while_looking(u32 buddy);       // while its player looks about, what it carries is not seen
s16 top_of(u32 of_body);                       // the height of its highest point (unit_bump.cpp)
bool is_on_map(s16 x, s16 z);                  // the same file, and so are these
void stand_on(CPU* c, u32 one, u32 thing);     // it has come down on it
void stand_on_nothing(u32 one);
constexpr u32 PUMPED_FULL = 3072;              // of unit::swollen: it does not feel scenery, but bursts on what pricks
constexpr s16 BOUNCE_UPWARDS = -8960;          // how it leaves the head of another it came down on,
constexpr s32 BOUNCE_SPEED = 35;               // and how fast ahead, in 64ths of a direction's 4096
constexpr s32 GAP = 2;                         // left between two bodies when one is put beside the other

// ---------------------------------------------------------------- parts of a unit's turn
bool bump_into_things(CPU* c, u32 buddy);      // what its body is in after its step; true: it burst (unit_bump.cpp)
void hold_load_over_pad(CPU* c, u32 buddy);    // the same file
void show_edge_glow(s32 x, s32 y, s32 z);   // the edge of the battlefield glows at this place (unit_step.cpp)
bool unit_changes_weapons(u32 buddy);          // or it keeps the one it came with (unit_pick_up.cpp)
void pick_up_things(CPU* c, u32 buddy);        // the thing that lies where it stands (unit_pick_up.cpp)

// ---------------------------------------------------------------- what happens to a unit, from its beginning to its end
// Each does what its comment in the .cpp says. The old forms with nothing but a CPU* are in unit_routines.h
// its record, its team, its picture (unit_birth.cpp, unit_end.cpp)
u32 unit_make_bare(u32 buddy);                 // a place in the list of units, nothing in it yet -> the same
u32 unit_begin(CPU* c, u32 buddy, bool is_in_battle);  // a Buddy without type or team -> the same
void unit_find_bones(u32 buddy);
void unit_new_picture(u32 buddy);
void unit_set_team(u32 buddy, u32 its_team);   // and it stands on that team's pad
void unit_come_back(CPU* c, u32 waiting);              // a unit the level placed; waiting: its unit_return
void unit_forget(CPU* c, u32 buddy, u32 gone);         // it points no more at a thing that is no more
void unit_end(CPU* c, u32 buddy, bool free_place);     // free_place: its place in the list can be taken again
// the same two for the part of a unit that walks and thinks, all there is of one that is no Buddy
void unit_forget_as_walker(CPU* c, u32 buddy, u32 gone);
void unit_end_as_walker(CPU* c, u32 buddy);
void unit_end_picture(u32 buddy);              // it is not drawn any more

// its way into the battle, who steers it, its weapon (unit_arrive.cpp, unit_command.cpp, unit_aim.cpp)
bool unit_arrive(CPU* c, u32 buddy);                   // a step -> it is in the battle
void unit_set_control(CPU* c, u32 buddy, u32 by);      // unit::BY_PLAYER, unit::BY_COMPUTER or 0
void unit_press_fire(CPU* c, u32 buddy, u32 moves);    // moves: -> what it is to do in this step, activity in 16 bits
void unit_aim(u32 buddy, bool holds_on);       // holds_on: its player keeps it on the target
void unit_feel_ground(CPU* c, u32 buddy);              // (unit_ground.cpp)

// what it carries (unit_crates.cpp, unit_carry.cpp)
bool unit_lift_crate(CPU* c, u32 buddy);               // the one in front of it -> it has it in its arms
u32 unit_put_down(CPU* c, u32 buddy);                  // -> how high that came to be
bool unit_open_crate(CPU* c, u32 buddy);               // the one in front of it -> it is open
void unit_place_load(CPU* c, u32 buddy);
void unit_place_to_put_down(u32 buddy, u32 answer);    // answer: -> a position, which is written
bool unit_is_at_square(CPU* c, u32 buddy, u32 square); // put down now its load would come down there, on its team's pad

// another unit that it holds up, or that holds it (unit_hold.cpp, unit_carry.cpp); grab is above
void unit_hold_up(CPU* c, u32 buddy);
void unit_hold_step(CPU* c, u32 buddy, u32 pressed);   // pressed: buttons
void unit_throw(CPU* c, u32 thrower, u32 thrown);
void unit_thrown_step(CPU* c, u32 buddy);
void unit_pull(u32 buddy, u32 to, u32 strength);       // to: -> a position

// how it is hurt and dies (unit_hit.cpp, unit_harm.cpp, unit_death.cpp, unit_dying.cpp, unit_burst.cpp)
void unit_hit(CPU* c, u32 buddy, u32 what);
void unit_struck(CPU* c, u32 buddy, u32 what);         // only what it does to its body: all there is of it for one that is no Buddy
bool unit_take_harm(CPU* c, u32 buddy, u32 taken);     // -> that was more life than it had left
void unit_dizzy_step(CPU* c, u32 buddy);
void unit_life_step(CPU* c, u32 buddy);
void unit_pain_step(CPU* c, u32 buddy);
void unit_die(CPU* c, u32 buddy);
void unit_dying_step(CPU* c, u32 buddy);
void unit_fall_and_vanish(CPU* c, u32 buddy);          // a step of the same for one that is no Buddy
void unit_burst(CPU* c, u32 buddy);

// ---------------------------------------------------------------- what a unit does in its turn, and what others ask of it
// its turn in a step of the rules: all it does, and what it bumps into (unit_turn.cpp); the first without the second (unit_round.cpp)
void unit_turn(CPU* c, u32 buddy);
void unit_round(CPU* c, u32 buddy);
void unit_show_outcome(CPU* c, u32 buddy);             // the battle is over: it is glad or sad about it (unit_outcome.cpp)

// where it looks and walks (unit_look.cpp, unit_step.cpp, unit_swollen.cpp, units.cpp, unit_route.cpp)
void unit_look_about(u32 buddy, u32 its_camera, u32 pressed, u32 held);    // pressed, held: buttons
void unit_look_while_waiting(CPU* c, u32 buddy);       // the battle waits
void unit_step(u32 buddy);
void unit_swollen_step(u32 buddy);             // pumped up, it floats
void unit_steer(u32 buddy);
void unit_sidestep(u32 buddy);                         // steered while it aims
void unit_no_push(u32 buddy);
u32 unit_jump(u32 buddy);                              // -> 0x8000
u32 unit_type_push(u32 buddy);                         // its type's: unit_type::push,
u32 unit_warmth_kept(u32 buddy);                       // and unit_type::warmth_kept
void unit_nearest_stop(CPU* c, u32 buddy, u32 where_to_write);     // of its route, a place is written: to begin with,
void unit_next_stop(CPU* c, u32 buddy, u32 where_to_write);        // to go to now,
void unit_first_stop(CPU* c, u32 buddy, u32 where_to_write);       // the one its round starts from,
void unit_any_stop(u32 buddy, u32 where_to_write);                 // or any one
u32 unit_tunnel_ahead(u32 buddy, s32 how_far);             // -> the open tunnel on its way, 0 none

// its moves (unit_moves.cpp); part: unit::UPPER or unit::LEGS
void unit_ask_moves(u32 buddy, u16 all);               // all: activity, what it is to do from this step on
void unit_choose_move(CPU* c, u32 buddy, u32 part);
void unit_animate(CPU* c, u32 buddy);
void unit_stand_idle(u32 buddy);
void unit_idle_move(u32 buddy);
void unit_hands_overhead(u32 buddy);

// its target and its blows (unit_target.cpp, unit_strike.cpp)
// What is looked for as a target, and where
constexpr u32 BASES_ONLY = 0x400;                    // of the scenery only the bases; with KIND_SCENERY's own bit it says nothing
struct TargetSearch {
    u32 seeker;
    u32 most, nearby;                                 // how far it looks; and so near, the direction does not matter
    s32 half_angle;                                  // how far to each side of its facing
    u32 kinds;                                       // a bit for each kind of thing, and BASES_ONLY
    u32 own_pad;                                     // given one: no crate that stands on it, no one of the own team, no other pad
    u32 spared_team;                                 // its units and its base are no targets
};
u32 unit_best_target(CPU* c, const TargetSearch& search);   // -> 0 none (unit_target.cpp)
u32 take_target(CPU* c, u32 buddy, u32 target);        // aims at it from now on, or at nothing with 0 -> how good a one it is
u32 unit_pick_target(CPU* c, u32 buddy);               // for a player's -> take_target's verdict
bool unit_face_target(u32 buddy);                      // -> it has one
u32 unit_strike(CPU* c, u32 buddy);                    // -> which move it strikes with, activity
u32 unit_strike_in_turn(CPU* c, u32 buddy);            // the same for a unit of the teams

// orders, and who sees it (unit_orders.cpp)
bool unit_give_order(CPU* c, u32 buddy, u32 other, u32 order, u32 vote);    // -> the other takes it
bool unit_take_order(CPU* c, u32 buddy, u32 giver, u32 order, u32 vote);    // -> its mind has it
bool unit_hears_orders(u32 buddy);                     // -> an order given to it would be taken
bool unit_hidden_from(u32 buddy, u32 who_looks, bool even_laden);
bool unit_carries(u32 buddy);                          // a crate (units.cpp)

// vehicles and what it comes with, power-ups, thieves (unit_ride.cpp, unit_powerup.cpp, unit_rob.cpp)
void unit_look_for_seat(CPU* c, u32 buddy);
void unit_get_in(u32 buddy, u32 the_vehicle, u32 seat);
void unit_get_out(CPU* c, u32 buddy);
void unit_equip(CPU* c, u32 buddy);
bool unit_take_powerup(CPU* c, u32 buddy, u32 lying);  // -> it has taken it
void unit_end_powerup(u32 buddy);
void unit_begin_robbery(u32 robbed, u32 thief);
void unit_robbery_step(CPU* c, u32 robbed);

// what it says (unit_voice.cpp)
void unit_taunt(CPU* c, u32 buddy);
void unit_boast(CPU* c, u32 buddy, u32 colour);        // colour: of whom it hit
void unit_boast_of_death(CPU* c, u32 buddy, u32 with); // with: shot_type::voice
u32 unit_say(CPU* c, u32 buddy, u32 sound, u32 loudness, u32 place);   // -> its sound, 0: it says nothing

// the numbers of its type (unit_types.cpp, unit_types_ready.cpp)
void unit_types_make(CPU* c, u32 file);                // file: -> BUDDIES.BIN
void unit_type_from_disc(u32 number, u32 row); // row: -> the type's row of that
void unit_type_measure(u32 type, u32 one);             // the first unit of a type tells how big its body is
