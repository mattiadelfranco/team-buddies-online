// effects.h - shared by the files of the effects family (effects_*.cpp, recomp/effects.inc): what is seen of a battle
// beside its things. Smoke, sparks, flashes, craters, bolts.
//
// There are two lists of them. An effect is one picture that always faces the camera and moves: a puff, a flash, a cloud,
// a feather, a spark (seen_effect and the records after it in game_records.h). A small effect lies on the ground or is made
// of a few triangles: a mark on the ground, a burst of light, a glow at the map's edge, a flying piece, a bolt
// (small_effect). A record is taken from its list, made by the routine of its kind, stepped once in every step of the
// rules through its kind's table, and given back when its step says that it is over.
//
// The rules see effects too: most are made only where a view looks, and making one draws numbers by chance.
// Drawing them is not here: the third routine in each kind's table is still the game's own.
#pragma once
#include "game/battle/memory/game_records.h"
#include "game/console/psx.h"
#include "game/battle/maths/random_numbers.h"
#include "game/recompiled/region.h"
#include "game/battle/weapons/shots.h"
#include "effect_routines.h"
#include <vector>

namespace effects {

using maths::random_number;
using shots::cosine, shots::sine, shots::StackRoom, shots::Vector, shots::vector_at,
    shots::write_vector;

constexpr u32 PLACE_BYTES = 8;                     // a place is three numbers of 16 bits, and two bytes that no one looks at
const u32 ROUTINE_GROUND_HEIGHT = ra(0x800AB6B0u); // (-> a place)
const u32 VIEWS = ra(0x8004D8C8u);                 // u16: how many parts the screen has

// What a routine is given beyond its fourth argument, from 0
inline u32 stacked_argument(CPU* c, u32 number) { return mem_read32(c->r[29] + 16 + number * 4); }

// All of a place, those two bytes too. It need not be at a multiple of 4
inline void copy_place(u32 to, u32 from) {
    for (u32 i = 0; i < PLACE_BYTES; i += 2) mem_write16(to + i, mem_read16(from + i));
}
inline void put_place(u32 to, const Vector& place) {
    write_vector(to, place);
    mem_write16(to + 6, 0);
}
inline Vector sum(const Vector& a, const Vector& b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }

// ---------------------------------------------------------------- the lists (effects_lists.cpp)
// -> a free record, which is in use from now on; 0 when there are as many as there may be. What makes an effect takes
// that 0 too, makes nothing and hands it back
u32 take_effect();
u32 take_small_effect();
void give_back_effect(u32 effect);
void give_back_small_effect(u32 effect);
// The same for those who still hand the processor on
inline u32 take_effect(CPU*) { return take_effect(); }
inline u32 take_small_effect(CPU*) { return take_small_effect(); }

void prepare();                                    // once, when the game's code for battles is loaded
void lay_out_lists();                              // a battle is being prepared: both lists are empty,
void take_memory();                                // and there is memory for the records of the effects
void step_all(CPU* c);                             // a step of all that is seen

// The end of a record, whatever its kind. `frees_place`: its place in the list is free again
void end_effect(u32 effect, bool frees_place);
void end_small_effect(u32 effect, bool frees_place);
// The game says so with a bit
constexpr u32 FREE_ITS_PLACE = 1;
inline bool frees_its_place(u32 flags) { return flags & FREE_ITS_PLACE; }

// The records in use, in the order in which the game steps and draws them. Only read
std::vector<u32> effects_there_are();
std::vector<u32> small_effects_there_are();

// The kinds' tables, by which a record says of what kind it is (seen_effect::routines, small_effect::routines)
const u32 PUFF_ROUTINES = ra(0x80053A5Cu), FLASH_ROUTINES = ra(0x80053A84u), SPARK_ROUTINES = ra(0x80053AE4u),
          FEATHER_ROUTINES = ra(0x80053B0Cu), CLOUD_ROUTINES = ra(0x80053B34u);
const u32 GLOW_ROUTINES = ra(0x80053C0Cu), PIECE_ROUTINES = ra(0x80053BECu), BOLT_ROUTINES = ra(0x80053BCCu);   // of small effects
const u32 BURST_ROUTINES = ra(0x80053C2Cu);        // that of the marks and bursts, which every small effect ends with

// A number by chance, all 32 bits of it, from a row of its own: what is drawn here changes nothing for the rules, which have
// theirs (random_number)
u32 seen_chance();

// ---------------------------------------------------------------- the effects (effects_kinds.cpp, effects_clouds.cpp)
// make_...: makes `effect` at the place whose address is `at`, and gives it back. With 0 for an effect it makes nothing.
// step_...: a step of it -> whether it goes on

// What they have in common. `blend`: how it mixes with what is behind it (seen_effect::blend), or that it does not
constexpr s32 HIDES_WHAT_IS_BEHIND = -1;
inline s32 blend_of_byte(u32 byte) { return (s8)byte < 0 ? HIDES_WHAT_IS_BEHIND : (s8)byte; }
void begin_any(u32 effect, u32 at, s32 blend, u32 routines);

// `course`: -> how it grows and fades, puff_course; flash_course
u32 make_puff_at(u32 effect, u32 at, s32 blend, u32 course);
u32 make_flash_at(u32 effect, u32 at, s32 size, u8 look, u32 course);   // black at first
bool step_puff(u32 puff);
bool step_flash(u32 flash);

// How a cloud moves, and how long. They have no names in the game; these say what they look like
enum CloudKind : u32 {
    JUMPS_UP = 0, FOUNTAIN = 1, LOW_FOUNTAIN = 2, NARROW_FOUNTAIN = 3, EVERY_WAY = 4, SPRINKLE = 5, SPLASH = 6, RISES_FASTER = 7,
    HOPS = 8, DARK_HOPS = 9, FLIPS_THROUGH = 10, DARK_RING = 11, BURNS = 12, SINKS = 13, CLOUD_KINDS = 14
};
struct CloudLook { u32 kind; s32 size; u8 picture; u32 colour, colour_loss; };   // of colour, in a step, once it fades
// `speed`: -> what its own speed is added to, 0 nothing
u32 make_cloud_at(u32 cloud, u32 at, u32 speed, const CloudLook& look);
bool step_cloud(u32 cloud);

u32 make_spark_at(CPU* c, u32 effect, u32 at, const Vector& speed, u32 size);
// `direction`: which way it is thrown, 4096 long
u32 make_feather_at(CPU* c, u32 effect, u32 at, const Vector& direction, u32 size);
bool step_spark(CPU* c, u32 spark);
bool step_feather(u32 feather);

// ---------------------------------------------------------------- the small effects (effects_small.cpp)
// What a burst looks like, by its number in the game: LASTING throws small bursts around itself, FADING throws sparks
enum BurstLook : u32 { MARK = 0, BURST_1 = 1, SHORT_3 = 3, BURST_4 = 4, LASTING = 5, SHORT_6 = 6, FADING = 7 };
constexpr u32 FADING_STEPS = 24;                   // of that one the age counts down, from here
// Which way the edge of the map goes that a glow is on. FLAT: on none, it lies on the ground
enum GlowSide : u32 { ALONG_X = 0, ALONG_Z = 1, FLAT = 2 };
// How a bolt looks, by its number in the game. Two of them jump from one shape to another
enum BoltLook : u32 { JUMPS_2 = 2, JUMPS_3 = 3, SMOKES = 4, BOLT_LOOKS = 9 };
// `above`: how much higher than the place
u32 make_mark_at(u32 effect, u32 at, u32 size, s32 above);
u32 make_burst_at(u32 effect, u32 look, u32 at, u32 size, s32 above);
u32 make_edge_glow_at(u32 effect, const Vector& place, u32 size);
u32 make_glow_at(u32 effect, u32 at, u32 size, u32 side);                // such a glow anywhere. `side`: GlowSide
u32 make_piece_at(u32 piece, u32 at, u32 colour);                        // a piece that flies off
// `look`: BoltLook. `moves_along`: its beginning goes where the place at `begins_at` goes
u32 make_bolt_at(u32 bolt, u32 begins_at, u32 ends_at, u16 width, u32 look, bool moves_along);
bool step_burst(CPU* c, u32 burst);                // of a mark too
bool step_glow(u32 glow);
bool step_piece(CPU* c, u32 piece);
bool step_bolt(u32 bolt);
// Who walks against the edge of the map makes a new glow every few steps. One that began beside another is not drawn, for as
// long as it lasts: no rule asks, and nothing in the battle's memory tells
bool began_beside_another(u32 glow);

// ---------------------------------------------------------------- the shows (effects_show.cpp)
// The ready-made effects, by their number in the game
enum Show : u32 {
    TRAIL = 0, TWO_PUFFS = 1, SMALL_FLASH_SEEN = 2, BIG_FLASH_SEEN = 3, HIT = 4, SPLASHES = 5, OTHER_SPLASHES = 6,
    BIG_SPLASHES = 7, COLOURS = 8, DUST = 9, RED_PILE = 10, BLUE_PILE = 11, OTHER_PILE = 12, RED_CRATE = 13, BLUE_CRATE = 14,
    MARK_SEEN = 15, GREY_DUST = 16, PUFF = 17, THIN_SMOKE_SEEN = 18, SMOKE_SEEN = 19, DARK_SMOKE_SEEN = 20, FEATHERS = 21
};
// `direction_at`: -> what only some of them need, else 0; for a pile its size in crates
void show_at(CPU* c, u32 show, u32 at, u32 direction_at);
// What is seen of a shot as it leaves its weapon, hits something (a blow does too), ends, and behind it in each step
void show_launch(CPU* c, u32 the_shot);
void show_hit(CPU* c, u32 the_shot);
void show_end(CPU* c, u32 the_shot);
void show_smoke(CPU* c, u32 the_shot);

// ---------------------------------------------------------------- the level's steam (effects_steam.cpp, its list in effects_lists.cpp)
void lay_out_sources(u32 how_many);                // as many as the level has: their list, and the memory for them
u32 take_source();                                 // -> the record of one more; 0 when the level has too many
// It is as `line` of the level's file says, and hisses from now on. Its ends lie as high as the ground at the first
void read_source(CPU* c, u32 source, u32 line);
void give_off_steam(CPU* c, u32 source);           // a step of it: two puffs, if a view looks there
void begin_hissing(CPU* c, u32 source);
void stop_hissing(u32 source);
void begin_steam_sounds(CPU* c);                   // the battle goes on: all of them are heard again
void stop_steam_sounds();                          // the battle is paused: they fall silent
}
