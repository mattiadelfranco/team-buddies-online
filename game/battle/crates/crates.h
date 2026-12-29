// crates.h - the rewrite of the crates: the port's own versions of the game's crate routines, for each other's use. What the
// game keeps of a crate, a pad and a drop zone is in game_records.h.
//
// How crates work in the game. Crates fall from the sky inside drop zones, red ones and blue ones ("mega"). Buddies carry
// them to their base's pad, a square of ground where crates stand side by side and on top of each other. Crates that
// touch there and form a box are joined into one bigger crate, a pile. A pile kicked open gives a toy: a weapon, a buddy
// or a vehicle, by the box's sides and by whether there was a blue crate in it.
//
// The hooks that put these routines in the game's place are in recomp/crates.inc.
//
// A function with a CPU* still calls a routine of the game by its address. It loses it with the last of those.
#pragma once
#include "game/battle/memory/game_records.h"
#include "game/battle/memory/own_routines.h"
#include "game/console/psx.h"
#include "game/battle/maths/random_numbers.h"
#include "game/recompiled/region.h"
#include "game/battle/memory/stack_room.h"
#include "crate_routines.h"

namespace crates {
constexpr int SQUARE = 256;        // a crate's side, and a pad's square, in the world's units

struct Box {
    u32 wide, high, deep;          // in squares
};
struct Square {
    u32 x, y, z;                   // of a pad; y is the layer, 0 on the ground
};
Box box_of(u32 sides);             // from crate::sides, or from an order for a pile
u32 sides_of(Box box);             // the other way round
Box box_of_order(u32 order);       // of the pile a team is to build, one of the game's or of the pads of 3 x 3 squares. Nothing wide: none

// ---- all of them (crates_step.cpp, crates_setup.cpp)
void records(CPU* c, bool begin_them, u32 who_asks);      // the crates' records are made as the program is loaded, or ended as it is left
void record_begin(CPU* c, u32 crate);                     // of a crate that is in no battle yet
void list_begin(CPU* c);                                  // as a battle is made ready: there is none yet
void sky_begin(CPU* c);                                   // ... and what falls from the sky
void step_all(CPU* c);                                    // a step of the battle
void remove_all(CPU* c, bool with_a_bang, bool black_stays);   // with a bang at the next step, or at once. black_stays: a mission's does
u32 count_loose();                                        // how many a team could still pick up: on no pad and in no one's hands
// The nearest to a place is written at found_at. Only those farther than the first and nearer than the second count, 0 for the
// second is no end. -> how far it is, the greatest number when there is none, and then nothing is written. Distances are squares
u32 nearest_crate(u32 found_at, u32 from_place, u32 farther_than, u32 nearer_than);
// A mission's black crate was opened, and the next falls after a while. -> crate::sides of the pile whose toy it gives
u32 black_opened();

// ---- one crate, from its beginning to its end (crates_life.cpp)
u32 take_place(CPU* c);                            // a free place of the list, for begin; 0 when it is full
void give_back_place(CPU* c, u32 crate);
u32 begin(CPU* c, u32 place, bool in_battle);      // makes a crate in a place of the list
void end(CPU* c, u32 crate, bool place_too);       // place_too: its place in the list is free again
void make_blue(u32 crate);
void make_black(u32 crate);                        // a mission's
void set_holder(CPU* c, u32 crate, u32 holder);    // who holds it, 0 no one
void picked_up(CPU* c, u32 crate, u32 unit);
void into_vehicle(CPU* c, u32 crate, u32 vehicle);
void out_of_vehicle(CPU* c, u32 crate);
void leave_all(CPU* c, u32 crate);                 // no pad, no count of blue crates and no list of the game has it any more
void thing_gone(CPU* c, u32 crate, u32 gone);      // a thing of the battle that the crate is linked to is gone

// ---- how it moves (crates_move.cpp)
void move(CPU* c, u32 crate);                      // its step
void fall_from_sky(CPU* c, u32 crate);             // it begins to, from where it is
void come_to_rest(CPU* c, u32 crate, bool slid);   // where it is. slid: it did as it came down
u64 vblanks_since_landing(u32 crate);              // since it last came to rest on the ground; more than any wait when it never did

// ---- what is done with it (crates_open.cpp)
u32 put_down(CPU* c, u32 crate, u32 place);        // who has it lets it go. -> how high it came to be
void open(CPU* c, u32 crate, u32 who);             // who: the unit that opened it, 0 none
void fly_off(CPU* c, u32 crate, u16 direction, s16 push, s16 speed_down);   // tumbling. push: how fast it goes that way
void hit(CPU* c, u32 crate, u32 hitter);           // by a shot, a vehicle, another crate

// ---- questions about it (crates_read.cpp)
u32 pad_of(u32 crate);                             // the pad it stands on, 0 none
void write_size(u32 crate, u32 size_at, bool half);   // in the world, as three s16; half: from its middle to its sides
bool is_first_ahead(CPU* c, u32 crate, u32 buddy); // the first thing in front of a computer's buddy, which is up against it
s16 top_of(u32 body);                              // the height of its highest point

// ---- a team's pad (crates_pads.cpp, crates_read.cpp, crates_setup.cpp)
void pad_records(CPU* c, bool begin_them, u32 who_asks);   // as records, above
void pads_begin(CPU* c);                           // as a battle is made ready
void pad_record_begin(CPU* c, u32 pad);            // lays it out over its squares too
void pad_end(CPU* c, u32 pad, bool free_memory);
void pad_destroyed(CPU* c, u32 pad);               // its team's base is lost
u32 pad_record(u32 number);                        // 0 for NO_PAD
u32 square_number(u32 x, u32 y, u32 z);            // of pad::places
void square_middle(u32 pad, u32 middle, u32 number);   // in the world, at height 0, written at middle
u32 on_square(u32 pad, u32 number);                // the crate there, 0 none
u32 squares_taken(u32 pad);                        // on all its layers
bool blue_on_pad(u32 pad);                         // is there a blue crate, or a pile with one in it?
s16 top_of_pad(CPU* c, u32 pad, u32 at_place);     // how high a buddy stands there on its crates
void pad_fill(u32 pad, u32 crate, u32 content);    // every square of the pad that the crate covers gets this: the crate, or 0 as it goes
void pad_leave(u32 crate);
bool put_on_pad(CPU* c, u32 crate, u32& layer);    // false: it is over none, or its place there is full
void slide_off_pad(u32 crate);                     // it stands on a full place
void pad_scatter_above(CPU* c, u32 pad, u32 pile); // what stands on top of the pile flies off

// ---- the piles on it, and the toys they give (crates_pads.cpp, crates_read.cpp, crates_setup.cpp)
void shape_as_box(CPU* c, u32 pile);               // the body of a pile, by its sides
// With what stands against it. false: nothing fits any more, and it shows what it will give; true: it is to be asked again
bool join_neighbours(CPU* c, u32 crate);
// The crates of a pile that is ordered fall over the pad. only_one: only the first there is a free square for. -> that one, else 0
u32 drop_pile(CPU* c, u32 pad, u32 order, bool only_one);
u32 pile_kind(u32 sides);                          // which toy a red pile of these sides gives, for toy_of_pile
u32 pile_of_black(u32 toy);                         // which one the toy of a mission's black crate is of, from 0 on; the level's lying toys too
void toys_begin(u32 toy_set);                      // which toy each kind of pile gives in this battle
u32 toy_of_pile(u32 pile_kind, bool blue);         // the record of the toy it gives
// (toy::kind, toy::number) -> 0 or 1 for the two hidden toys, 1 plus the kind of pile for the others
constexpr u32 NOT_IN_BATTLE = ~0u;
u32 toy_place(u32 kind, u32 number);
u32 any_toy(u32 kind);                             // of that toy::kind at random, each pile's as likely as the others'; 0: no pile gives one

// ---- the drop zones (crates_zones.cpp, crates_read.cpp, crates_setup.cpp)
void zone_begin(u32 zone, u32 squares, u32 count); // out of its squares: where they are, how many
void zone_end(CPU* c, u32 zone, bool free_memory);
void zone_step(CPU* c, u32 zone, u32 at_a_time);   // at_a_time: how many crates fall
void zone_drop(CPU* c, u32 zone, u32 how_many, u32 colour);   // while there is room. colour: 0 red, 1 blue
bool zone_open(u32 zone);                          // may crates still fall there?
void zone_forget(CPU* c, u32 crate);               // the crate no longer lies in the drop zone it fell in
void zone_lost_one(u32 zone, u32 crate);           // a crate that lay there is gone
// The nearest that is still open and has a crate lying in it; its middle is written at found_place. 0: none, and nothing is written
u32 nearest_zone(u32 found_place, u32 from_place);

// Things have some routines each kind has its own version of: the thing's table says which. These are places in the table.
enum Method : u32 {
    METHOD_END = 1,                                // (its memory too): the thing ends
    METHOD_KIND = 3,                               // (): what it is, a ThingKind (game_records.h)
    METHOD_SET_HOLDER = 11,                        // (holder): a unit takes it, 0 lets it go
    METHOD_THROW = 12,                             // (direction, speed, speed down): it flies off
    METHOD_FORCE = 13,                             // (): how hard it hits a crate
    METHOD_SHOT_SORT = 16                          // (): of a shot, whether it was fired or is a blow or a blast
};

using ::StackRoom;

using maths::random_number;

// A direction over the ground; for both 4096 stands for 1.
struct Direction {
    s32 sine, cosine;              // its part along x, and along z
};
Direction direction_at(u32 angle);

// A drop zone's squares, and those where a mission's crates fall, are as big as a pad's and cover the map in rows.
struct Ground {
    s32 x, z;
};
Ground middle_of_map_square(u32 number);

// Two things linked in the game's list of links know of each other: when one goes, the other's pointers to it are cleared.
const u32 ENG_LINK = ra(0x800725A4u);              // (one, other)
const u32 ENG_UNLINK = ra(0x80074B50u);            // (one, other)
} // namespace crates
