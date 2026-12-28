// units.h - shared by the files of the units family (units.cpp and unit_*.cpp): calling a routine of the game, the
// game's arithmetic on directions, and what one file asks of another.
#pragma once
#include "game/battle/memory/game_records.h"
#include "game/console/psx.h"
#include "game/recompiled/region.h"

// ---------------------------------------------------------------- calling the game's routines
constexpr u32 STACK_FOR_CALL = 24;             // what a routine may use of its caller's stack, as the console's compiler left it

inline u32 call_game(CPU* c, u32 routine, u32 first = 0, u32 second = 0) {
    c->r[4] = first;
    c->r[5] = second;
    c->r[29] -= STACK_FOR_CALL;
    rt_call(c, routine);
    c->r[29] += STACK_FOR_CALL;
    return c->r[2];
}

// Each type of thing has a table of its own routines (thing::routines), 8 bytes each: what is added to the thing's
// address, then the routine. These are where some of them stand in it.
namespace own_routine {
inline constexpr Field<u32> END{12}, KIND{28}, SORT{36}, LEAVE_CONTROL{52}, HIT{60}, TAKE_HARM{76}, HIDDEN_FROM{100}, DIE{108}, TURN{116};
inline constexpr Field<u32> DYING_STEP{124};
inline constexpr Field<u32> IDLE_MOVE{132}, NO_PUSH{236};
inline constexpr Field<u32> NEW_PICTURE{140};  // (): its picture is made anew, as its type now has it
inline constexpr Field<u32> SPEND_AMMUNITION{92}; // (how much)
inline constexpr Field<u32> AIM{148}, BLOW{156}, HOLD_LOAD{172}, HURT_STEP{212};   // (1: it keeps its facing); -> the move of the blow;
inline constexpr Field<u32> STEER{220}, SIDESTEP{228}, OPEN_CRATE{260};            // what it carries goes along with its hands
inline constexpr Field<u32> SAY{164};          // (which sound, how loud, 0)
inline constexpr Field<u32> FIND_BONES{180};   // (): after a new picture
inline constexpr Field<u32> TAKE_ORDER{196};   // (who gives it, order, vote)
inline constexpr Field<u32> PUT_DOWN{204}, HOP{244}, LIFT{252}; // a unit's only
inline constexpr Field<u32> ARRIVE{284};       // a unit's only: a step of its way into the battle; -> 1: it is in it
inline constexpr Field<u32> OPEN_AS_ANIMAL{284}, TOSS_AS_ANIMAL{292}, SMASH_AS_ANIMAL{300};   // of an animal on two legs only: with a crate
inline constexpr Field<u32> THROW{100};        // a crate's only: (the angle, how fast, how fast upwards)
inline constexpr Field<u32> FIRE{116};         // a shot's only: (its type, who sends it)
inline constexpr Field<u32> HARM{108}, IS_BLOW{132}, LAUNCH{164}; // a shot's only: the life it takes; whether it is a blow, not a shot;
                                               // (who strikes, the bone it strikes with, which part of its body moves)
}

inline u32 call_own(CPU* c, u32 one, const Field<u32>& routine, u32 argument = 0) {
    const u32 routines = thing::routines(one);
    const s32 adjust = (s16)mem_read16(routine.at(routines) - 4);
    return call_game(c, routine(routines), one + adjust, argument);
}

inline ThingKind kind_of(CPU* c, u32 one) { return (ThingKind)call_own(c, one, own_routine::KIND); }
constexpr u32 SORT_BUDDY = 1;                  // what SORT answers: a unit of the teams, not one the level placed

constexpr u32 LOUDEST = 4095;
// -> 0: it says something else already
inline u32 say(CPU* c, u32 buddy, u32 sound) {
    c->r[6] = LOUDEST;
    c->r[7] = 0;
    return call_own(c, buddy, own_routine::SAY, sound);
}

// The crate in its arms flies off the way the unit looks; the unit still points at it
inline void fling_carried(CPU* c, u32 buddy, u32 speed, s32 upwards) {
    c->r[6] = speed;
    c->r[7] = (u32)upwards;
    call_own(c, unit::carries(buddy), own_routine::THROW, (u16)unit::facing(buddy));
}

constexpr s16 SHIELD = 68;                     // a power-up, as a toy
inline bool is_unharmed(u32 buddy) {
    return (s16)powerup_slot(buddy, SHIELD) == SHIELD || unit::state_flags(buddy) & unit::UNHARMED ||
           unit::effect_flags(buddy) & unit::TELEPORTS;
}

