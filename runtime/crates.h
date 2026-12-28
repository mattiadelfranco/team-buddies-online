// crates.h - the rewrite of the crates: the port's own versions of the game's crate routines, for each other's use. What the
// game keeps of a crate, a pad and a drop zone is in game_records.h.
//
// How crates work in the game. Crates fall from the sky inside drop zones, red ones and blue ones ("mega"). Buddies carry
// them to their base's pad, a square of ground where crates stand side by side and on top of each other. Crates that
// touch there and form a box are joined into one bigger crate, a pile. A pile kicked open gives a toy: a weapon, a buddy
// or a vehicle, by the box's sides and by whether there was a blue crate in it.
//
// The hooks that put these routines in the game's place are in recomp/crates.inc.
#pragma once
#include "game_records.h"
#include "psx.h"
#include "region.h"

namespace crates {
constexpr int SQUARE = 256;        // a crate's side, and a pad's square, in the world's units

struct Box {
    u32 wide, high, deep;          // in squares
};
struct Square {
    u32 x, y, z;                   // of a pad; y is the layer, 0 on the ground
};
Box box_of(u32 sides);             // from crate::sides, or from an order for a pile

u32 square_number(u32 x, u32 y, u32 z);            // of pad::places
u32 pad_record(u32 number);                        // 0 for NO_PAD
void pad_fill(u32 pad, u32 crate, u32 content);    // every square of the pad that the crate covers gets this
void pad_leave(u32 crate);
void zone_forget(CPU* c, u32 crate);               // the crate no longer lies in the drop zone it fell in
bool zone_open(u32 zone);                          // may crates still fall there?
void zone_begin(u32 zone, u32 squares, u32 count);   // out of its squares: where they are, how many
void zone_step(CPU* c, u32 zone, u32 at_a_time);
u32 toy_of_pile(u32 pile_kind, bool blue);         // the record of the toy it gives
u32 begin(CPU* c, u32 place, bool in_battle);      // makes a crate in a place of the list
void make_blue(CPU* c, u32 crate);
void make_black(CPU* c, u32 crate);                // a mission's
u32 take_place(CPU* c);                            // a free place of the list, for begin; 0 when it is full
void give_back_place(CPU* c, u32 crate);
void move(CPU* c, u32 crate);                      // its step
void out_of_vehicle(CPU* c, u32 crate);
void fall_from_sky(CPU* c, u32 crate);             // it begins to, from where it is
void pad_scatter_above(CPU* c, u32 pad, u32 pile);  // what stands on top of the pile flies off
u32 pile_kind(u32 sides);                          // which toy a red pile of these sides gives, for toy_of_pile
bool put_on_pad(CPU* c, u32 crate, u32& layer);    // false: it is over none, or its place there is full
void slide_off_pad(u32 crate);                     // it stands on a full place
void shape_as_box(CPU* c, u32 pile);               // the body of a pile, by its sides
bool join_neighbours(CPU* c, u32 crate);           // false: nothing fits any more, and it shows what it will give
s16 top_of(u32 body);                              // the height of its highest point
void leave_all(CPU* c, u32 crate);                 // no pad, no count of blue crates and no list of the game has it any more

// Calls a routine of the game. What it answers, r2, comes back.
u32 call_game(CPU* c, u32 routine, u32 first, u32 second = 0, u32 third = 0, u32 fourth = 0);

// Things have some routines each kind has its own version of: the thing's table says which. These are places in the table.
enum Method : u32 {
    METHOD_END = 8,                                // (its memory too): the thing ends
    METHOD_KIND = 24,                              // (): what it is, a ThingKind (game_records.h)
    METHOD_SET_HOLDER = 88,                        // (holder): a unit takes it, 0 lets it go
    METHOD_THROW = 96,                             // (direction, speed, speed down): it flies off
    METHOD_FORCE = 104,                            // (): how hard it hits a crate
    METHOD_SHOT_SORT = 128                         // (): of a shot, whether it was fired or is a blow or a blast
};
u32 call_method(CPU* c, u32 thing, Method method, u32 first = 0, u32 second = 0, u32 third = 0);

// Room on the game's stack for what its routines read there, given back when this goes out of scope: their arguments
// from the fifth on, 16 bytes up, and vectors after those.
class StackRoom {
public:
    StackRoom(CPU* c, u32 bytes) : cpu(c), stack_before(c->r[29]) { c->r[29] -= bytes; }
    ~StackRoom() { cpu->r[29] = stack_before; }
    StackRoom(const StackRoom&) = delete;
    StackRoom& operator=(const StackRoom&) = delete;
    u32 at(u32 offset) const { return cpu->r[29] + offset; }
private:
    CPU* cpu;
    u32 stack_before;
};

// The game's random numbers, 0 to 32767.
u32 random_number(CPU* c);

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