// ---------------------------------------------------------------- angles and directions
constexpr s32 ANGLE_MASK = 0xFFF, HALF_TURN = 2048;
const u32 SINE_AND_COSINE = ra(0x80014E9Cu);   // for each angle two 16-bit numbers, 4096 = 1

struct Flat { s32 x, z; };                     // a direction, a speed or a push over the ground, without its height

// The console keeps the low 32 bits of a product, and some of these overflow on purpose or not: the same here.
inline s32 product(s32 a, s32 b) { return (s32)((u32)a * (u32)b); }
inline s32 dot(Flat a, Flat b) { return product(a.x, b.x) + product(a.z, b.z); }

inline Flat direction_at(u32 angle) {
    const u32 sine_and_cosine = SINE_AND_COSINE + (angle & ANGLE_MASK) * 4;
    return {(s16)mem_read16(sine_and_cosine), (s16)mem_read16(sine_and_cosine + 2)};
}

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

// 4096 / the root of a number, as factor >> shift: what a direction is multiplied by to get a length of 4096. Of 0
// there is none, and the direction becomes 0 as well.
struct InverseRoot {
    s32 factor;
    u32 shift;
    s32 of(s32 part) const { return product(part, factor) >> shift; }
};
InverseRoot inverse_root(CPU* c, u32 number);  // units.cpp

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
void find_footing_on_ground(CPU* c, u32 buddy); // notes how the ground takes a unit that stands on it, and what its power-up makes of that
void find_footing_in_air(CPU* c, u32 buddy);   // the same for a unit in the air

// ---------------------------------------------------------------- a unit's target (unit_target.cpp)
constexpr s32 ARMS_LENGTH = 640;               // nearer than this is near enough for any weapon, and for none

// In some moves, once begun, a target stays in reach whatever it does
inline bool keeps_reach(u32 buddy) {
    return (unit::busy(buddy, unit::UPPER) & activity::ATTACKS_ABOVE) || (unit::busy(buddy, unit::LEGS) & activity::KICK);
}
void set_in_reach(u32 buddy, bool in_reach);
s32 reach_of(u32 weapon);                      // how near its target must be for a unit with this weapon to use it
void let_target_go(CPU* c, u32 buddy);         // from its next aim on it turns back to look ahead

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
u32 show_cloud(CPU* c, u32 effect, u32 place, u32 speed, const Cloud& cloud);
// A sign with this icon (toy::icon) over a place, for whoever sees it. `movement`: one of the ways the game lets a sign
// drift; `last_colour`: from white it fades to that (unit_ground.cpp)
void show_sign(CPU* c, u32 place, u32 icon, u32 movement, u32 last_colour);
void follow_in_view(CPU* c, u32 view, u32 one); // a view follows this unit from now on, 0 no one, with all its panels (team_views.cpp)
void show_burst_of_light(CPU* c, u32 place, u32 look, u32 size);   // (unit_dying.cpp)
void free_picture(CPU* c, u32 picture);         // what a unit is drawn from (figure) is no more (unit_end.cpp)
void give_view_back(CPU* c, u32 followed);     // the view of its team follows this unit again, with all its panels (unit_hit.cpp)

// ---------------------------------------------------------------- what units of other species do as well (species.h)
void begin_any_unit(CPU* c, u32 one, u32 in_battle);   // all that Buddies and animals have, as in a new one (unit_birth.cpp)
void give_body_size(u32 one);                  // a pillar, as thick and as high as a Buddy,
void give_body(CPU* c, u32 one);               // with its middle that much over its feet (both the same file)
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
void stand_on_nothing(CPU* c, u32 one);
constexpr u32 PUMPED_FULL = 3072;              // of unit::swollen: it does not feel scenery, but bursts on what pricks
constexpr s16 BOUNCE_UPWARDS = -8960;          // how it leaves the head of another it came down on,
constexpr s32 BOUNCE_SPEED = 35;               // and how fast ahead, in 64ths of a direction's 4096
constexpr s32 GAP = 2;                         // left between two bodies when one is put beside the other

// ---------------------------------------------------------------- parts of a unit's turn
bool bump_into_things(CPU* c, u32 buddy);      // what its body is in after its step; true: it burst (unit_bump.cpp)
void hold_load_over_pad(CPU* c, u32 buddy);    // the same file
void show_edge_glow(CPU* c, s32 x, s32 y, s32 z);   // the edge of the battlefield glows at this place (unit_step.cpp)
void pick_up_things(CPU* c, u32 buddy);        // the thing that lies where it stands (unit_pick_up.cpp)
