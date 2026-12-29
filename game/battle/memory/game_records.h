// game_records.h - the fields of the game's records, by name: the one place that says where in a unit, a team, a
// crate, a stacking pad or a rule of the match a value lies, how wide it is and what it means.
//
// The records stay the game's own bytes in its RAM, in its layout: a field here is a name over the same bytes, so
// code that goes through it leaves the memory the game's own code leaves (tools/same_run.py is the proof).
//   unit::life(buddy)                 reads it
//   unit::hurt.set(buddy, 0)          writes it
//   unit::team.at(buddy)              its address, for a routine of the game that takes one
//   team::units(team, place)          one of a row of them
// A record is told by its address in RAM (u32); a field that holds another record's address says "->".
//
// Adding to it: a field gets its line here the first time code of the port needs it, in its record's block, in the
// order of the offsets, with a comment that says what the value is to someone who never read the game's code. No
// file keeps an offset of its own: if the field is here, use it; if the name here is wrong, change it here.
// Offsets are SCES-02986's. Addresses of tables (where the units are, how many) are not here: they go through ra().
#pragma once
#include "game/battle/items/item_routines.h"
#include "game/battle/items/powerup_routines.h"
#include "game/battle/rules/rule_routines.h"
#include "game/battle/teams/six_routines.h"
#include "game/battle/vehicles/vehicle_routines.h"
#include "game/recompiled/rec.h"
#include "places_routines.h"
#include <type_traits>

// one value of a record: T is how the game keeps it (u8, s8, u16, s16, u32, s32)
template <class T> struct Field {
    static_assert(std::is_integral<T>::value && sizeof(T) <= 4, "a field is an integer of 1, 2 or 4 bytes");
    u32 offset;
    constexpr explicit Field(u32 offset_in_record) : offset(offset_in_record) {}
    constexpr u32 at(u32 record) const { return record + offset; }
    T operator()(u32 record) const {
        if (sizeof(T) == 1) return (T)mem_read8(at(record));
        if (sizeof(T) == 2) return (T)mem_read16(at(record));
        return (T)mem_read32(at(record));
    }
    void set(u32 record, T value) const {
        if (sizeof(T) == 1) mem_write8(at(record), (u8)value);
        else if (sizeof(T) == 2) mem_write16(at(record), (u16)value);
        else mem_write32(at(record), (u32)value);
    }
};

// a row of values of the same kind, one after the other in the record; `apart` is how many bytes from one to the next,
// where something else stands between them
template <class T> struct Fields {
    u32 offset, count, apart;
    constexpr Fields(u32 offset_in_record, u32 how_many, u32 bytes_apart = sizeof(T))
        : offset(offset_in_record), count(how_many), apart(bytes_apart) {}
    constexpr u32 at(u32 record, u32 index) const { return record + offset + index * apart; }
    T operator()(u32 record, u32 index) const { return Field<T>(offset + index * apart)(record); }
    void set(u32 record, u32 index, T value) const { Field<T>(offset + index * apart).set(record, value); }
};

// ------------------------------------------------------------------ a thing
// Whatever stands in a battle, a unit, a crate, a vehicle, a house, begins alike.
namespace thing {
inline constexpr u32 SIZE = 184;                 // of what all of them have; most go on with more of their own
inline constexpr Field<u32> link{0};              // its place in the game's list of who watches what, NOT_LINKED once it has ended
inline constexpr u32 NOT_LINKED = ~0u;
inline constexpr Field<u32> routines{4};          // -> the table of the game's routines for its type
// some of their numbers in it: KIND answers with a ThingKind, SORT with the Sort the computer goes by
enum Routine : u32 { KIND = 3, SORT = 4, POINTED_OUT = 8, HIDDEN_FROM = 12 };   // POINTED_OUT: an order is about it, it blinks
// STRUCTURE is some of the scenery
enum Sort : u32 { UNIT = 1, CRATE = 2, VEHICLE = 3, SHOT = 4, ITEM = 5, STRUCTURE = 6, GHOST = 7, ANIMAL = 8, BUILT = 10, PAD = 11 };
inline constexpr Field<s16> x{8};               // where it stands, 512 to a square of ground
inline constexpr Field<s16> y{10};              // up is negative
inline constexpr Field<s16> z{12};
inline constexpr u32 POSITION = 8;              // where those three begin
inline constexpr u32 ANGLES = 16;                // where the three angles it is turned by begin, `facing` the second
inline constexpr Field<u16> facing{18};         // the angle it looks at, 4096 to a turn
inline constexpr Fields<s16> turned{24, 9};     // the same as a 3 x 3 matrix, 4096 = 1
inline constexpr u32 LAST_PLACE = 44;            // where the position begins that it had before its last step,
inline constexpr Fields<s16> speed{52, 3};       // how fast it goes along x, y and z: in a step a 64th of this,
inline constexpr u32 HEADINGS = 60;              // and the three angles it moves at, `heading` the second
inline constexpr Field<u16> heading{62};          // the angle it moves at
inline constexpr Field<u16> pace{68};             // how fast it goes along that
inline constexpr Field<u16> own_colour{70}, colour{72};   // that of its team, and the one its picture has
inline constexpr Field<u8> flash_steps{76};       // how many steps it goes on flashing
inline constexpr Field<u8> flash{77};             // the way it flashes, 0 not:
inline constexpr u8 HURT = 1, SOOT = 5;            // SOOT: black for good;
inline constexpr u8 ORDERED = 2, TO_BE_DEFENDED = 3, ORDERED_OTHERWISE = 4;   // an order is about it: to attack it, to defend it, another
inline constexpr Field<u32> body_flags{80};       // how it stands and moves (unit::IN_AIR ...)
inline constexpr u32 HOLDS_BELL = 0x10000;        // it leaves a bell behind when it ends (toy::BELL)
inline constexpr u32 IN_BATTLE = 0x10;            // it is drawn, and others can watch it (watcher)
inline constexpr Field<u32> sector{84};           // -> the sector of the map it is in (sector), 0 none
inline constexpr Field<u32> next_in_sector{88};   // -> the next of its kind in the same sector, 0 none
inline constexpr Field<u32> previous_in_sector{92};
inline constexpr Field<u32> outline{96};         // -> the route round it for whom it is in the way, 0 none
inline constexpr Field<u32> skeleton{100};        // -> what its picture is drawn from (figure), 0 none
inline constexpr u32 BODY = 104;                  // where its body begins
inline constexpr Field<s32> warmth{168};          // in 64ths of a degree
inline constexpr Field<u32> burnt{172};           // what the heat has taken of the next point of its life, of 4096
inline constexpr Field<s16> life{176};            // how much it has when unhurt
inline constexpr Field<s16> hurt{178};            // how much of that it has lost
inline constexpr Field<u32> touched{180};         // -> the thing it bumps into, 0 none
}

// Who can watch a thing and be watched: all things, and the minds of the computer's units. When a thing is no more, the ones
// that watch it are told, so that none keeps its address. A thing's record begins with these two.
namespace watcher {
inline constexpr Field<u32> number{0};            // its place among all of them (lists_watch.cpp)
inline constexpr u32 NO_NUMBER = 0xFFFFFFFFu;     // it is not one of them yet, or no longer
inline constexpr Field<u32> routines{4};          // -> the table of the game's routines for its type
}
// One link of a chain of those that something watches, or that watch it
namespace watch_link {
inline constexpr u32 SIZE = 20;
inline constexpr Field<u32> next{0}, previous{4};   // -> links, 0 none (list_ends)
inline constexpr Field<u32> routines{8};          // -> a table of the game's for links, which nothing calls
inline constexpr Field<u32> times{12};            // how many times it was asked to watch that one
inline constexpr Field<u32> other{16};            // -> who watches, or what is watched
}

enum ThingKind : u32 {                         // what it says it is (its own routine for it); a sector keeps a list of each (sector::first)
    KIND_UNIT = 0,                             // a Buddy, a unit the level placed, an animal
    KIND_CRATE = 1,
    KIND_TOY = 2,                              // what came out of a pile and lies there
    KIND_VEHICLE = 3,
    KIND_WEAPON = 4,                           // in someone's hands
    KIND_SHOT = 5,
    KIND_SCENERY = 6,                          // houses, trees and the bases
    KIND_SEVEN = 7, KIND_EIGHT = 8,            // the game asks for these two along with the units, but nothing answers so
    KIND_PAD = 11                              // a stacking pad
};

// A thing's body: its shape for collisions. `body::x(thing + thing::BODY)`. A big thing's body has several parts, each a body
// of its own: the first is round all the others.
namespace body {
inline constexpr u32 SIZE = 64;
inline constexpr Field<u32> next{0};              // -> its next part, 0 none
inline constexpr u32 POSITION = 4;                // where the position of its middle begins: these three
inline constexpr Field<s16> x{4};
inline constexpr Field<s16> y{6};
inline constexpr Field<s16> z{8};
inline constexpr Field<u32> thing{12};            // -> whose body it is
inline constexpr Field<u32> shape{16};
inline constexpr u32 BALL = 0, PILLAR = 1, LINE = 2, BOX = 3, NONE = 4;   // NONE: everything goes through it
inline constexpr u32 OFFSET = 20;                 // where the way from the thing's position to the middle of its shape begins
inline constexpr Fields<s16> angles{28, 3};       // it is turned by, 4096 to a circle, less the turns that leave its shape as it is
inline constexpr Field<u16> half_34{34};          // cleared along with the angles
inline constexpr Field<u16> length{38};           // of a line
inline constexpr u32 FRONT = 40;                  // where the point of a pillar's or a box's outline straight ahead of its middle begins:
inline constexpr Field<s16> front_x{40};          // where it was before the thing's last step
inline constexpr Field<s16> front_y{42};
inline constexpr Field<s16> front_z{44};
inline constexpr u32 LINE_FROM = 40, LINE_TO = 48;   // where a line's two ends begin, a position each
inline constexpr u32 LINE_DIRECTION = 56;         // and its direction, 4096 long
inline constexpr Field<u32> radius_squared{48};   // of a ball and of a pillar
inline constexpr Fields<u16> box_sides{48, 3};    // width, height and depth: the next three
inline constexpr Field<u16> box_width{48};
inline constexpr Field<u16> box_height{50};
inline constexpr Field<u16> box_depth{52};
inline constexpr Field<u16> radius{52};           // a ball's or a pillar's
inline constexpr Field<u16> pillar_height{54};
inline constexpr Field<u16> box_corner{54};       // the angle from straight ahead to a box's corner, seen from above
}

// A sector of the map: 8 x 8 squares of ground, with the things that stand there in a list for each kind
namespace sector {
inline constexpr u32 SIZE = 108, KINDS = 12;
inline constexpr Field<u32> number{0};            // from 0, a row of the map after the other
inline constexpr Fields<u32> first{4, KINDS};     // -> the first of each kind, 0 none
inline constexpr Fields<u32> count{52, KINDS};    // how many of each kind
inline constexpr u32 LINES = 100;                 // where the list begins of the lines in it at which the land ends (list_ends of line_link)
}
// The ways out of one of the level's areas of ground, in the file of the kinds of ground: a number of them, then each
namespace area_ways {
inline constexpr Field<u16> count{0};
inline constexpr u32 FIRST = 4, SIZE = 4, AREAS = 8;   // so many areas a level has at most
inline constexpr Field<u16> to{0}, through{2};    // of each: an area, and the one to go through to get there
}
// A list whose records have the next and the previous one as their first two numbers
namespace list_ends {
inline constexpr Field<u32> first{0}, last{4};    // -> records, 0 none
}
namespace line_link {
inline constexpr u32 SIZE = 16;
inline constexpr Field<u32> next{0}, previous{4};   // -> links, 0 none
inline constexpr Field<u32> routines{8};          // -> the table of its routines
inline constexpr Field<u32> line{12};             // -> one of those lines, the part of it that is in this sector
}

// ------------------------------------------------------------------ a unit
// Whoever walks in a battle: a Buddy, a soldier of the map, an animal. Angles are 4096 to a circle.
namespace unit {
inline constexpr u32 SIZE = 932;
inline constexpr Field<u32> routines{4};          // -> the table of the game's routines for its type
inline constexpr u32 POSITION = 8;                // where its position begins
inline constexpr Field<s16> x{8};                 // where it stands, 512 to a square of ground
inline constexpr Field<s16> y{10};                // up is negative
inline constexpr Field<s16> z{12};
inline constexpr u32 ANGLES = 16;                 // where the three angles it is turned by begin, `facing` the second
inline constexpr Field<s16> facing{18};           // the angle it looks at
inline constexpr Field<s16> facing_wanted{22};    // the angle it is turning to, a step at a time; aiming sets both at once
inline constexpr Fields<s16> turned{24, 9};       // how it is turned in the world, a 3 x 3 matrix, 4096 = 1
inline constexpr u32 LAST_PLACE = 44;              // where the position begins that it had before its last step
inline constexpr Field<s16> speed_x{52};          // its speed: in a step it goes a 64th of this
inline constexpr Field<s16> speed_y{54};
inline constexpr Field<s16> speed_z{56};
inline constexpr Field<u16> walk_angle{62};       // the angle it walks at: while it aims, not the one it looks at
inline constexpr Field<s16> pace{68};             // how fast it really went along walk_angle in its last step
inline constexpr Field<u16> own_colour{70};       // the colour of its team, set once
inline constexpr Field<u16> colour{72};           // and the one its picture has: set again while it dies
inline constexpr Field<u16> list_place{74};       // its place in the game's list of units
inline constexpr Field<u8> flashes{77};            // 1: its capsule in the panels is white: it has just been hurt
inline constexpr Field<u32> body_flags{80};       // how it stands and moves:
inline constexpr u32 IN_AIR = 0x01, JUMPED = 0x04;
inline constexpr u32 SHOWN = 0x10;                // it is drawn
inline constexpr u32 ON_FOOT = 0x20;              // not in a vehicle
inline constexpr u32 ON_THING = 0x40;             // on a crate or a vehicle
inline constexpr u32 MOVED = 0x80;                // its last step took it somewhere
inline constexpr u32 TURNED = 0x100;              // its matrices are to be made anew from its angles
inline constexpr u32 SPUN = 0x200;                // stunned, it turns round by itself
inline constexpr u32 IN_ICE = 0x400;              // frozen in a block of ice
inline constexpr u32 KNOCKED_OFF = 0x800;         // a blow threw it off its feet
inline constexpr u32 COMES_DOWN = 0x4000;         // a teleport or a launching pad lets it fall over the place it was sent to
inline constexpr u32 PLANTED = 0x20000;           // kept on its spot
inline constexpr u32 LAUNCHED = 0x40000;          // on its way back from a place it cannot be in; its legs do nothing
inline constexpr Field<u32> skeleton{100};        // -> what its picture is drawn from (figure::bones)
inline constexpr u32 BODY = 104;                  // where its body begins: its shape for collisions
enum Routine : u32 { SAY = 20, TAKE_ORDER = 23 };  // of its table, beyond those of any thing: (sound, how loud, 0); (to whom, order, vote)
inline constexpr Field<s32> warmth{168};          // below 0 the cold slows it down, above it burns
inline constexpr Field<s16> life{176};            // how much it has when unhurt
inline constexpr Field<s16> hurt{178};            // how much of that it has lost
inline constexpr Field<u32> touched{180};         // -> the thing it bumps into, 0 none
inline constexpr Field<u16> ammo{184};            // for what it has in its hands
inline constexpr Field<u32> in_hand{188};         // -> the object in its hands, 0 none
inline constexpr Field<u16> half_192{192};         // 0xFFFF in a new one, nothing is known to read it
inline constexpr Field<u32> effect_flags{200};    // KEEP_PUSH: its next turn leaves its push as it is
inline constexpr u32 KEEP_PUSH = 0x04;
inline constexpr u32 ENDING = 0x30000;            // these two bits: what is seen of it when it dies, 0 a small burst and debris;
inline constexpr u32 BURNT = 0x10000, IN_PIECES = 0x20000, UNSEEN = 0x30000;   // black with soot; of ice; nothing, it is just gone
inline constexpr Field<u8> takes_nothing{204};    // for how many steps it does not pick up what lies on the ground
inline constexpr Field<u16> unseen_steps{206};    // one that sneaks: for how long it has done nothing; from 120 on it is invisible
inline constexpr u32 MAY_GO_IN = 0x01;             // it has been outside since its last tunnel: the next one it steps on takes it
inline constexpr u32 TELEPORTS = 0x02;            // it is on its way through a tunnel, or to another place by the teleport power-up
inline constexpr u32 JUST_SENT = 0x70;             // any of these: a teleport or a launching pad has just let go of it
inline constexpr u32 OUT_OF_SIGHT = 0x08;         // invisible, by its own nature or in a vehicle that is
inline constexpr Fields<s16> body_turn{208, 9};   // how its body is turned as it aims, a 3 x 3 matrix, 4096 = 1
inline constexpr Fields<s16> aim_tilt{228, 9};    // and how its arms are tilted up or down with it
inline constexpr Field<u32> tunnel{248};          // -> the tunnel it is on its way through (tunnel), 0: the teleport power-up
inline constexpr Field<u32> leaving_steps{252};   // for how many steps it has been dying or teleporting
inline constexpr Field<s16> facing_sine{256};     // of its facing, 4096 = 1
inline constexpr Field<s16> facing_cosine{258};
inline constexpr Field<s16> tilt_sine{260};       // of the angle its arms are tilted at, downwards
inline constexpr Field<s16> tilt_cosine{262};
inline constexpr Field<u32> state_flags{264};     // SLIDING: on a slope too steep to stand on; GONE: dead or dying, the game passes over it
inline constexpr u32 DRIVES = 0x01;               // a vehicle
inline constexpr u32 TARGET_STUNNED = 0x08;       // its target is in reach and cannot defend itself
inline constexpr u32 TARGET_IN_REACH = 0x10;
inline constexpr u32 AIM_ARRIVED = 0x20;          // it aims where it wants to: the turn there took no more than one step
inline constexpr u32 AIM_POSSIBLE = 0x40;         // what it wants to aim at is not further round than it can turn its body
inline constexpr u32 SLIDING = 0x80, GONE = 0x300;
inline constexpr u32 DYING = 0x100, REMOVED = 0x200; // the two of GONE: it plays its end; its place in the list is to be freed
inline constexpr u32 SAYS_HURT = 0x10000, SAYS_NO_AMMO = 0x40000;   // its capsule has that sign whatever it has left: an order of its mind sets them
inline constexpr u32 LEGS_SHOWN = 0x400, ARMS_SHOWN = 0x800, HEAD_SHOWN = 0x1000; // which parts of it are drawn: in most
inline constexpr u32 ALL_SHOWN = 0x1C00;          // vehicles only its head. Without its arms it cannot use its weapon
inline constexpr u32 CAUGHT = 0x2000;             // another unit holds it up
inline constexpr u32 GOES_HOME = 0x4000;          // an animal with a house: it is on its way to it, or in it
inline constexpr u32 LOOKS_ABOUT = 0x8000;        // its player holds L1: it stands, and the pad turns the view instead
inline constexpr u32 JUST_BORN = 0x00800000;      // on its way into the battle: its player's buttons do nothing
inline constexpr u32 HELPLESS = 0x01000000;       // it does nothing it is asked, neither by its player nor by the computer
inline constexpr u32 UNHARMED = 0x02000000;       // nothing takes life from it
inline constexpr u32 STUNNED = 0x04000000;        // too many blows
inline constexpr u32 QUICK = 0x08000000;          // a quarter faster
inline constexpr u32 IN_LAVA = 0x20000000;        // it has cried out at the lava it stands in
inline constexpr u32 STEPLESS = 0x10000000;       // takes no step of its own; nothing in the battle's code sets it
inline constexpr u32 PLACED_AT = 268;             // where the place begins at which the level put it (position): it comes back there
inline constexpr Field<u16> thrown_x{276};        // a speed given from outside, added to its own at its next step
inline constexpr Field<u16> thrown_y{278};
inline constexpr Field<u16> thrown_z{280};
inline constexpr Field<u32> type{284};            // -> the numbers of its type (unit_type)
inline constexpr u32 MIND = 288;                  // where its mind begins, what the computer thinks for it (mind)
inline constexpr Field<u32> goal_crate{492};      // -> the crate its mind (the computer's) is going for
inline constexpr Field<u32> goal_unit{496};       // -> the unit its mind is going for
inline constexpr u32 BOUND_FOR = 524;             // where the place its mind walks to begins (position)
inline constexpr Field<u32> word_564{564};        // only vehicles are known to set it
inline constexpr Field<u32> carries{572};         // -> what it carries, 0 nothing
inline constexpr u32 CONTROLS = 576;              // where the part begins that its player or its mind steers it with
inline constexpr Field<u32> word_580{580};        // set to full when its mind walks it, nothing is known to read it
inline constexpr Field<u16> buttons_held{586};    // its player's buttons, in the game's own bits; the computer's units have them too
inline constexpr u16 JUMP_BUTTON = 0x0001;
inline constexpr u16 FIRE_BUTTON = 0x0002, USE_BUTTON = 0x0004;   // either picks up and puts down, and only FIRE shoots
inline constexpr u16 KEEP_FACING = 0x0008;        // R1: it goes on looking where it looks while it walks elsewhere
inline constexpr u16 NEXT_BUDDY = 0x0080;         // its player wants to play the next one of its team (view::wants_next)
inline constexpr u16 WALK_SLOWLY = 0x0400;        // L1: at half its speed
inline constexpr u16 DRIVE_BUTTON = 0x0200;       // drives its vehicle ahead
inline constexpr u16 LOOK_ABOUT = 0x0100;         // as long as it is held
inline constexpr u16 NEXT_VIEW = 0x0010;          // its camera goes to the next place round it
inline constexpr u16 GET_IN_BUTTON = 0x0800;      // held together with FIRE it drops its weapon
inline constexpr u16 CLIMB_BUTTON = 0x0008;       // of the helicopter it flies
inline constexpr u16 GET_OUT_BUTTON = 0x1000;     // of a vehicle
inline constexpr u16 GAS_BUTTON = 0x0200;         // the vehicle it drives goes on; with the stick back it brakes, and then goes back
inline constexpr u16 ACT_BUTTONS = 0x3800;        // any of these: it gets in or out, opens a crate, strikes, taunts
inline constexpr Field<u16> buttons_pressed{588}; // those of them that were not held the step before
inline constexpr Field<s16> walk_x{590};          // the direction it is told to walk, in the world
inline constexpr Field<s16> walk_z{592};
inline constexpr Field<s16> pad_x{594};           // the same direction as the pad has it, before the camera turns it
inline constexpr Field<s16> pad_z{596};
inline constexpr Field<u8> rumble{598};            // how hard its player's pad is to shake: its big motor, which fades,
inline constexpr Field<u8> rumble_steps{599};      // and for how long the small one
inline constexpr Field<u32> last_press{600};      // the step its player last pressed a button
inline constexpr Field<u32> struggle{604};        // how far it has got in freeing itself, a press of a button each
inline constexpr Field<u16> state{608};           // LOOKS_AHEAD: with no target left, it has turned back to where it walks
inline constexpr u16 PRESS_USED = 0x04;           // the button it fires with has done something else: no shot of it
inline constexpr u16 LOOKS_AHEAD = 0x08;
inline constexpr u16 FACES_FREELY = 0x10;          // it began to keep its facing without a target: it does not turn to one now
inline constexpr Field<u32> view{612};             // -> the view that follows it (view), 0 none
inline constexpr Field<u32> target{616};          // -> its target
inline constexpr Field<u32> aim_returns{620};     // 1: it has no target any more and its aim is on its way back to straight ahead
inline constexpr Fields<u32> hands{624, 2};         // -> each of its hands in its picture (mesh_part), 0 it has none
inline constexpr Fields<u32> bones{632, 2};       // which bones each part of it has (UPPER, LEGS), a bit each
inline constexpr Fields<u16> striking_bones{640, 4}; // the bones it strikes with: two hands, two feet
inline constexpr Field<u16> holds_up{648};        // not 0: what it carries is up over its head, no more on its way there
inline constexpr Field<u16> back_bone{650};       // which of its bones is its back
inline constexpr Field<u16> next_blow{652};        // which of the two blows of its hands comes next: 0 or 1
inline constexpr Field<u16> blink_steps{654};     // for how many steps it blinks: seen for two, not seen for two
inline constexpr Field<u32> last_busy{656};       // the step of the rules it last did anything, for its idle moves
inline constexpr Field<u32> held_since{660};      // the step it was last caught or let go, or caught another; or struck a blow
inline constexpr Field<s16> push{664};            // what its next step adds to its speed, along walk_angle
inline constexpr Field<u16> ground{666};          // the kind of ground under it, 0-8
inline constexpr Field<u16> swollen{668};         // how much bigger than usual it has been pumped up, 4096 = as much again
inline constexpr Field<u16> palette{670};         // which of the console's colour tables its picture has for itself (colour_table)
inline constexpr Field<u16> grip{672};            // how that ground takes it: how well its feet hold,
inline constexpr Field<u16> push_share{674};      // and how much is left of its push, of its brakes
inline constexpr Field<u16> brake_share{676};     // and of its top speed, of 4096
inline constexpr Field<u16> top_share{678};
inline constexpr Field<u16> pain_steps{680};      // for how many steps it has shown no pain, though it has little life left
inline constexpr Field<u16> hurt_shown{682};      // for how many steps it still counts as just hurt
inline constexpr Field<u16> ice_steps{684};       // in ice: steps since it last gave off cold
inline constexpr Field<u16> not_hit_steps{686};    // the computer's: how long it has been after someone without hitting them
inline constexpr Field<s16> slope_x{688};         // the ground's normal under it, away from the ground
inline constexpr Field<s16> slope_y{690};
inline constexpr Field<s16> slope_z{692};
inline constexpr Field<u32> said{696};            // what it said last, a sound that may go on, 0 none;
inline constexpr Field<u16> said_which{704};      // and what tells that sound from a later one in the same place
inline constexpr Field<u32> long_sound{700};      // the sound that goes on where it is, being pumped up or pumping; 0 none
// Its body moves in two parts, each with a move of its own at a time: below, a row of two is one for each of these
inline constexpr u32 UPPER = 0, LEGS = 1;         // its back, hands and eyes; its heels and toes
inline constexpr u32 PARTS = 2;
inline constexpr Field<u16> half_706{706};        // of a medic 24, of others whatever was there; nothing is known to read it
inline constexpr Fields<s16> frame{708, PARTS};   // the frame of its move that is shown
inline constexpr Fields<s16> frame_first{712, PARTS};   // the frame this move began with
inline constexpr Fields<s16> frame_last{716, PARTS};    // the one it ends with; played backwards, that is the earlier one
inline constexpr Fields<u32> forwards{728, PARTS};      // 1: its frames go up, 0: down
inline constexpr Fields<u32> busy{736, PARTS};    // what it is in the middle of (activity), 0 nothing
inline constexpr Fields<u32> busy_next{744, PARTS};     // and what it does as soon as it can, 0 nothing asked
inline constexpr Fields<u32> clip{752, PARTS};    // -> the move it makes now (clip), 0 none
inline constexpr Fields<u32> walk{760, PARTS};    // -> the steps it walks with (gait), 0 it does not walk
inline constexpr Field<u32> control{768};         // who steers it: BY_PLAYER or BY_COMPUTER
inline constexpr u32 BY_PLAYER = 1, BY_COMPUTER = 2;
inline constexpr Field<u32> stands_on{772};       // -> the thing it stands on, 0 the ground
inline constexpr Field<u32> grabbed{776};         // -> the unit it has caught and holds up, 0 none
inline constexpr Field<u32> held_by{780};         // -> the unit that has caught it, 0 none
inline constexpr Field<u32> route{784};           // -> the way its level has laid out for it, 0 none,
inline constexpr Field<u16> route_place{788};     // which place of it comes next, 0xFFFF none yet,
inline constexpr Field<u16> route_way{790};       // and 1: along it, not back
inline constexpr Field<u32> team{792};            // -> its team
inline constexpr Field<u32> thrown_how{796};      // what being thrown does to it (THROWN_...), 0 nothing more
inline constexpr u32 THROWN_DOWN = 1, THROWN_IN_SPARKS = 2, THROWN_SPINNING = 4;
inline constexpr Field<u32> thrown_since{800};    // the step it was thrown
inline constexpr Field<u32> thrown_by_type{804};  // the type of the unit that threw it, its place in the table of types
inline constexpr Field<u32> vehicle{808};         // -> the vehicle it is in, 0 on foot
inline constexpr Field<u32> near_vehicle{812};    // -> the vehicle it would get into now, 0 none
inline constexpr Field<s8> near_seat{816};        // and on which of its seats, NO_SEAT
inline constexpr Field<s8> seat_wanted{817};      // the computer's: 0 it wants to drive, more: to ride along; NO_SEAT: either
inline constexpr s8 NO_SEAT = -1;
inline constexpr Field<u8> tell_toy_steps{818};   // it has built something: in how many steps it says what, 0 not
inline constexpr Field<s16> powerup{UNIT_POWERUP};       // the power-up it has, as its toy's number
inline constexpr Field<u16> powerup_ticks{UNIT_POWERUP_TICKS}; // how long that power-up still lasts, in steps of the rules
inline constexpr u32 SHOT_ENDED_AT = 824;         // where the place begins at which the last shot of it ended,
inline constexpr Field<u32> shot_ended{832};      // and at which step of the battle
inline constexpr Fields<s16> lean{836, 3};         // how far its picture is pulled along x, along z and upwards, 4096 = its height;
inline constexpr Fields<s16> lean_speed{842, 3};   // and how fast it swings back, in a step
inline constexpr u32 LEAN_X = 0, LEAN_Z = 1, LEAN_UP = 2;    // on its way back into the battle LEAN_UP counts its steps
inline constexpr Field<u16> gait_number{848};     // which of its gaits it runs with: 0, or HOLDING_GAIT with a unit held up
inline constexpr u16 HOLDING_GAIT = 2, LEGS_LEAD_GAIT = 4;   // with LEGS_LEAD_GAIT its back goes with its legs; nothing sets it
inline constexpr Field<s16> life_to_come{850};    // life on its way to it, below 0 away from it, in 64ths
inline constexpr Field<u16> stunned_steps{852};   // for how many steps it is still stunned
inline constexpr Field<u16> dizzy{854};           // what the blows have added up to; at its type's stun_limit it is stunned
inline constexpr Field<u32> struck_by{856};       // -> the team of the last that hit it, for the count of who killed whom
inline constexpr u32 FOLLOWS = 860;               // where the end of the ground begins that it walks along (ground_end)
inline constexpr Field<u32> bubble{884};         // -> the mark over its head with what it says (over_head_mark), 0 none
inline constexpr u32 CARRIED_AT = 888;            // over its team's pad: where what it carries is held, a position; all 0: in its hands
inline constexpr Field<u32> has_shouted{896};      // of a superbuddy on its way into the battle: 1, once it was high up
inline constexpr Fields<u32> lost_hands{900, 2};  // dying: -> what each of its hands flies away with, a thing, 0 it has come down
inline constexpr Field<u16> alive_steps{908};     // how long it has been in the battle, counted once in 32 steps
inline constexpr Field<u16> scared_steps{910};    // for how many steps it still runs about in fright
inline constexpr Field<u32> robbed_by{912};       // -> the thief that has struck it and is about to have its weapon, 0 none,
inline constexpr Field<u32> robbed_since{916};    // and since which step of the rules
inline constexpr Field<u32> last_attacker{920};   // -> the unit that hit it last, 0 none or long ago
inline constexpr Field<u8> attack_voice{924};     // what that one boasts with (shot_type::voice)
inline constexpr Field<u8> attack_age{925};       // how many steps ago that was, 255 and more
inline constexpr Field<u16> last_taunt{926};      // the step it last told off one of its own side
inline constexpr Field<u32> shield_sound{928};    // the sound that its power-up makes as long as it lasts, 0 none
}

// ------------------------------------------------------------------ an animal
// Its record begins as a Buddy's (unit), but in place of what only Buddies have it goes on in one of these two ways.
namespace quadruped {                                 // one that goes on four legs
inline constexpr Field<u16> deeds{928};           // what its species does with a crate, a bit each:
inline constexpr u16 SNIFFS = 0x01, TOSSES = 0x02, SMASHES = 0x04;     // its action button does the first of these that it has
inline constexpr u16 EATS_CRATES = 0x10, THROWS_CRATES = 0x20;
inline constexpr u16 BLOWS_UP = 0x40;             // its fuse burns
inline constexpr Field<u16> fuse{930};            // for how many steps it has burnt
inline constexpr Field<u32> can_carry{936};       // not 0: it can pick up a crate
inline constexpr Fields<u32> front_hooves{940, 2}; // -> each in its picture (mesh_part), 0 it has none: the left one, the right one;
inline constexpr Fields<u32> rear_hooves{948, 2}; // the right one, the left one
inline constexpr Field<s16> forward_speed{956};   // how fast it goes the way it looks
inline constexpr Field<u16> bite_frame{958};      // the frame of its move at which the crate it eats is gone
}
namespace biped {                                    // one that goes on two
inline constexpr Field<u8> flags{896};
inline constexpr u8 AT_HOUSE = 0x08;              // it goes into its house, or is in it
inline constexpr u8 IN_SIGHT = 0x10;              // of a species that hides: it is not hidden now
inline constexpr Field<u8> action{897};           // what it does with its action button (Action), 0 nothing
enum Action : u8 { OPENS = 1, TOSSES = 2, SMASHES = 4 };
inline constexpr Field<u32> can_carry{900};       // not 0: it can pick up a crate
}

// ------------------------------------------------------------------ a view
// A player's part of the screen, with the camera that follows a unit and the panels that tell how that unit is.
namespace view {
inline constexpr Field<u32> unit{0};              // -> whom it follows, 0 no one
inline constexpr Field<u32> camera{4};            // -> its camera
inline constexpr Field<u32> picture{8};           // -> its part of the screen (view_picture)
inline constexpr u32 SIZE = 316;
inline constexpr Field<u16> player{12};           // whose it is, the number of the team
inline constexpr Field<u16> pad{14};              // which of the 8 pads its player has (controller)
inline constexpr Field<u32> wants_next{16};       // 1: it is to follow the next unit of the team: its player asks, or its own is dying
inline constexpr Field<u32> wait_steps{20};        // for how many steps it does not go on to another unit again
inline constexpr Field<u32> buttons{24};           // -> which button of the pad stands for which of the game's own, a u16 each
inline constexpr Field<u16> panel_y{26};          // of one of its panels: how high it is on the screen
inline constexpr u32 PANELS = 28, PANEL_BYTES = 64, PANEL_COUNT = 4;   // life and the like, one after the other,
inline constexpr u32 TEAM_PANEL = 284;            // and one of another kind
inline constexpr Field<u32> word_picture{304};    // -> the game's own picture of the big word, 0 none; the second is never there
inline constexpr Field<u32> second_word_picture{308};
inline constexpr Field<u8> word{312};             // the big word over it: READY 2, GO 3, won 4, lost 5, time is up 6, a draw 7
inline constexpr Field<s8> word_steps{313};       // for how many pictures it has been there
}
namespace view_panel {                             // one of its panels
inline constexpr Field<s16> wanted{14};           // of a counter: out of how many
}
// What a unit is told to do, by its player's pad or by its mind: a part of the unit (unit::buttons_held and the like), which
// the game's routines take by itself
namespace orders {
inline constexpr Field<u16> buttons_held{10};     // in the game's own bits
inline constexpr Field<s16> walk_x{14}, walk_z{16};   // where to, in the world,
inline constexpr Field<s16> pad_x{18}, pad_z{20};     // and as the pad has it
}
// One of the console's pads, as it was last read and as its motors are to run
namespace controller {
inline constexpr u32 SIZE = 16;
inline constexpr Field<u32> buttons{0};           // those held, in the console's own bits; in the upper half
inline constexpr Field<u16> held{0}, pressed{2};  // those that were not held the time before
inline constexpr Field<s32> small_motor_steps{4}; // for how many steps the small motor goes on,
inline constexpr Field<s32> big_motor_force{8};   // and how hard the big one shakes, less with every step
inline constexpr Field<u8> small_motor{12}, big_motor{13};   // what the pad is sent of them
inline constexpr Field<u8> stick_x{14}, stick_y{15};         // the left stick, 0 to 255 each: to the right, and down
}
// What belongs to a player's part of the screen, a row for each player
namespace view_link {
inline constexpr u32 SIZE = 12;
inline constexpr Field<u32> picture{0}, camera{4}, view{8};   // -> its part of the screen, its camera, its view (view)
}
// A box on the screen, in pixels
namespace screen_box {
inline constexpr Field<s16> left{0}, top{2}, wide{4}, high{6};
}
// The part of the screen that a view has
namespace view_picture {
inline constexpr Field<s16> left{0}, top{2}, wide{4}, high{6};
inline constexpr Field<s16> shown_left{8}, shown_top{10}, shown_wide{12}, shown_high{14};   // what of it is on the screen
inline constexpr Field<u32> shown_size{12};       // the last two at once
inline constexpr Field<s16> angle_across{16}, angle_down{18};   // how wide and how high the camera sees
inline constexpr Field<u32> distance{20};         // from the eye to the picture, in pixels
inline constexpr Field<u32> flags{24};
inline constexpr u32 OFF_SCREEN = 0x1;            // nothing of it is on the screen
inline constexpr Field<u32> step{28}, draw{32};   // -> the routines that go on by one picture, and draw it
inline constexpr u32 SIZE = 36;
}
namespace camera {
inline constexpr u32 SIZE = 120;
inline constexpr u32 POSITION = 0;                // where its eye is
inline constexpr Fields<s16> angles{8, 3};
inline constexpr Fields<u32> angles_by_words{8, 2};   // the same, two at once, and two bytes nobody reads
inline constexpr Field<s32> back{16};             // how far behind the place it looks at it is,
inline constexpr Field<s32> turn{20};             // on which side of that,
inline constexpr Field<s32> tilt{24};
inline constexpr Field<s32> up{28};               // and how high over it, up is negative
inline constexpr Field<s32> back_wanted{32};      // and what these four go to, a part of the way in each step
inline constexpr Field<u32> turn_wanted{36};
inline constexpr Field<s32> tilt_wanted{40};
inline constexpr Field<s32> up_wanted{44};
inline constexpr Field<u32> zero_48{48};
inline constexpr Field<s32> speed{52};            // which part of the way, 4096 is all of it
inline constexpr Field<s32> turn_speed{56};
inline constexpr Field<u32> angle{60};            // which of the VIEWS it is seen from, one after the other as its player asks
inline constexpr u32 VIEWS = 8;
inline constexpr u32 FOCUS = 64;                  // the place it looks at, a position
inline constexpr u32 LAST_POSITION = 72;          // where it was a step before,
inline constexpr u32 LAST_ANGLES = 80;            // and its angles
inline constexpr Field<u32> own_bit{88};          // 1 for the first camera, 2 for the second, 4 ...
inline constexpr Field<u32> mode{92};             // how far from its unit it stays, and how high, one of these:
enum Mode : u32 {
    FROM_AFAR = 0,                                // from the side its player chose, as in FROM_ABOVE
    FROM_BEHIND = 1,
    FLOWN = 2,                                    // with a pad
    STANDS_STILL = 3,
    FROM_ABOVE = 4,
    AT_THE_GROUND = 5,                            // it looks at the ground under its unit
    FROM_ABOVE_WITHOUT_AIM = 6,
    LOOKS_AT_PLACE = 7,                           // its unit has no say in it, it looks at `place`
    LOOKS_AT_FACE = 8,                            // from in front of its unit, which greets, is glad or is sad
    FROM_FAR_ABOVE = 9
};
inline constexpr u32 NO_MODE = 0xFFFFFFFFu;        // not yet
inline constexpr Field<u32> last_mode{96};
inline constexpr Field<u32> flags{100};
inline constexpr u32 GOES_AT_ONCE = 0x1;          // in its next step it does not glide
inline constexpr u32 LOOKS_ABOUT = 0x2;           // it is turned away from its unit by its player,
inline constexpr Field<s16> about_x{104}, about_z{108};   // to a place so far from it
inline constexpr Field<u32> place{112};           // -> a position
inline constexpr Field<u16> shaking_steps{116};   // for how many steps the picture shakes,
inline constexpr Field<u16> shaking{118};         // and how much
}

// ------------------------------------------------------------------ a type of unit
// what a unit's picture is drawn from: a matrix for each of its bones
namespace figure {
inline constexpr Field<u32> model{0};             // -> the model it draws, 0 none
inline constexpr Field<u32> bones{4};             // -> the first bone's matrix
inline constexpr Field<u16> place{8};             // which of the battle's figures it is
inline constexpr u32 SIZE = 12;
}
// the kinds of things that are drawn as a model, each of which says which one of its kind it is
namespace model_kind {
inline constexpr u32 UNIT = 0, WORN = 1, HELD_IN_MOVES = 2, VEHICLE = 3, WEAPON = 4, SHOT = 5;
}
// a model: the shape of what is drawn, before it is turned and put in its place
namespace model {
inline constexpr u32 NAME = 0;                    // where its name begins, letters up to a 0. What a thing of the scenery is goes by it
inline constexpr u32 NAME_BYTES = 32;
inline constexpr u32 HEAD = 36;                   // bytes, and after them a word for each mesh
inline constexpr Field<u16> mesh_count{32};       // scenery has more than one: whole and wrecked
inline constexpr Field<u32> mesh{36};             // -> its mesh, the first one,
inline u32 mesh_at(u32 a_model, u32 number) { return mem_read32(mesh.at(a_model) + number * 4); }   // -> any of them
}
namespace mesh {
inline constexpr u32 MIDDLE = 44;                 // where the middle of the whole begins, a position
inline constexpr Field<s16> part_count{2};
inline constexpr Field<u32> parts{8};             // -> its parts, one for each bone
inline constexpr Fields<s16> low_corner{52, 3};   // the box round the whole: its corner at the least x and z, at the foot of it,
inline constexpr Fields<s16> high_corner{60, 3};  // and the one across. Up is negative, so the foot has the larger y
inline constexpr Field<u16> half_0{0};            // from the file; nothing is known to read it
inline constexpr Field<u16> radius{4};            // of the ball round the whole, by which a view leaves it out
inline constexpr u32 NAME = 12, NAME_BYTES = 32;
inline constexpr u32 HEAD = 68;                   // bytes before its parts
}
namespace mesh_part {
inline constexpr u32 SIZE = 116;
inline constexpr Fields<s16> angles{0, 4};        // how it is turned at rest,
inline constexpr u32 AT_REST = 16;                // and the same with its middle, as a bone
inline constexpr Fields<s16> middle{8, 4};        // in the bone's own axes
inline constexpr Field<u16> half_50{50};          // 0 for a part that never stands for a shape of the body, nor changes its colours
inline constexpr Fields<s16> low_corner{52, 3};   // as of the whole mesh, turned as it is at rest
inline constexpr Fields<s16> high_corner{60, 3};
inline constexpr Field<u16> picture_begins{68};   // where in its page its picture begins, x and y a byte each. Drawing moves it on
                                                  // for a vehicle's tracks, which run
inline constexpr Field<u16> picture_palette{70};  // where in the video memory the palette of its picture is, 0 it has no picture
inline constexpr Field<u16> picture_page{72};     // and which part of the video memory it is in
inline constexpr Field<u16> tint{74};             // not 0: the next picture draws it in another tint, and clears this
inline constexpr Field<u32> plain_colour{76};     // its colour without a picture: red, green and blue, 8 bits each, red lowest
inline constexpr Field<u8> plain_command{79};     // and above them bits of the command that draws it so: drawing sets there whether it is seen through
inline constexpr Field<u32> polygons{80};         // -> what is drawn of it, 0 there: nothing
inline constexpr u32 NAME = 84, NAME_BYTES = 32;  // where the name of its bone begins, letters up to a 0
}
// A file of a model on the disc: the model's own record, but in place of each mesh its data, one after the other. A length has a
// mark in its lowest bit, which is not part of it
namespace mesh_file {
inline constexpr Field<u16> has_meshes{34};
inline constexpr u32 MESHES = 36;                 // where the first begins
inline constexpr Field<u32> head_bytes{0};        // of a mesh: how far its first part is
inline constexpr Field<u16> half_4{4}, part_count{6};
inline constexpr u32 NAME = 8;
}
namespace mesh_part_file {
inline constexpr Field<u32> head_bytes{0};        // how far what is drawn of it is, which begins with its own length
inline constexpr Fields<u32> packed_place{4, 2};  // its angles and its middle, packed (ENG 800B1778)
inline constexpr Field<u32> plain_colour{12};
inline constexpr Fields<s16> low_corner{16, 4}, high_corner{24, 4};   // not turned yet
inline constexpr u32 PICTURE = 32, PICTURE_BYTES = 8;   // the name of its picture, of 8 letters at most
inline constexpr u32 NAME = 40;
}
// What is drawn of a part: groups of three corners and faces between corners, one after the other in the order they are drawn
// in, up to a word that is 0. The first word of each tells which it is and has four numbers of 6 bits, from the lowest on:
// under which three of 64 numbers a group's corners are kept from there on, or between which of those kept a face lies.
namespace polygons {
inline constexpr u32 IS_FACE = 1u << 31;          // else three corners;
inline constexpr u32 HAS_PICTURE = 1u << 30;      // of a face, or else it is in the part's plain colour
inline constexpr u32 NUMBERS = 64, NUMBER_BITS = 6;
inline constexpr u32 number_in(u32 first_word, u32 which) { return first_word >> which * NUMBER_BITS & (NUMBERS - 1); }
}
namespace polygon_corners {
inline constexpr u32 SIZE = 40, CORNERS = 3;
inline constexpr Fields<s16> x{4, CORNERS, 4}, y{6, CORNERS, 4};   // in the bone's own axes; the z of the first is not beside
inline constexpr Field<s16> z_of_first{36};                        // those of the others
inline constexpr Fields<s16> z_of_others{16, CORNERS - 1};
inline constexpr Fields<s16> normal_x{24, CORNERS, 4}, normal_y{26, CORNERS, 4};   // which way the surface faces there, 4096 long
inline constexpr Field<s16> normal_z_of_first{38};
inline constexpr Fields<s16> normal_z_of_others{20, CORNERS - 1};
}
namespace polygon_face {
inline constexpr u32 PLAIN_SIZE = 4, PICTURE_SIZE = 12;
inline constexpr u32 NO_FOURTH = 0;               // the fourth number of a face with three corners
inline constexpr Fields<u8> picture_x{4, 4, 2}, picture_y{5, 4, 2};   // the point of the picture at each corner, from where
}                                                                    // the part's picture begins
namespace bone {
inline constexpr u32 SIZE = 32;
inline constexpr Fields<s16> turn{0, 9};          // 3 x 3, 4096 = 1
inline constexpr Fields<s32> place{20, 3};        // in the unit's own axes
}
// room for the bones of one animated figure
namespace bone_row {
inline constexpr u32 BONES = 10;
inline constexpr Field<u16> place{320};           // which of the battle's rows it is
inline constexpr u32 SIZE = 324;
}
// what a part of a unit is doing (unit::busy): one of these bits, or none
namespace activity {
inline constexpr u32 RUN = 0x0001;
inline constexpr u32 BACKWARDS = 0x0002, TO_LEFT = 0x0004, TO_RIGHT = 0x0008;   // it walks that way from where it looks
inline constexpr u32 IDLE = 0x0010;               // one of its idle moves
inline constexpr u32 LIFT = 0x0020;               // it picks up a crate
inline constexpr u32 STAND_LADEN = 0x0040, RUN_LADEN = 0x0080;  // with something in its arms or over its head
inline constexpr u32 LADEN_1 = 0x0100, LADEN_2 = 0x0200, LADEN_3 = 0x0400;     // three more moves with it, of two clips each
inline constexpr u32 BLOW_1 = 0x0800, BLOW_2 = 0x1000, KICK = 0x2000;          // it strikes; the kick is its legs'
inline constexpr u32 SHOOT = 0x4000, JUMP = 0x8000;
inline constexpr u32 LADEN_MOVES = LADEN_1 | LADEN_2 | LADEN_3, BLOWS = BLOW_1 | BLOW_2 | KICK;
inline constexpr u32 LADEN = LIFT | STAND_LADEN | RUN_LADEN | LADEN_MOVES;
inline constexpr u32 ATTACKS_ABOVE = BLOW_1 | BLOW_2 | SHOOT;  // begun, a target that was in reach stays so; so does it with a kick
}
// a move of a unit: the frames it goes through (ENG 80095D64 sets it up)
namespace clip {
inline constexpr Field<s16> place{0};             // its own, in the list of all clips
inline constexpr Field<s16> first{2};             // frame
inline constexpr Field<s16> last{4};
inline constexpr Field<u16> poses{6};             // the pose file its frames are in, by its place among those in memory
inline constexpr Field<u16> flags{8};             // what kind of move it is, a bit each
inline constexpr Field<u32> next{12};             // -> the next clip of the same category, 0 none
inline constexpr u32 SIZE = 16;
inline constexpr u16 JUMP = 0x0004, KICK = 0x0008, IDLE = 0x0010, LOOKOUT = 0x0020, VICTORY = 0x0040, ORDER = 0x0080;
inline constexpr u16 CELEBRATE = 0x0100, BRAKE = 0x0400, REPEATS = 0x0800, DEFEAT = 0x4000;
inline constexpr u16 SHOOT = 0x8008;              // both bits
inline constexpr u16 WITH_WEAPON = 0x8000;        // as a weapon's own moves are
}
// all the moves of a kind of unit (ENG 800958A4 makes one for each). The game asks it for a clip by category and place in
// the chain (ENG 80095F4C)
namespace moveset {
inline constexpr u32 SIZE = 140, CATEGORIES = 12;
inline constexpr Field<u16> poses{0};             // the pose file of its moves, by its place among those in memory
inline constexpr Field<u16> flags{2};             // the sort of body they are for, and
inline constexpr u32 MOVES_OF_THE_FIRST = 8;      // it has no moves of its own but those of type 1
inline constexpr u32 ANIMAL_BODY = 1, OTHER_BODY = 2, BUDDY_BODY = 4;   // the sorts
inline u32 body_sort(u32 moves) { return flags(moves) & ~MOVES_OF_THE_FIRST; }
inline constexpr u32 GAIT_SORTS = 2;
inline constexpr Fields<u32> gaits{4, GAIT_SORTS};   // -> the first gait of each of two sorts, 0 none,
inline constexpr Fields<u32> last_gait{12, GAIT_SORTS};   // and the last one
inline constexpr Fields<u32> chain{20, CATEGORIES};      // -> the first clip of each category, 0 none
inline constexpr Fields<u32> chain_end{68, CATEGORIES};  // -> the last one
inline constexpr Fields<u16> clips{116, CATEGORIES};     // and how many there are
inline constexpr u32 LADEN = 0, JUMP = 1, KICK = 2, IDLE = 3, LOOKOUT = 4, VICTORY = 5, ORDER = 6, CELEBRATE = 7, BRAKE = 8, DEATH = 9;
inline constexpr u32 DEFEAT = 11;
}
// The disc's file of the moves of all the kinds of unit: a head, a row for each kind, all the gaits and then all the clips
namespace moves_file {
inline constexpr Field<u16> kinds{2}, gaits{4};   // how many
inline constexpr u32 HEAD = 8;
}
namespace moveset_row {
inline constexpr u32 SIZE = 12;
inline constexpr Field<u16> poses{0}, flags{2};   // as in moveset
inline constexpr Field<u16> first_gait{4}, first_clip{6}, gait_count{8}, clip_count{10};
}
namespace gait_row {
inline constexpr u32 SIZE = 12;
inline constexpr Fields<u16> frames{0, 4};        // as in gait: begin, first, last, end
inline constexpr Field<u16> flags{10};
inline constexpr u16 FIRST_SORT = 0x0001;         // whatever else it says
inline constexpr u16 SECOND_SORT = 0x0010;
inline constexpr u16 POSES_OF_BUDDY = 0x0200;     // its frames are in the file of the Buddies, not in that of its own kind
}
namespace clip_row {
inline constexpr u32 SIZE = 8;
inline constexpr Fields<u16> frames{0, 2};        // the first and the last
inline constexpr Field<u16> flags{6};             // as in clip, and
inline constexpr u16 POSES_OF_BUDDY = 0x0200;
}
// where in the console's picture memory a table of 16 colours is
namespace colour_table {
inline constexpr u32 SIZE = 12;
inline constexpr Field<u16> x{0};
inline constexpr Field<u16> y{2};
inline constexpr Field<u16> width{4};
inline constexpr Field<u16> height{6};
inline constexpr Field<u16> code{8};              // the same place as the console's drawing commands have it
inline constexpr Field<u16> number{10};           // which one it is
}
// a file of poses (.PAD on the disc): after its head, for each bone its name and a pose for each frame (ENG 800ADD90)
namespace pose_file {
inline constexpr u32 MAGIC = 0x30444150;                 // "PAD0"
inline constexpr Field<u16> frames{4};
inline constexpr Field<u16> bones{6};
inline constexpr u32 HEAD = 8, NAME = 32, FRAME = 8;     // bytes
inline u32 bytes(u32 file) { return HEAD + bones(file) * (NAME + frames(file) * FRAME); }
inline u32 frame_at(u32 file, u32 bone, u32 frame) { return file + HEAD + bone * (NAME + frames(file) * FRAME) + NAME + frame * FRAME; }
}
// the steps of a unit that walks: a few frames to begin, those that come round again and again, a few to end (ENG 80095C74)
namespace gait {
inline constexpr u32 SIZE = 20;
inline constexpr Field<s16> place{0};             // its own, in the list of all gaits
inline constexpr Field<s16> begin{2};             // frame
inline constexpr Field<s16> first{4};             // of those that come round
inline constexpr Field<s16> last{6};
inline constexpr Field<s16> end{8};
inline constexpr Field<u16> poses{10};            // the pose file, as in clip
inline constexpr Field<u16> flags{12};
inline constexpr u16 STEPS_OUT = 0x0001;          // stopped before its last frame, it plays its end
inline constexpr u16 WITH_WEAPON = 0x8000;        // as in clip
inline constexpr Field<u32> next{16};             // -> the next gait of the same sort, 0 none
}
// A row of the disc's BUDDIES.BIN, as the game keeps it: the numbers every unit of that type has (made from it by
// GAME 800E2EBC).
namespace unit_type {
inline constexpr u32 SIZE = 196;
inline constexpr Field<u32> number{0};            // which row
inline constexpr u32 BUDDY = 1;                   // the one that a team begins with
inline constexpr u32 BOSS = 35;                   // the story's big enemy
inline constexpr u32 BUDDY_GHOST = 34;             // what comes in place of a team's last member
inline constexpr u32 MECH_LASER = 46, MECH_BOSS = 47, MECH_GATLING = 48;   // a hangar sends out the first and the last; the boss owns it
inline constexpr Field<u32> never_grabs{4};      // not 0: it catches no other unit; SEES_ALL: no one is invisible to it either
inline constexpr u32 SEES_ALL = 2;
inline constexpr Field<u16> top_speed{8};         // with free hands
inline constexpr Field<u16> half_10{10};
inline constexpr Field<u16> top_speed_carrying{12}; // with a crate or a caught unit
inline constexpr Field<u16> half_14{14};
inline constexpr Field<u16> top_speed_heavy{16};  // with a heavy crate
inline constexpr Field<u16> half_18{18};
inline constexpr Field<s16> jump{20};             // how hard it jumps
inline constexpr Field<u16> half_22{22};
inline constexpr Field<u16> push{24};             // how fast it gathers speed
inline constexpr Field<u16> brake{26};            // how fast it loses it
inline constexpr Field<u16> turn{28};             // the most it turns in a step
inline constexpr Field<u16> warmth_kept{30};      // how much warmer or colder than its place it still is a step later, of 4096
inline constexpr Field<u16> life{32};             // what it starts with
inline constexpr Field<u16> blow_damage{34};      // of its bare hands; and what being thrown by it does to a unit, life or speed
inline constexpr Field<u16> half_36{36};
inline constexpr Field<u32> in_battle{40};       // not 0: its model and its mind are loaded with the battle
inline constexpr Field<u32> sneaks{44};           // not 0: it can make itself invisible
inline constexpr Field<s16> own_weapon{48};       // what each of its type comes with, a number of the tables of weapons
inline constexpr Field<s16> own_vehicle{50};      // and of vehicles; NOTHING: without
inline constexpr s16 NOTHING = -1;
inline constexpr Field<u32> look_distance{52};     // how far its player can look about
inline constexpr Field<u32> aim_quickness{56};    // how fast it aims, and how far round, of 4096: its weapon's angles
inline constexpr Field<u32> aim_freedom{60};      // are taken this many times
inline constexpr Field<u32> moves{64};            // -> its moves (moveset)
inline constexpr Field<u16> flags_68{68};
inline constexpr u16 GREETS = 1;                  // the first of a player's team to arrive dances before it can be steered; then this is cleared
inline constexpr Field<u32> second_figure{72};      // -> what is drawn over it by its bones, a ninja's sword (figure), 0 nothing
inline constexpr Field<u16> stun_limit{76};       // so much of unit::dizzy stuns it,
inline constexpr Field<u16> stun_steps{78};       // for so many steps;
inline constexpr Field<u32> stun_recovery{80};    // so much of it wears off in a step
inline constexpr Field<u32> throw_strength{84};   // how fast what it held up flies away
inline constexpr Field<u32> word_88{88};
inline constexpr Field<u16> struggle_pause{92};   // whom it holds must press a button again within so many steps,
inline constexpr Field<u16> struggle_presses{94}; // and one of this type is free after so many presses
inline constexpr Field<u16> comes_back_after{96};  // so many steps after it died one the level placed comes back, NEVER_BACK: never
inline constexpr u16 NEVER_BACK = 0xFFFF;
inline constexpr Field<u16> placed{98};             // how many units of it the level has placed,
inline constexpr u32 PLACED_AT = 100, MOST_PLACED = 8;  // and where: a position each
inline constexpr Field<u8> route{164};             // the number of the round its units go, 0 none; the byte after it is only cleared
inline constexpr Field<u16> route_and_next{164};
inline constexpr Fields<u16> groups{166, 4};       // the numbers of the groups that have units of it,
inline constexpr Field<u16> group_count{174};      // and how many groups that are
inline constexpr Field<s16> alike{176};            // another type that looks the same: it holds the same in its moves, and what gives it has the same
                                                   // icon. NOTHING: none
inline constexpr Field<s16> model{178};           // which model it is drawn with, NOTHING: the one with its own number
inline constexpr Field<u32> body_shape{180};      // the shape of its body (body::shape), NONE: no unit of it has been measured yet;
inline constexpr Fields<s16> body_size{184, 4};   // of a pillar the radius, the height and how far up its middle is; of a box how wide,
                                                  // high and deep, and how far up its middle is
inline constexpr Field<u32> toy{192};             // -> the toy (toy) that gives a team one of this type, 0 none
}

// a row of BUDDIES.BIN itself, 32 numbers of 32 bits: from which one each number of a unit_type is made. Of those that go
// there under the same name nothing more is said here
namespace unit_row {
inline constexpr u32 SIZE = 128;
inline constexpr Field<u32> half_36{0}, life{4}, jump{8}, half_22{12}, aim_quickness{24}, aim_freedom{28}, blow_damage{32}, turn{40};
inline constexpr Field<u32> top_speed_carrying{44}, half_14{48}, top_speed_heavy{52}, half_18{56}, brake{60}, push{64}, top_speed{68};
inline constexpr Field<u32> half_10{72}, sneaks{80}, own_weapon{84}, own_vehicle{88}, never_grabs{92}, warmth_kept{96}, look_distance{100};
inline constexpr Field<u32> throw_strength{104}, struggle_presses{108}, struggle_pause{112}, stun_limit{116}, stun_steps{120};   // 0: the usual
inline constexpr Field<u16> alike{124}, model{126};
}

// ------------------------------------------------------------------ a piece of scenery
// A house, a tree, a team's base
namespace scenery {
inline constexpr u32 SIZE = 244;
inline constexpr u32 GRAVESTONES = 10;             // so many places after the level's own scenery are for them
inline constexpr Field<s16> smoke_steps{14};       // a wreck: for how many steps it still smokes
inline constexpr Field<u16> tilt{16};              // it is turned by about the axis along x: half a turn, it lies on its other side,
inline constexpr Field<s16> height_turned{154};    // and then stands so much higher
inline constexpr Field<s16> speed_y{54};           // how fast it falls
inline constexpr Field<s16> shown_colour{70};      // the colour of a team, on what shows one
inline constexpr Field<s16> own_colour{72};
inline constexpr Field<u32> flags{184};
inline constexpr u32 BASE = 0x01;                  // a team's base
inline constexpr u32 SLOPING = 0x06;               // either: its top is a slope that pushes off who stands on it
inline constexpr u32 LEANS_ALONG_X = 0x02, LEANS_ALONG_Z = 0x04;   // the two of SLOPING: a blow has set it swinging
inline constexpr u32 BASE_SIGN = 0x10;             // what stands by a base and shows its team's colour
inline constexpr u32 WRECKED = 0x20;               // broken: its second mesh is drawn, and a blow that spares scenery spares it
                                                   // too. A rule of the level can also do it, to a lantern: it is off
inline constexpr u32 GRAVESTONE = 0x80;            // it came down where a unit died (terrain::drop_gravestone)
inline constexpr u32 NO_TARGET = 0xB0;             // any of the last three: nobody aims at it
inline constexpr u32 FALLS = 0x100;
inline constexpr u32 SHOWS_COLOUR = 0x200;         // its picture is in shown_colour's
inline constexpr u32 HANGAR = 0x400;               // a base that builds units of its own, as long as it stands
inline constexpr u32 BODY_OF_PARTS = 0x800;        // its body is as its model says, part by part
inline constexpr u32 STIFF = 0x1000;               // a blow does not set it swinging
inline constexpr u32 BLINKS = 0x2000;              // a beacon: it blinks when a unit is sent to it
inline constexpr u32 CHARGER = 0x4000;             // a base that stands for those of all the teams the computer plays
inline constexpr u32 NO_TEAM_COLOUR = HANGAR | CHARGER;   // either: a base that does not show it
inline constexpr u32 GENERATOR = 0x8000;           // it breaks with the noise of a base
inline constexpr u32 ON_SHARED_MAP = 0x10000;      // a goal: nothing hurts it, and the map of three or four views shows it, like a base
inline constexpr u32 SORT_13 = 0x20000;            // it answers so to what sort of thing it is; from its type (scenery_type)
inline constexpr u32 FROM_TYPE_200 = 0x40000;      // from its type too; nothing in these routines looks at it
inline constexpr u32 SQUASHED = 0x20000;           // this one is of thing::body_flags: something trod on it, and it springs back
inline constexpr Field<u32> base{188};             // -> the pad of the base it is, or stands by, 0 none
inline constexpr Field<u32> inhabitant{192};       // -> the unit inside, 0 no one
inline constexpr Field<u32> attacker{196};         // -> the team that hurt it last, to be told of when it breaks
inline constexpr Field<u32> previous_moving{200}, next_moving{204};   // -> its neighbours in the chain of what moves, 0 none
inline constexpr u32 AXES = 3;                     // along x, along z, and
inline constexpr u32 STRETCHED = 2;                // how much higher than at rest it is, and as much less wide and deep
inline constexpr Fields<s16> bend{208, AXES};      // how far it is out of shape now, 4096: as far as it is high,
inline constexpr Fields<s16> lean{214, AXES};      // and how fast that changes: how a blow has pushed it over
inline constexpr Field<u16> blink_steps{220};
inline constexpr Field<u16> hidden_crates{222};    // that come out when it breaks
inline constexpr Field<u32> type{224};             // -> its type (scenery_type)
// Of a hangar. Its shutter opens for the crates that come down through it, and its door for the units it has made of them
inline constexpr Fields<u8> shutter_parts{228, 2}, door_parts{230, 2};   // which parts of its model those are
inline constexpr Field<u32> falling_pile{232};     // -> the crates that are coming down, 0 none
inline constexpr Field<u16> last_pile{238};        // the battle's clock when the last ones came in
inline constexpr Field<u16> door_open{240}, shutter_open{242};
}
// a type of scenery, a row of the level's STATICS.BIN
namespace scenery_type {
inline constexpr u32 SIZE = 72;
inline constexpr Field<u32> row{0};
inline constexpr Field<u32> number{4};             // the life it starts with; the lessons tell the types apart by it
inline constexpr Field<u32> flags{8};
inline constexpr u32 PRICKS = 0x01;                // a unit pumped up to the full bursts on it
inline constexpr u32 HURT_BY_WARMTH = 0x06;        // any of these: only what is warmer or colder than the place hurts it, and
inline constexpr u32 HURT_BY_HEAT = 0x04;          // without this only what is colder
inline constexpr u32 SHEDS_LEAVES = 0x08;          // when it is hit; and a blow that spares scenery does not spare it; an animal may live in it
inline constexpr u32 UNHARMED = 0x20;              // nothing hurts it
inline constexpr u32 COUNTED = 0x40;               // the computer counts it when it asks how much stands around it
inline constexpr u32 FLAG_200 = 0x200, SORT_13 = 0x400;   // what is of this type has scenery::FROM_TYPE_200, SORT_13
inline constexpr Field<u32> points{12};            // what it answers when the game asks what it is worth
inline constexpr Field<u32> gives_chance{16};      // of 4096, that it leaves its gifts behind
inline constexpr Field<u32> gift_count{20};
inline constexpr u32 GIFTS = 24, GIFT_BYTES = 8;   // where they begin: each
inline u32 gift(u32 type, u32 number) { return type + GIFTS + number * GIFT_BYTES; }
inline constexpr Field<u32> blast{64};             // how big a cloud it breaks in
inline constexpr Field<u32> word_68{68};
}
namespace scenery_gift {
inline constexpr Field<u32> toy{0};                // -> what it is (toy)
inline constexpr Field<u32> how_many{4};
}
// those rows as the file has them
namespace scenery_file {
inline constexpr Field<u32> count{4};
inline constexpr u32 ROWS = 12, ROW_BYTES = 64, GIFT_BYTES = 8;   // after the last row the gifts of all of them
inline constexpr Field<u32> flags{32}, life{36}, points{40}, gift_count{44}, first_gift{48}, gives_chance{52}, word_68{56}, blast{60};
inline constexpr Field<u16> toy_row{0};            // of a gift: which of all the toys, and how many
inline constexpr Field<u32> how_many{4};
}

// a vehicle or turret that the level places
namespace placed_vehicle_row {
inline constexpr u32 SIZE = 8;
inline constexpr Field<s16> x{0}, z{2};
inline constexpr Field<u16> turned{4};            // the angle; on a custom level over its 12 bits the base it names, 1 to 6, 0 none
inline constexpr u32 BASE_SHIFT = 12;
inline constexpr Field<s16> number{6};            // of the vehicle (vehicle::number)
}

// what a base is to its team
namespace base {
inline constexpr Field<u32> team{324};            // -> whose it is
}

// ------------------------------------------------------------------ a weapon in someone's hands
namespace weapon {
inline constexpr u32 SIZE = 264, BARRELS = 4;
inline constexpr Field<u32> routines{4};           // -> the table of the game's routines for it
inline constexpr Field<s16> place{74};             // which place of the list of weapons it has
inline constexpr u32 TURN = 24;                   // where its rotation begins, a 3 x 3 matrix
inline constexpr Field<u32> flags{80};
inline constexpr u32 SHOWN = 0x10;                // it is drawn
inline constexpr u32 UNKNOWN_08 = 0x08;           // every new weapon has it
inline constexpr Field<u32> model{100};           // -> its model
inline constexpr Field<u32> muzzle_out{184};       // how far its muzzle is from what holds it, along the longer of x and z
inline constexpr Field<u16> countdown{188};        // steps to its next shot within a burst; of the Armageddon barrel: until it goes off
inline constexpr Field<u16> pause{190};            // steps to its next burst
inline constexpr Field<u32> type{192};            // -> the numbers of its type (weapon_type)
inline constexpr Fields<s16> muzzle{196, 3};      // where its next shot comes out, in the world
inline constexpr Field<u16> half_204{204};
inline constexpr Field<u16> shots_of_burst{206};   // how many it has fired of this burst
inline constexpr Field<u16> rounds{208};           // the ammunition it brings, until it has an owner to give it to
inline constexpr Field<u32> owner{212};            // -> the unit or the vehicle whose it is
inline constexpr Field<u32> fires{216};           // 1: it is about to shoot, as soon as the move for it has come so far
inline constexpr Field<u32> game_number{220};     // which weapon of the game it is
inline constexpr Fields<u16> barrels{224, BARRELS}; // the parts of its model that shots come out of
inline constexpr Field<u16> barrel_count{232};
inline constexpr Field<u16> barrel{234};          // which of them is next
inline constexpr Field<u16> left_palm{236}, right_palm{238};   // the parts of its model where the hands hold it
inline constexpr Field<u32> last_shot{240};        // the battle's clock when it last shot
inline constexpr u32 PLACE = 196;                 // where the place begins its shots start from, a position
inline constexpr Field<u32> held_unit{248};       // -> the unit that the boss's weapon is sucking in, 0 none,
inline constexpr Field<u32> held_since{252};      // and the battle's clock when it began
inline constexpr Field<u32> long_sound{244};      // the sound it goes on making as it shoots, 0 none
inline constexpr Field<u32> sound_ends{256};      // 1: that sound is to fade
inline constexpr Field<u16> waits{260};           // countdown and pause together: 0, it may shoot
}

// ------------------------------------------------------------------ a type of weapon
// Made from a row of the disc's WEAPONS.BIN; the names in brackets are docs/TBWEAPONS_FORMAT.md's.
namespace weapon_type {
inline constexpr u32 SIZE = 92;
inline constexpr Field<u16> half_0{0}, half_2{2}; // cleared as it is made; nothing is known to read them
inline constexpr Field<u16> folder{4};            // the folder of the game's files with what it looks like, NO_FOLDER none
inline constexpr u16 NO_FOLDER = 0xFFFF;
inline constexpr Field<u16> reach{8};             // from how far the computer uses it, 0: as its shot says
inline constexpr Field<u16> between_bursts{10};   // steps from the last shot of a burst, on top of those below
inline constexpr Field<u16> between_shots{12};    // steps from any shot
inline constexpr Field<s16> spread{14};           // SPREADS: the angle its shots leave within
inline constexpr Field<u16> burst{16};            // shots in a burst
inline constexpr Field<u16> ammo_a_shot{18};
inline constexpr Field<u16> ammunition{20};       // what it comes with, and what one more brings to who has one already
inline constexpr Field<u16> shot_speed{22};       // how fast its shots leave
inline constexpr Field<u32> tilt{24};             // the angle they leave at, up from where it looks
inline constexpr Field<u32> shot{28};             // -> the type of its shots (shot_type)
inline constexpr Field<u32> shot_number{32};      // and which one that is
inline constexpr Field<u32> lock_least{36};       // so near, a target is in reach whatever its direction (lock_min_distance)
inline constexpr Field<u32> lock_most{40};        // and so far it can be aimed at (lock_max_distance)
inline constexpr Field<u32> aim_up{44};           // how far it can be tilted, as an angle
inline constexpr Field<u32> aim_round{48};        // how far round to each side it finds targets and follows them
inline constexpr Field<u32> aim_step{52};         // the most its aim turns in one step
inline constexpr Field<u16> targets{60};          // what it aims at by itself:
inline constexpr u16 BASES = 0x003, CRATES = 0x004, TOYS = 0x008, VEHICLES = 0x010, UNITS = 0x020, SHOTS = 0x100;
inline constexpr Field<u16> shots_at_once{62};    // that leave together, a shotgun's; ammo_a_shot is for each
inline constexpr Field<s16> recoil{64};           // how hard it pushes back who fires it, of 4096
inline constexpr Field<u16> flags{66};
inline constexpr u16 SPREADS = 0x01;
inline constexpr u16 UNKNOWN_02 = 0x02;           // as its row says; nothing is known to look at it
inline constexpr u16 FROM_THE_MUZZLE = 0x04;      // it is aimed along the line from its muzzle; the others straight ahead only
inline constexpr u16 WAITS_FOR_MOVE = 0x08;       // its shot leaves at a certain frame of the move it is shot with
inline constexpr u16 BETTER = 0x10;               // the better one of two (shot::BETTER_WEAPON)
inline constexpr u16 LONG_SOUND = 0x20;           // it makes one sound for as long as it fires, not one for each shot
inline constexpr Field<u32> walk{68};             // -> how a unit runs with it (gait), 0 as without
inline constexpr Field<u32> shoot{72};            // -> how it shoots with it (clip); the next clip is how it holds it
inline constexpr Field<s16> shot_frame{76};       // the frame of that move when the shot leaves
inline constexpr Field<u16> hold{78};             // which way it is held, one of 14: each has moves of its own
inline constexpr Field<u16> value{80};            // how much the computer likes it
inline constexpr Field<u32> best_distance{84};    // from where the computer likes to use it
inline constexpr Field<u32> model{88};            // -> its model; before that is read WANTED: the battle needs it, or 0
inline constexpr u32 WANTED = 1;
}
// A row of that file: 25 numbers of 32 bits. What has the name of a field of the type above goes there
namespace weapon_row {
inline constexpr u32 SIZE = 100;
inline constexpr Field<u32> folder{0}, ammunition{4}, ammo_a_shot{8}, between_shots{12}, between_bursts{16}, spread{20};
inline constexpr Field<u32> unknown_02{24}, burst{28}, reach{32}, shot_speed{36}, tilt{40}, shot_number{44};
inline constexpr Field<u32> lock_least{56}, lock_most{60}, aim_up{64}, aim_round{68}, aim_step{72}, targets{76}, shots_at_once{80};
inline constexpr Field<u32> waits_for_move{84};   // 1: weapon_type::WAITS_FOR_MOVE
inline constexpr Field<u32> recoil{88};           // of 64
inline constexpr Field<u32> value{92}, best_distance{96};
}

// ------------------------------------------------------------------ a team
namespace team {
inline constexpr u32 UNIT_PLACES = 12;             // the most members a team has
inline constexpr u32 ALLY_PLACES = 20;             // the most teams it knows: every one of the table (team_table.h)
// What single routines of the game's own still read is where the game had it
inline constexpr Field<u32> colour{0};
inline constexpr Field<u32> build_item{4};        // the item its build boxes have picked (build_hud.cpp)
inline constexpr Field<u32> captain{8};           // -> the unit the team turns to
inline constexpr Field<u32> empty_square{12};     // of its pad, where the computer last found a crate missing, ~0 none (ai_pad.cpp)
inline constexpr Field<u32> lost{16};             // not 0: it is out of the battle
inline constexpr Field<u32> word_20{20}, word_24{24};   // cleared as a battle starts
inline constexpr Field<u32> steered{28};          // -> the member its player steers, 0 none
inline constexpr Field<u32> order_mark{32};       // -> the mark over what its player's last order is about, 0 none
inline constexpr Field<s32> points{36};
inline constexpr Field<s16> facing_at_first{40};  // the angle its unit that greets looks at as it arrives; below 0, as a battle starts: its own
inline constexpr Field<s16> ghosts_left{42};      // Deathmatch: in place of the last member that dies a ghost comes, so often; below 0 always
inline constexpr Field<s16> last_boast{44};        // when one of it last boasted of a blow, in steps of the rules / 32; 32000 at first
inline constexpr Field<u32> builder{48};          // -> the member that last put the crates of something together
inline constexpr Field<u16> number{52};
// The lists (namespace game_list) of the places in use of the three rows further down: its members, the teams against it
// and those on its side
inline constexpr Field<u32> members{56};
inline constexpr Field<u32> alive{members.offset + 4};  // how many members are alive: game_list::used of the first
inline constexpr u32 ENEMY_LIST = 80, ALLY_LIST = 104;
inline constexpr Fields<u32> units{128, UNIT_PLACES};   // -> its members, 0 a free place
inline constexpr Field<u32> pad{216};             // -> its stacking pad
static_assert(units.offset + 4 * units.count <= pad.offset, "a team's members reach what comes after them");
inline constexpr Field<u32> free_build{220};      // not 0: it builds freely, no item picked
inline constexpr Field<u32> routines{224};        // -> the table of the game's routines for a team
inline constexpr u32 ENEMIES = 228;
inline constexpr Fields<u32> enemies{ENEMIES, ALLY_PLACES};    // -> the teams against it, 0 none
inline constexpr Fields<u32> allies{ENEMIES + 4 * ALLY_PLACES, ALLY_PLACES};   // -> the teams on its side, 0 none
inline constexpr u32 SIZE = allies.offset + 4 * ALLY_PLACES;
}

// ------------------------------------------------------------------ what a battle counts
// What is counted for each team, for the results; one record a team (counts_of, team_table.h).
namespace team_count {
inline constexpr u32 TEAMS = 12;                    // the most a battle can have
inline constexpr Fields<u16> kills{0, TEAMS};      // of the Buddies of each team
enum Counted : u32 {
    HARM_DONE = 0,                                 // by its shots, to Buddies
    CRATES_PUT_ON_PAD = 1, PILES_OPENED = 2, LOOSE_CRATES_OPENED = 3,
    SCENERY_WRECKED = 4,                           // and not a base
    TIMES_IN_VEHICLE = 5, TIMES_IN_THE_AIR = 6,    // every 32 steps a member is seen in one, on the ground or flying
    OTHER_ORDERS = 7, ORDERS_TO_DEFEND = 8,        // its player's. That these defend is a guess from the award they count for
    LOST = 9,
    LONGEST_LIFE = 10,                             // of a member, in times 32 steps
    BASES_WRECKED = 11, GHOSTS_KILLED = 12,
    OTHERS_KILLED = 13,                            // neither Buddies nor ghosts
    HARM_TO_OWN_SIDE = 14,
    COUNTED_THINGS
};
inline constexpr Fields<u16> counted{kills.offset + 2 * TEAMS, COUNTED_THINGS};
inline constexpr u32 AWARD_PLACES = 3;
inline constexpr u16 NO_AWARD = 0xFFFF;
inline constexpr Fields<u16> awards{counted.offset + 2 * COUNTED_THINGS, AWARD_PLACES};   // what the results give it
inline constexpr u32 SIZE = awards.offset + 2 * AWARD_PLACES;
}

// ------------------------------------------------------------------ what a camera sees with
// How to turn and move a place, as the console's geometry unit takes it
namespace matrix {
inline constexpr u32 SIZE = 32;
inline constexpr Fields<s16> turn{0, 9};          // row by row, 4096 is 1
inline constexpr Fields<s32> move{20, 3};
}
// One side of what a view sees, as the direction square to it that points inside, 4096 long
namespace view_side {
inline constexpr u32 SIZE = 8;
inline constexpr Field<s16> x{0}, y{2};
inline constexpr Field<u32> z{4};                 // of which only the lower half counts
}

// ------------------------------------------------------------------ a position
// A point in the world, wherever a record keeps one: a tile of ground is 512 long, a crate 256, up is negative.
namespace position {
inline constexpr u32 SIZE = 8;                    // the last two bytes are seldom used, but the game copies them along
inline constexpr Field<s16> x{0};
inline constexpr Field<s16> y{2};
inline constexpr Field<s16> z{4};
inline constexpr Field<u16> half_6{6};            // in a place a mind walks to: the point of a route along the ground's end that it is, 0xFFFF none
inline constexpr Field<u32> first_half{0};        // x and y, z and the rest: to copy one
inline constexpr Field<u32> second_half{4};
}

// ------------------------------------------------------------------ a crate
// Also a pile, which is one crate several squares big: the crates it was made from are gone. Where the crates are:
// crates_at (places_routines.h).
namespace crate {
inline constexpr u32 SIZE = 240, PLACES = 45;      // the game's list; how many this battle has: crates_most (places_routines.h)
inline constexpr u32 POSITION = 8;                // where its position begins
inline constexpr Field<s16> x{8};
inline constexpr Field<s16> y{10};
inline constexpr Field<s16> z{12};
inline constexpr u32 ANGLES = 16;                 // where the angles it is turned by begin: these three
inline constexpr Field<s16> tilt_x{16};
inline constexpr Field<s16> facing{18};
inline constexpr Field<s16> tilt_z{20};
inline constexpr Fields<s16> turn{24, 9};         // the same as a rotation, a 3 x 3 matrix, 4096 = 1
inline constexpr u32 POSITION_BEFORE = 44;        // where the position it had before its last step begins
inline constexpr Field<s16> y_before{46};
inline constexpr u32 SPEED = 52;                  // where its speed begins, three numbers like a position: in a step it
inline constexpr Field<s16> speed_x{52};          // falls a 64th of it
inline constexpr Field<s16> speed_y{54};
inline constexpr Field<s16> speed_z{56};
inline constexpr Field<s16> place{74};            // its number in the list
inline constexpr Field<s16> push{68};             // how fast it moves over the ground by itself, along its heading
inline constexpr Field<u32> state{80};
inline constexpr u32 LOOSE = 0x4;                 // it falls or flies: no one can take it
inline constexpr u32 CARRIED = 0x8;               // a unit holds it
inline constexpr u32 LANDS = 0x40;                // its last step brought it down on something
inline constexpr u32 MOVED = 0x80;                // its last step took it somewhere
inline constexpr u32 SPUN = 0x200;                // as unit::SPUN; no routine of the crates sets it, landing ends it
inline constexpr u32 IN_VEHICLE = 0x1000;
inline constexpr u32 BODY = 104;                  // where its body begins: its shape for collisions
inline constexpr Field<u32> flags{184};
inline constexpr u32 PUT_ON_PAD = 0x1;            // it was just put there: is there a pile it can join?
inline constexpr u32 REFUSED = 0x2;               // it came down on a full place of a pad, and slides off
inline constexpr u32 OVER = 0x4;                  // the battle's next step removes it
inline constexpr u32 PARACHUTE = 0x8;             // it comes down slowly, under one
inline constexpr u32 BLUE = 0x40, BLACK = 0x80;   // its colour, a red one has neither. BLUE is a mega crate, which slows
inline constexpr u32 TUMBLES = 0x10;              // it turns over and over as it flies
inline constexpr u32 WITH_A_BANG = 0x20;          // an explosion is seen where it was, when it goes
inline constexpr u32 STAYS = 0x100;               // it is not looked at again after it was put down, and joins nothing
inline constexpr u32 GIVES_NOTHING = 0x200;       // no toys come out for the crates of its pile there is no room for
inline constexpr u32 MEETS_ONLY_CRATES = 0x400;   // a mission's, falling: nothing else stops it, until something hits it
inline constexpr u32 BLACK_GIVES = 0x3FF000;      // of a mission's black crate: a bit for each toy that may be inside, from
inline constexpr u32 BLACK_GIVES_SHIFT = 12;      // this one on
inline constexpr u32 COLOURS = BLUE | BLACK;      // its carrier more; no one can carry a BLACK one, a mission's
inline constexpr u32 BALL = STAYS;                // so is the ball of a Bomb Ball battle
inline constexpr u32 LIT = 0x800;                 // and its fuse burns
inline constexpr Field<u32> zone{188};            // -> the drop zone it fell in, until someone takes it; 0 none
inline constexpr Field<u16> sides{192};           // squares wide, high and deep, two bits each from the lowest; NO_CRATE
inline constexpr u16 NO_CRATE = 0;                // this place of the list is free
inline constexpr u16 SINGLE = 1 | 1 << 2 | 1 << 4;   // one crate, not a pile
inline constexpr Field<u32> on_pad{196};          // the number of the stacking pad it stands on, NO_PAD on plain ground
inline constexpr u32 NO_PAD = 0xFACEFACEu;
inline constexpr Field<u8> pad_x{200};            // and the first square it covers there, y the layer
inline constexpr Field<u8> pad_y{201};
inline constexpr Field<u8> pad_z{202};
inline constexpr Field<u32> pad_square{200};      // the three in one word, pad_x the lowest byte
inline constexpr Field<s16> landing_x{204};       // where its parachute takes it
inline constexpr Field<s16> parachute_y{206};     // how high its parachute hangs: the picture works it out and only the picture asks
inline constexpr Field<s16> landing_z{208};
inline constexpr Field<u16> swing_angle{212};     // under its parachute it swings: where in the swing it is, 4096 to a round,
inline constexpr Field<u16> swing{214};           // and how wide, less and less near the ground
inline constexpr Fields<s16> lean{216, 3};        // how it is bent out of shape: which way its top points, and in the second
inline constexpr Fields<s16> lean_speed{222, 3};  // number how high it is, 4096 = as at rest. It springs back, at this speed
inline constexpr Field<u32> look{228};            // -> how crates of its colour are drawn
inline constexpr Field<u32> holder{232};          // -> the unit that carries it, 0 none
inline constexpr Field<u32> vehicle{236};         // -> the vehicle that has it, 0 none
}

// ------------------------------------------------------------------ a drop zone
// Where crates fall from the sky. Its red crates (0) and its blue ones (1) each have settings of their own.
namespace zone {
inline constexpr u32 SIZE = 76, COLOURS = 2;
inline constexpr u32 RED = 0, BLUE = 1;
inline constexpr s32 NO_END = -1;
inline constexpr u32 POSITION = 8;                // where the position of its middle begins
inline constexpr Field<s16> reach{14};            // from its middle to its farther side
inline constexpr Fields<u16> most{16, COLOURS};   // so many may lie there untouched
inline constexpr Fields<u16> waiting{20, COLOURS};   // and so many do now
inline constexpr Field<u32> squares{24};          // -> the squares crates fall on, u16 each, numbered along x and then z
inline constexpr Field<u16> square_count{28};
inline constexpr Fields<s16> supply{30, COLOURS}; // how many fall in the whole battle, negative: no end to them
inline constexpr Fields<u16> fallen{34, COLOURS}; // of those, how many have
inline constexpr Fields<u16> pause{38, COLOURS};  // the battle's steps from one crate to the next
inline constexpr Fields<u16> steps_left{42, COLOURS};   // and what is left of them now
inline constexpr Fields<u32> dropping{48, COLOURS};     // 1 while its crates fall
inline constexpr Field<u32> closed{56};           // not 0: nothing falls there now
inline constexpr Fields<s32> from{60, COLOURS};   // the battle's steps between which they fall
inline constexpr Fields<s32> to{68, COLOURS};     // negative: to the end of the battle
}

// the same in the settings of the levels, two numbers each. The zones of all the maps have their rows one after the other
namespace zone_row {
inline constexpr u32 SIZE = 40;
inline constexpr Fields<u32> at_first{0, zone::COLOURS};    // so many fall as the battle begins
inline constexpr Fields<u32> from{8, zone::COLOURS}, to{16, zone::COLOURS}, pause{24, zone::COLOURS}, most{32, zone::COLOURS};
}

// ------------------------------------------------------------------ the levels' settings
// The disc's LEVELS.BIN: a row for each map, then the timers of the power-ups (timer_row), their toys and the crate zones
// (zone_row) of all the maps
namespace level_row {
inline constexpr u32 SIZE = 128;
inline constexpr Fields<u32> motion{48, 3};       // three numbers of how things move; the middle one: how strongly they fall
inline constexpr Field<s32> cold_limit{60};       // the map's usual temperature: units that are colder grow slow
inline constexpr Field<u32> lava_temperature{64};
inline constexpr Field<u32> song{72};
inline constexpr Field<u32> pause{76};            // of the zones without a row
inline constexpr Field<u32> timer_count{100}, first_timer{104};
inline constexpr Field<u32> word_108{108}, word_112{112};
inline constexpr Field<u32> zone_count{116}, first_zone{120};
inline constexpr Fields<s16> hidden_toys{124, 2}; // the numbers of the toys that the map itself hides, NO_TOY none
inline constexpr s16 NO_TOY = -1;
}
namespace level_settings {
inline constexpr Field<u16> map_count{0};
inline constexpr u32 ROWS = 4;
inline u32 row(u32 file, u32 map) { return file + ROWS + map * level_row::SIZE; }
inline constexpr Field<u32> timer_count{0}, toy_count{4};                 // behind the rows of the maps
inline u32 counts(u32 file) { return row(file, map_count(file)); }
inline u32 timers(u32 file) { return counts(file) + 8; }
inline u32 toys(u32 file) { return timers(file) + timer_count(counts(file)) * 28; }          // 28: timer_row::SIZE
inline u32 zone_rows(u32 file) { return toys(file) + toy_count(counts(file)) * 4 + 4; }   // a number of theirs stands before
}

// what lights the map: from where each of three lights comes, the light in the shade, then the three colours
namespace lights {
inline constexpr Fields<s16> towards{0, 9};       // where each light is, x, y and z
inline constexpr Fields<u16> shade{18, 3};
inline constexpr Fields<s16> colours{24, 9};      // red of each light, then green, then blue: shares of 4096
}

// ------------------------------------------------------------------ a toy
// What a pile can turn into: a record of the game's table of toys, which it makes from the disc's TOYS.BIN (12 bytes each there).
namespace toy {
inline constexpr u32 SIZE = 24;
inline constexpr Field<u32> row{0};               // which of all the toys there are
inline constexpr Field<u32> kind{4};              // VEHICLE, WEAPON ...
inline constexpr u32 POWERUP = 0, VEHICLE = 1, WEAPON = 2, BUDDY = 3;
inline constexpr Field<u32> number{8};            // which one of that kind
// the toys that are power-ups, by their number; the ones named here last for a while
inline constexpr u32 FIRST_POWERUP = 62, LAST_POWERUP = 83;
inline constexpr u32 HEART = 62, AMMUNITION = 63;
inline constexpr u32 FAST_FEET = 64, GUN_FRENZY = 65, SHIELD = 68, JET_PACK = 69, ROCKET_BOOTS = 70, SUPER_VISION = 75;
inline constexpr u32 BELL = 84;                    // what is to be fetched in some battles, of one of four colours
inline constexpr u32 PHREAK = 79, FISHY = 80, HEAVY_BOOTS = 81;
inline constexpr Field<u16> picture{12};           // the picture for it on the disc, NO_PICTURE none
inline constexpr u16 NO_PICTURE = 0xFFFF;
inline constexpr Field<u16> icon{14};              // its picture over the pile that gives it
inline constexpr Field<u32> name{16};               // -> what it is called, 0 none
inline constexpr Field<u32> name_shown{20};        // 1: a player has been told its name, which happens once in a mission
}

// ------------------------------------------------------------------ a weapon, and one in a Buddy's hands
// A weapon as the battle made it from a row of the disc's WEAPONS.BIN (GAME 801044B4): one for each kind the battle
// has. What a Buddy holds (unit::in_hand) is a thing of its own, which points at the weapon it is.
namespace weapon {
inline constexpr Field<u16> number{6};            // which weapon of the game's table, 0 to 88
}
namespace held_thing {
inline constexpr Field<u32> weapon{192};          // -> the weapon (namespace weapon) this thing in a hand is
}

// ------------------------------------------------------------------ a stacking pad
// The square by a team's base where its crates are stacked into things: 3 x 3 places, 3 high.
namespace pad {
inline constexpr u32 SIZE = 328;
inline constexpr u32 SIDE = 3, LAYER = SIDE * SIDE, SQUARES = LAYER * SIDE;   // the game's own pads use 2 x 2 of them
inline constexpr u32 POSITION = 8;                // where the position of its middle begins
inline constexpr Field<s16> x{184};               // its first corner, and its sides
inline constexpr Field<s16> z{186};
inline constexpr Field<s16> width{188};
inline constexpr Field<s16> depth{190};
inline constexpr Fields<u32> places{192, SQUARES};   // -> the crate in each, 0 none: x + SIDE * z + LAYER * height
inline constexpr Field<u32> last_put{300};        // the battle's clock when a crate was last put on it
inline constexpr Field<u16> half_304{304};
inline constexpr Field<u32> off{308};             // not 0: nothing can be stacked on it now
inline constexpr Field<u32> base_thing{312};      // -> what stands at the team's base and has the base's life
inline constexpr Field<u32> base_sign{316};       // -> what stands by the base and shows the team's colour too
inline constexpr Field<u32> event_at{320};        // when something last happened to it that its team should see, 0 never
inline constexpr Field<u32> team{324};            // -> the team it is of
}

// The pads as the level lists them
namespace level_pads {
inline constexpr Field<u32> count{0};
inline constexpr u32 ROWS = 4, ROW_BYTES = 8;
inline u32 pad(u32 pads, u32 number) { return pads + ROWS + number * ROW_BYTES; }
inline constexpr Field<s16> x{0};                 // of a row: the pad's first corner
inline constexpr Field<s16> z{2};
}

// The battle's special crate, the black one a mission sends. It is kept apart from the others, in a longer record.
namespace special_crate {
inline constexpr u32 SIZE = 252;
inline constexpr Field<u32> flags{184};           // TIMED: it goes away
inline constexpr u32 TIMED = 0x800;
inline constexpr Field<u32> steps_left{240};      // until it goes
inline constexpr Field<u32> team{244};            // -> the team it counts for, 0 none; the ball of a Bomb Ball battle has one
inline constexpr Field<u32> last_goal{248};       // -> the goal (sensor) it came into last, 0 none
}

// ------------------------------------------------------------------ a vehicle
// It starts as any thing does: unit::POSITION, unit::life, unit::in_hand.
namespace vehicle {
inline constexpr u32 MOST_SEATS = 9;              // how long the record is: vehicle_size()
inline constexpr Field<u32> routines{4};          // -> the table of the game's routines for its species
inline constexpr u32 POSITION = 8, ANGLES = 16;   // where its position begins, and the three angles it is turned by
inline constexpr u32 LAST_PLACE = 44, VELOCITY = 52;   // and where it was a step ago, and how far it goes in a step
inline constexpr Field<s16> tilt{60};             // of a turret: how far down it looks; thing::heading is where to
inline constexpr Fields<s16> turn{24, 9};         // its rotation, a 3 x 3 matrix, 4096 = 1
inline constexpr Field<u16> pace{68};             // how fast it goes, as a unit's
inline constexpr Field<u16> own_colour{70}, colour{72};   // as a unit's
inline constexpr Field<s16> list_place{74};       // its place in the list of vehicles
inline constexpr Field<u32> model{100};           // -> what is drawn for it (drawn_thing)
inline constexpr Field<u32> body_flags{80};       // as a unit's
inline constexpr u32 BODY = 104;                  // where its body begins: its shape for collisions
inline constexpr Field<s16> life{176};            // how much it has when unhurt
inline constexpr Field<u16> ammo{184};            // 100 in a new one; its weapons do not use it up
inline constexpr u32 SEAT_PLACES = 264;           // where the seats are in the world, a position for each
inline u32 seat_place(u32 vehicle, u32 seat) { return vehicle + SEAT_PLACES + 8 * seat; }
inline constexpr Field<u32> weapon_manned{188};   // -> the weapon someone sits at, 0 none
inline constexpr Field<s32> warmth{168};          // in 64ths of a degree
inline constexpr Field<u16> half_192{192};         // as a unit's, nothing is known to read it
inline constexpr Field<u32> effect_flags{200};    // these too are as a unit's
inline constexpr Field<u8> takes_nothing{204};
inline constexpr Field<u16> unseen_steps{206};
inline constexpr Fields<s16> body_turn{208, 9}, aim_tilt{228, 9};   // a vehicle leaves them straight
inline constexpr Field<u32> tunnel{248};          // -> the tunnel it is on its way through (tunnel)
inline constexpr Field<u32> facing_waves{256}, tilt_waves{260};     // a sine and a cosine each; a vehicle has none
inline constexpr Fields<s16> stands_at{336, 3};   // the place its model is turned around
inline constexpr Fields<s16> shaken{344, 3};      // how far from its place it is drawn: it shakes before it blows up
inline constexpr Field<u32> number{352};          // which row of the game's table of vehicles
inline constexpr u32 FLINGS_CRATES = 73;          // the number of the one that throws off a crate that comes down on it
inline constexpr Field<u32> species{356};         // how it moves; TWO_WHEELS: its driver sits on it in full view
inline constexpr u32 TRACKS = 1, FOUR_WHEELS = 2, TWO_WHEELS = 3, WALKER = 4, HOVERCRAFT = 5, PLANE = 6, SAUCER = 7, TURRET = 8;
inline constexpr u32 HELICOPTER = 9, HELICOPTER_TOO = 10, BOSS = 11;   // of the tenth sort there is none
inline constexpr Field<u32> off_map{360};         // not 0: beyond the edge of the map, on this side; its riders do nothing then
inline constexpr u32 BEYOND_LEAST_X = 1, BEYOND_MOST_X = 2, BEYOND_LEAST_Z = 3, BEYOND_MOST_Z = 4;
inline constexpr Field<s16> engine_effort{364};   // how hard its engine works, of 4096
inline constexpr Field<u16> turning_radius{366};  // of the circle it drives or flies when it turns as hard as it can, at this speed
inline constexpr Field<s16> wheels_out{368};      // of one that flies: how far its wheels are out, of 4096,
inline constexpr Field<u16> propeller_turned{370};   // where its propeller is on its round,
inline constexpr Field<s16> propeller_speed{372}; // and how far that turns in a step
inline constexpr Field<u32> engine_sound{376};    // the sound its engine makes, 0 none;
inline constexpr Field<u16> engine_pitch{384};    // and the pitch that sound began with
inline constexpr Field<u32> turning_sound{380};   // the sound its gun makes as it turns, 0 none
inline constexpr Field<u16> crates{386};          // how many crates it has picked up
inline constexpr Fields<u32> crate_at{388, 8};    // -> each of them, the nearest first
inline constexpr Field<u32> last_on_slope{412};   // when a wheel of it last stood where the ground is too steep, by the time of the battle
inline constexpr Field<u16> flags{422};           // TIMED: it does not last
inline constexpr u16 SHOOTS = 0x01;               // its gunner holds the button
inline constexpr u16 TIMED = 0x02, WRECKED = 0x04;
inline constexpr u16 RISES = 0x10;                // of a helicopter: it leaves the ground by itself
inline constexpr u16 STALLS = 0x20;               // of an aeroplane: it is too slow to fly
inline constexpr u16 STANDS = 0x40;               // a wheel of it at least is on the ground
inline constexpr Field<u32> type{424};            // -> its type (vehicle_type)
inline constexpr Field<u32> ramming{428};         // whether it runs into things on purpose: RAMS, RAMS_HARD, 0 no
inline constexpr u32 RAMS = 1, RAMS_HARD = 2;
inline constexpr Field<u32> riders{432};          // how many are in it
inline constexpr Field<u32> driver{436};          // -> units, 0 no one
inline constexpr Field<u32> gunner{440};
inline constexpr Fields<u32> seats{444, 9};
inline constexpr Fields<u16> seat_facing{480, 9}; // the angle who sits in each looks at, from the vehicle's own
inline constexpr Field<u16> weapon_facing{498};   // and that of its own weapons
inline constexpr Fields<s16> mount{502, 3};       // where in the world the weapon that turns on it is fixed
inline constexpr Field<u32> gunner_ready{512};    // 1: the computer's gunner has all but got the gun where it wants it
inline constexpr Field<u32> weapon{516};          // -> its own weapon, 0 none
inline constexpr Field<u32> second_weapon{520};
inline constexpr Field<u16> second_waits{524};     // steps the gunner has to go on shooting until the second weapon takes over
inline constexpr Field<u16> which_weapon{526};    // which of its two shoots next: 0 as second_waits says, 1 the first, 2 the second
inline constexpr Field<u16> time_left{532};
inline constexpr Field<u32> gun_returns{536};     // 1: no one aims its gun, which goes back to where it points at rest
inline constexpr Field<u32> last_centred{540};    // the step its gunner last pressed the button that does so, pressed twice
inline constexpr u32 NOT_CENTRED = 0x7FFFFFFF;
inline constexpr Field<u16> recoil_steps{544};    // how long its gun still shakes from its last shot,
inline constexpr Fields<s16> recoil{546, 3};      // how far that moves who sits at it,
inline constexpr Field<u16> recoil_size{554};     // as a length
inline constexpr Field<u16> kick{556};            // how hard its own shot pushes it back
inline constexpr Field<u32> grounded_steps{560};  // for how many steps it has had a wheel on the ground
inline constexpr Field<u32> unmanned{564};        // of a turret: 1 it has no seat, and shoots by itself
// How one that moves is turned: how far it leans forwards and to the side, and between them the angle it looks at
inline constexpr u32 LEANS = 564;                 // where those three begin
inline constexpr Field<s16> lean_forwards{564};
inline constexpr Field<u16> facing{566};
inline constexpr Field<s16> lean_aside{568};
// What acts on it for one step: what turns it around its side, upright and lengthwise axes, and what moves it
inline constexpr Fields<s16> turning_force{572, 3};
inline constexpr Fields<s16> force{580, 3};
inline constexpr Fields<s16> middle{596, 3};      // of its wheels, in the world: what it is turned around,
inline constexpr Fields<s16> from_middle{604, 3}; // and how far its place is from there, in its model
inline constexpr Fields<u32> spare_words{588, 2}; // cleared at its birth, nothing is known to read them
// Its wheels, or the points it stands or hovers on: each has a place and a velocity of its own, a position each in the
// world, and springs between them hold the vehicle together
inline constexpr u32 MOST_WHEELS = 6;
inline constexpr u32 WHEEL_PLACES = 612, WHEEL_SPEEDS = 660, WHEEL_LAST_PLACES = 708;   // the last: a step ago
inline u32 wheel_place(u32 vehicle, u32 wheel) { return vehicle + WHEEL_PLACES + 8 * wheel; }
inline u32 wheel_speed(u32 vehicle, u32 wheel) { return vehicle + WHEEL_SPEEDS + 8 * wheel; }     // in 64ths
inline u32 wheel_last_place(u32 vehicle, u32 wheel) { return vehicle + WHEEL_LAST_PLACES + 8 * wheel; }
inline constexpr Field<u32> word_776{776};       // cleared before every step; nothing is known to read it
inline constexpr Fields<s16> wheel_drive{780, 6}; // how hard its engine, or its brake, moves it along the way it points
inline constexpr Fields<u16> wheel_angle{792, 6}; // where it points, from where the vehicle looks
inline constexpr Fields<u16> wheel_flags{804, 6};
inline constexpr u16 ON_GROUND = 1, ON_STEEP = 2, SLIDES = 4;
inline constexpr Field<u16> moves{816};           // 0: it has fallen asleep where it stands, and nothing acts on it
inline constexpr u16 JUST_WOKEN = 2;              // it is new or something pushed it: it does not fall asleep in this step
inline constexpr Field<u16> wheels_down{818};     // how many are on the ground
inline constexpr Field<u16> wheels{820};
inline constexpr Field<u16> share_of_wheel{822};  // 4096 divided by how many it has
inline constexpr Fields<s16> wheel_gap{824, 36};  // how far each is from each other at rest: six for each of them
inline constexpr Field<s16> driving_speed{896};   // how fast it goes, backwards below 0
inline constexpr Field<u32> controls{900};        // what its driver asks for: a bit each
inline constexpr u32 GO = 0x01, GO_BACK = 0x02, PAD_AHEAD = 0x04, PAD_BACK = 0x08, PAD_LEFT = 0x10, PAD_RIGHT = 0x20;
inline constexpr u32 HAND_BRAKE = 0x40, TAKE_OFF = 0x80;
// How well its wheels hold when it moves aside, of 4096, and how fast it does so when they begin and end to slide
inline constexpr Field<s16> grip{904}, grip_sliding{906}, slides_from{908}, slides_until{910};
inline constexpr Field<u16> still_steps{912};     // for how many steps it has not moved, 3 at most
inline constexpr Field<s16> lowest{914};          // the height of its lower side a step ago
inline constexpr Field<s16> tipping_force{916};   // what lifts or lowers its front for one step, however it leans aside
inline constexpr u32 LEG_FRAMES = 924;            // of a walker: how each part of its legs is turned and where it is, 32 bytes each
inline u32 leg_frame(u32 vehicle, u32 part) { return vehicle + LEG_FRAMES + 32 * part; }
inline constexpr u32 LEG_PLACES = 1412;           // and three places on them in the world, a position each
inline constexpr Field<u16> front_turned{1048};   // of one with four wheels: how far its front is turned from where it looks
inline constexpr Field<u32> trip{1828};           // of the ship of some missions, whose record is longer: 0 it is not under way
inline constexpr u32 TRIP_OVER = 2;               // it has arrived; whoever sent it there clears it
}
// what only a turret has besides
namespace turret {
inline constexpr Field<s16> team{568};            // the number of the team it fights for, below 0 none: then it shoots at everyone
inline constexpr Field<u16> waits{570};           // steps until it chooses its target again
inline constexpr Field<u32> target{572};          // -> whom it shoots at by itself, 0 no one
}
// what only one on tracks has besides
namespace tracked {
inline constexpr Fields<s16> at{920, 2};          // where the left and the right one are on their round,
inline constexpr Fields<s16> speed{924, 2};       // and how fast each goes, in 64ths
}
// what only one that hovers has besides
namespace hovering {
inline constexpr Field<s16> turns_by{920};        // how fast it turns, below 0 to the left
}
namespace flying {
inline constexpr Field<s16> rolls_by{1052};       // how fast it leans over to the side, and forwards: in 64ths of the angle
inline constexpr Field<s16> pitches_by{1054};
}
// Of a walker, which hovers for its driver: what its legs do
namespace walker {
enum Part : u32 { LEGS = 0, KICKING_LEG = 1 };    // each does a move of its own; the second only shows when it kicks
enum Move : u32 { STANDS = 0, CROUCHES = 1, GETS_UP = 2, SETS_OFF = 3, WALKS = 4, KICK = 6, OTHER_KICK = 7, KICK_3 = 9, KICK_4 = 10 };
inline constexpr Fields<u32> moves{1308, 2};      // which move each is in (Move)
inline constexpr u32 LAST_POSES = 1316, MOST_LAST_POSES = 3;   // how its first part was turned in the last steps (bone)
inline u32 last_pose(u32 vehicle, u32 steps_ago) { return vehicle + LAST_POSES + bone::SIZE * steps_ago; }
inline constexpr u32 FOOT = 1436;                 // where a second body begins: the foot that kicks
inline constexpr Field<u32> has_hit{1500};        // 1: this kick has hit something
inline constexpr Field<s16> getting_up{1504};     // for how many steps it has been getting up, -1 it crouches, 0 it is up
inline constexpr Field<u32> kicks{1508};          // 1: a kick has begun
inline constexpr Field<u32> foot_is_out{1512};    // 1: it is where the foot hits
inline constexpr Field<u16> driven_steps{1516};   // for how many steps it has had a driver, 15 at most
inline constexpr Field<u16> faced_at_brake{1518}; // where it looked when its driver last held the hand brake
inline constexpr Fields<u16> frame{1520, 2};      // of the move of each part,
inline constexpr Fields<u32> goes_on{1524, 2};    // whether the move begins again at its end,
inline constexpr Fields<u32> forwards{1532, 2};   // and whether its frames are taken forwards
}
// What only the story's boss, vehicle 81, has besides (vehicles_boss.cpp). It hovers for its driver, and has the legs of a
// walker: those of its fields that walker:: has too are the same thing. From 1540 on the record is longer for its mission
namespace boss {
inline constexpr Field<s16> crew_waits{924};      // steps until it calls its crew, below 0 it draws them in
inline constexpr Field<s16> flung_steps{926};     // for how many steps the crew it threw out flies on
inline constexpr Field<u32> draws_since{928};     // the clock, in milliseconds, when it began to draw them in
inline constexpr Field<u32> has_crew{932};        // 1 while units sit in it
inline constexpr Field<u32> is_mended{936};       // 1 while it stands where it gets its life back
inline constexpr Field<u32> can_be_mended{940};   // 0: there is no such place any more, and it can be ended
inline constexpr Field<u32> goes_for_prey{944};   // 1 from when it leaps at a unit until its next leap
inline constexpr Field<u16> driven_steps{964}, faced_at_brake{966};
inline constexpr Fields<u16> frame{968, 2};
inline constexpr Fields<u32> goes_on{972, 2}, forwards{980, 2};
inline constexpr u32 LEG_FRAMES = 988;            // as vehicle::LEG_FRAMES
inline constexpr Fields<u32> moves{1788, 2};
inline constexpr Fields<s16> leaps_from{1796, 3}, leaps_to{1804, 3};
inline constexpr Field<s16> leap_done{1812};      // how much of its leap, of 1024,
inline constexpr Field<s16> leap_step{1814};      // and how much of that in a step
inline constexpr Field<u32> life_store{1816};     // what it got where it is mended, less than a point of life
inline constexpr Field<u32> caught{1820};         // -> the unit it has caught, 0 none
inline constexpr Field<u32> prey{1824};           // -> the unit it leaps at, 0 none
inline constexpr Field<u32> leaping{1828};        // 0 on the ground, 1 in a leap, 2 it has just landed
}


// ------------------------------------------------------------------ an area of the ground
// A part of the map with a meaning: a team's home, a place only some may enter.
namespace area {
inline constexpr Field<u32> kind{84};
inline constexpr u32 TEAM_HOME = 6;               // a kind
inline constexpr Field<s16> team{154};            // the number of the team it belongs to, below 0 none
}

// ------------------------------------------------------------------ a route
// A closed line of places on the ground: the outline of a thing that stands in the way, or the round of a unit the
// level placed (ai_route.cpp). Only a round has a kind.
namespace route {
inline constexpr u32 OUTLINE_SIZE = 16, ROUND_SIZE = 20;
inline constexpr Field<u16> count{0};
inline constexpr Field<u32> points{4};            // -> its points (route_point)
inline constexpr Field<u8> at{8};                 // the point someone who joined it went to,
inline constexpr Field<u8> goal_at{9};            // and the one that takes it off again
inline constexpr Field<s16> direction{10};        // 1 or -1: which way round is the shorter, as last asked
inline constexpr Field<u32> routines{12};         // -> the table of its routines
enum Routine : u32 { STEP_ROUND = 1, SHORTER_WAY = 2, FOLLOW = 3 };
inline constexpr Field<u32> kind{16};
inline constexpr u32 LOOP = 0, TO_AND_FRO = 1, AT_RANDOM = 2;
}
namespace route_point {
inline constexpr u32 SIZE = 12;
inline constexpr Field<u16> x{0};
inline constexpr Field<u16> z{2};
inline constexpr Field<s16> out_x{4};             // the way outwards, as far as anyone keeps from the line
inline constexpr Field<s16> out_z{6};
inline constexpr Field<u32> length{8};            // of the line to the next point
}

// ------------------------------------------------------------------ a piece of high land
// Land with an edge that stops what flies or falls. The level draws the edge as lines between corners; each sector of the
// map has a list of those in it (sector::LINES).
namespace land {
inline constexpr u32 SIZE = 20, CORNER_SIZE = 8;
inline constexpr Field<u32> corners{0};           // -> its corners, a position each
inline constexpr Field<u32> outward{4};           // -> for each corner the way out of the line that begins there, a position each
inline constexpr Field<u16> corner_count{8};
inline constexpr Field<u16> half_10{10};
inline constexpr Field<u16> sector_count{12};     // how many sectors have lines of it
inline constexpr Field<u32> outline{16};          // -> the route round it
}
// In the level's file: this, the corners, the ways out, then for each sector a link's worth of room and its land_lines
namespace land_in_file {
inline constexpr Field<u16> corner_count{0};
inline constexpr Field<u8> sector_count{2};
inline constexpr Field<u8> outline{3};            // the number of its outline
inline constexpr u32 CORNERS = 4;
}
// The lines of one piece of land in one sector
namespace land_lines {
inline constexpr Field<u8> sector{0};             // in the file: the number of the sector
inline constexpr Field<u8> land{0};               // once it is read: the number of the piece of land, in the same place
inline constexpr Field<u16> count{2};
inline constexpr u32 LINES = 4, LINE_SIZE = 4;    // where the lines begin; of a line:
inline constexpr Field<u8> from{0}, to{1};        // the numbers of its two corners
}
// Where something that moves in a straight line comes to an edge of the land
namespace land_crossing {
inline constexpr s32 ALL = 512;                   // shares are of this
inline constexpr Field<u32> land{0};
inline constexpr Field<u32> line{4}, far_line{8}; // -> the nearest line it crosses, and the furthest of the others
inline constexpr Field<u16> way{12}, far_way{14}; // the share of its way up to there
inline constexpr Field<u16> along{16}, far_along{18};   // the share of the line up to there
}

// ------------------------------------------------------------------ a tunnel
// A box of ground, both ends on the map's half squares. A unit that comes in by its mouth comes out of another's.
namespace tunnel {                             // Many are not under the ground: whatever takes who steps in to its other end
inline constexpr u32 SIZE = 28, FROM_FILE = 12;   // so many bytes are as the file has them
inline constexpr Field<u16> other_end{0};         // the number of the tunnel it leads to
inline constexpr Field<u8> kind{2};               // how one goes through it (bodies.h, TunnelKind)
inline constexpr Field<u8> open{3};               // 0: it is as if it were not there
inline constexpr Field<s16> left{4}, top{6}, right{8}, bottom{10};   // the first and the last half squares it covers
inline constexpr Field<u32> mouth{12};            // on which side its mouth is, as an angle:
inline constexpr u32 SOUTH = 0, EAST = 0x400, NORTH = 0x800, WEST = 0xC00;
inline constexpr Field<u32> word_16{16}, word_20{20};
inline constexpr Field<u16> half_24{24};
}

// ------------------------------------------------------------------ the ground (ground.h)
// A net of squares 512 wide, row by row, with a height at each corner of them.
namespace ground_corner_point {
inline constexpr u32 SIZE = 8;                    // a row has one more of them than squares
inline constexpr Field<s16> height{0};            // down is more
inline constexpr Field<u16> flags{2};
inline constexpr u32 KEEPS_COLOUR = 1, KEEPS_HEIGHT = 2;   // whatever explodes there
inline constexpr Fields<u8> colour{4, 3};         // what it is lit with: red, green and blue
}
namespace ground_square {
inline constexpr u32 SIZE = 16, CORNERS = 4;
inline constexpr Field<u16> palette{2}, page{6};  // of its picture
inline constexpr Fields<u16> picture_at{0, 4, 4}; // and where in it each of its corners is, the two far along z first
inline constexpr Field<u16> shape{10};
inline constexpr u32 FOLDED = 1;                  // it is two triangles, along the line from its first corner to its last,
inline constexpr u32 OTHER_FOLD = 2;              // or with this too from the corner far along x to the one far along z
inline constexpr u32 FOLD = FOLDED | OTHER_FOLD;
inline constexpr u32 MOVES = 8;                   // its picture does (moving_square)
inline constexpr u32 ANGLE_BITS = 6;              // which way each triangle leans, of 64, from these bits on:
inline constexpr u32 ANGLE_SHIFT[2] = {4, 10};
inline constexpr Fields<u8> upright{14, 2};       // how much of the direction square to each triangle is upwards, of 256
}
// A square whose picture moves: it shows its frames, a ground_square each of which only the picture counts, one after the other
namespace moving_square {
inline constexpr u32 SIZE = 16;
inline constexpr Field<u16> square{0};            // its number, row by row
inline constexpr Field<u16> step{2};              // what is added to `now` for the next frame: a FRAME, or less and some steps to wait
inline constexpr Field<u16> wait{4};              // the same once more when it has shown them all
inline constexpr Field<u16> mode{6};
inline constexpr u32 WAITS_BY_CHANCE = 1;         // up to so long
inline constexpr u32 TURNS_ROUND = 2;             // it shows them back again, and waits only then
inline constexpr u32 GOES_ON = 4;                 // without this it stops after the first time
inline constexpr Field<u16> frames{8};
inline constexpr Field<u16> now{10};              // the steps until its next frame, with how many are left and which way it goes:
inline constexpr u32 STEPS = 0xFF, FRAME = 0x100, FRAMES = 0x3F00, BACKWARDS = 0x4000;
inline constexpr Field<u32> first_frame{12};
}
// An animation of the ground, which a rule of a level starts: its moving squares go to another picture, and back the next time
namespace ground_animation {
inline constexpr u32 SIZE = 208;
inline constexpr Field<u16> place{0};             // its own, in the list of them
inline constexpr Field<u16> is_back{2};           // 1: it has gone there, and goes back the next time
inline constexpr u32 SQUARES = 4, SQUARE_BYTES = 12, MOST_SQUARES = 16;
inline constexpr Fields<u32> square{4, MOST_SQUARES, SQUARE_BYTES};          // the number of each of its squares, row by row,
inline constexpr Fields<u32> first_picture{8, MOST_SQUARES, SQUARE_BYTES};   // the frame that is its picture 0,
inline constexpr Fields<u32> moving{12, MOST_SQUARES, SQUARE_BYTES};         // and -> its moving_square
inline constexpr Field<u32> square_count{196};
inline constexpr u32 THERE = 200, BACK = 204;     // from which picture to which, on the way there and back
inline constexpr Fields<s16> pictures{200, 4};
}
// The same in the level's file
namespace ground_animation_row {
inline constexpr Field<u32> left{0}, near{4};     // its first column and row of the map, counted from the other end of z,
inline constexpr Field<u32> wide{8}, deep{12};    // and how many squares it is
inline constexpr Fields<u32> pictures{16, 4};
}

// ------------------------------------------------------------------ where the ground ends
// High ground ends along the lines from each corner of a ground_shape to the next. A ground_line is a row of such corners: the
// part of a shape that is in one sector of the map.
namespace ground_shape {
inline constexpr u32 SIZE = 20;
inline constexpr Field<u32> points{0};            // -> where its corners are, a position each
inline constexpr Field<u32> outwards{4};          // -> for the line from each corner the way off the high ground, 4096 long
inline constexpr Field<u32> route{16};            // -> the way round it (route)
}
namespace ground_line {
inline constexpr Field<u8> shape{0};              // which of the level's
inline constexpr Field<u16> count{2};
inline constexpr u32 CORNERS = 4;                 // where its corners begin (ground_corner)
}
// Where a way crosses such lines: where it goes off the high ground first, and where it comes to the last of them
namespace ground_end {
inline constexpr u32 SIZE = 24;
inline constexpr Field<u32> shape{0};             // -> the shape it is of, 0 none
inline constexpr Field<u32> from{4};              // -> the corner to join it at (ground_corner)
inline constexpr Field<u32> to{8};                // -> the corner to leave it at
inline constexpr Field<u16> from_share{12};       // how much of the way lies before that, 512 is all of it
inline constexpr Field<u16> to_share{14};
inline constexpr Field<u16> from_side{16};        // and how much of the line from that corner to the next, 512 is all: below 256
                                                  // the corner's first number counts, else its second
inline constexpr Field<u16> to_side{18};
inline constexpr Field<u8> point{20};             // the point of the route the one who follows it goes to
inline constexpr Field<u8> goal_point{21};
inline constexpr Field<s8> direction{22};         // 1 or -1 round the route, 0 not known yet
inline constexpr Field<u32> followed{20};         // these three at once: 0, nobody follows it yet
}
namespace ground_corner {
inline constexpr u32 SIZE = 4;
inline constexpr Field<u8> point{0};              // which of the shape's points it is,
inline constexpr Field<u8> next_point{1};         // and the one at the other end of the line
inline constexpr Field<u8> first_number{2};       // which point of the route it is, on its one side
inline constexpr Field<u8> second_number{3};      // and on its other
}

// ------------------------------------------------------------------ a mind
// How the computer decides for a unit (ai.h). Every unit has one, a player's too. "What it is after" is what its orders
// look for and use; the game clears such a link by itself when the thing is gone. Times are the battle's clock.
namespace mind {
inline constexpr Field<u32> link{0};              // its place in the game's list of who watches what, NOT_LINKED
inline constexpr u32 NOT_LINKED = ~0u;
inline constexpr Field<u32> routines{4};
inline constexpr Field<u32> unit{8};              // -> whose mind it is
inline constexpr Field<u32> hurt_at{12};          // when it was last hurt, 0 never
inline constexpr Field<u32> pain{16};             // how much, of late
inline constexpr Field<u32> pad_square{20};       // the square of its team's pad it is to go to, ~0 none,
inline constexpr Field<u32> pad_place{24};        // and the one its crate is to go on from there, as pad::places
inline constexpr Field<u32> time_28{28};          // when it last carried out orders 6, 7 and 8, 0 never
inline constexpr Field<u32> dances_until{28};     // the same place while its unit greets: the step up to which it dances at least
inline constexpr Field<u32> time_32{32};
inline constexpr Field<u32> time_36{36};
inline constexpr Field<u32> attitude_given{40};   // the attitude it was given from outside, 0 none: a power-up gives ON_THE_ATTACK
inline constexpr u32 ON_THE_ATTACK = 3;
inline constexpr Field<u32> stuck{44};            // for how long it has been pushing against something
inline constexpr u32 PATH = 48, PATH_PLACES = 16; // the places to walk through, the next one last
inline constexpr Field<s32> path_top{176};        // which of them is the next one, -1 no path
inline constexpr Field<u32> word_180{180};
inline constexpr Field<u32> area{184};            // -> the area it has in mind
inline constexpr Field<u32> zone{188};             // -> the drop zone it is on its way to
inline constexpr Field<u32> firing{192};          // how its unit fires at its enemy: one of these, and flags
inline constexpr u32 DOES_NOT_FIRE = 0, STANDS = 1;
inline constexpr u32 STRAFES = 2;                 // to and fro in front of it, TO_LOW_X or TO_HIGH_X
inline constexpr u32 JUMPS = 4;                   // and fires once from above, FIRED_IN_THIS_JUMP
inline constexpr u32 STEERS = 8;                  // one shot at a time, which it steers
inline constexpr u32 CARRIES = 16;                // it has its hands full, and only jumps
inline constexpr u32 TO_LOW_X = 0x10000, TO_HIGH_X = 0x20000, FIRED_IN_THIS_JUMP = 0x40000;
inline constexpr Field<u16> strafe_left{196};     // thoughts before it turns back
inline constexpr Field<u16> strafe_full{198};     // and how many each time
inline constexpr Field<u32> friend_unit{200};     // -> whom it goes with
inline constexpr Field<u32> crate{204};           // -> the crate it is after
inline constexpr Field<u32> enemy{208};           // -> what it fights
inline constexpr Field<u32> root_goal{212};       // -> the goal all its others hang from
inline constexpr Field<u32> word_216{216};
inline constexpr Field<u32> item{220};            // -> the thing on the ground it is after
inline constexpr Field<u32> attacker{224};        // -> who hurt it last
inline constexpr Field<u32> vehicle{228};         // -> the vehicle it is after
inline constexpr Field<u32> other_crate{232};     // -> what it may walk into: a second crate, or whatever it is going to
inline constexpr u32 POINT = 236;                 // the place it has in mind
inline constexpr Field<u32> thing_244{244};
inline constexpr Field<u32> thing_248{248};
inline constexpr Field<u32> word_252{252};
inline constexpr Field<u32> word_256{256};
inline constexpr Field<u16> last_order{260};      // the order it finished last
inline constexpr Field<u16> type{262};            // which table of states it goes by
inline constexpr Field<u32> state_row{264};       // -> the state it is in, a mind_state
inline constexpr Field<u16> state{268};
inline constexpr Field<u16> order{270};           // the order it carries out, 0 none
inline constexpr Field<s32> vote{272};            // the points that order is held with
inline constexpr Field<u32> word_276{276};
inline constexpr Field<u32> goal{280};            // -> the goal made from it
}

namespace mind_state { // a state: the ways out of it
inline constexpr u32 SIZE = 16;
inline constexpr Field<u16> number{0};
inline constexpr Field<u16> ways{2};
inline constexpr Field<u32> orders{4};            // -> u16 for each way
inline constexpr Field<u32> senses{8};
inline constexpr Field<u32> next_states{12};
}

// ------------------------------------------------------------------ the AI's tables as the disc has them
// Four files, all of 32-bit numbers: how many rows, how much their lists hold together, then all the lists one after the
// other, then the rows. ai_tables.cpp makes the battle's records from them.
namespace attitude_file { // the states of one type of mind
inline constexpr Field<u32> states{0};
inline constexpr Field<u32> ways{4};              // of all its states together
inline constexpr u32 LISTS = 8;                   // where the ways begin; the states come after them
namespace way {
inline constexpr u32 SIZE = 12;
inline constexpr Field<u32> sense{0};
inline constexpr Field<u32> order{4};
inline constexpr Field<u32> next_state{8};
}
namespace state {
inline constexpr u32 SIZE = 8;
inline constexpr Field<u32> number{0};
inline constexpr Field<u32> ways{4};
}
}
namespace percept_file { // the senses, and those that take the place of four of them
inline constexpr Field<u32> senses{0};
inline constexpr Field<u32> points{4};            // of the lines of all its senses together
inline constexpr Field<u32> parts{8};             // and the senses that others put together
inline constexpr u32 LISTS = 12;
namespace point { // a place a line goes through
inline constexpr u32 SIZE = 8;
inline constexpr Field<u32> answer{0};
inline constexpr Field<u32> points{4};
}
namespace part {
inline constexpr u32 SIZE = 4;
inline constexpr Field<u32> sense{0};
}
namespace row {
inline constexpr u32 SIZE = 12;
inline constexpr Field<u32> question{4};          // the number of what it asks, FIRST_OF_PARTS or more: it puts others together
inline constexpr u32 FIRST_OF_PARTS = 1000;
inline constexpr Field<u32> count{8};             // of its points, or of its parts
}
}
namespace action_file { // the orders
inline constexpr Field<u32> orders{0};
inline constexpr Field<u32> parts{4};             // of all its orders together
inline constexpr u32 LISTS = 8;
namespace part {
inline constexpr u32 SIZE = 4;
inline constexpr Field<u32> order{0};
}
namespace row {
inline constexpr u32 SIZE = 24;
inline constexpr Field<u32> number{0};
inline constexpr Field<u32> sort{4};
inline constexpr Field<u32> part_count{8};
inline constexpr Field<u32> time{12};
inline constexpr Field<u32> weight{20};
}
}

// ------------------------------------------------------------------ a sense
// A question a mind asks about the world, made from a row of the disc's PERCEPT table (ai_senses.cpp).
namespace sense {
inline constexpr u32 SIZE = 28;
inline constexpr Field<s16> adjust{0};            // what the game adds to the row's address before it asks: always 0
inline constexpr Field<u32> routine{4};           // the game's routine that asks the question
inline constexpr Field<u16> point_count{8};       // the places its line goes through
inline constexpr Field<u16> part_count{10};       // the senses it puts together
inline constexpr Field<u32> answers{12};          // -> u32 for each place of the line: the answer...
inline constexpr Field<u32> points{16};           // ... and what it is worth
inline constexpr Field<u32> parts{20};            // -> u32 for each part: the number of a sense
inline constexpr Field<u32> most{24};             // the most points it can give, NOT_KNOWN until they are worked out
inline constexpr u32 NOT_KNOWN = ~0u;
}

// ------------------------------------------------------------------ a goal
// An order being carried out. A goal may make goals of its own: they form a tree below the mind's root goal.
namespace goal {
inline constexpr u32 SIZE = 48;                   // what the game sets aside for one, of any sort
inline constexpr Field<u32> older{0};             // -> the goals beside it, 0 none
inline constexpr Field<u32> newer{4};
inline constexpr Field<u32> child{8};             // -> the newest of the goals it has made, the one to carry out first
inline constexpr Field<u32> parent{12};           // -> the goal that made it; only the newest of its children has it
inline constexpr u32 LET_GO = ~0u;                // in the four of them: this goal is no more
inline constexpr Field<u32> routines{16};
inline constexpr Field<u16> order{20};            // the order it was made from
inline constexpr Field<u16> place{22};            // its place in the memory for goals
inline constexpr Field<u32> order_row{24};        // -> that order's row in the table
inline constexpr Field<u32> flags{28};
inline constexpr u32 TO_START = 1;                // nothing was done for it yet
inline constexpr u32 DONE = 2;
inline constexpr u32 ACTS = 4;                    // it does something by itself, instead of making smaller goals
inline constexpr Field<s16> time{32};             // how many more times it may try; below 0 it is over
inline constexpr Field<u32> mind{36};             // -> whose goal it is
inline constexpr u32 ROUTINES = 16;               // its table of the game's routines, and their numbers there
enum Routine : u32 {
    DESTROY = 1,
    ACT = 2,                                      // does a bit of it; 0: it can't be done
    BEGIN_TO_ACT = 3,                             // what it does before the first bit
    IS_DONE = 4, IS_POSSIBLE = 5, IS_STUCK = 6,
    GET_FREE = 7,                                 // tries to, when it is stuck; 0: it gives up
    START = 8, STEP = 9,                          // what the mind calls: ai_goals.cpp
    FINISH = 10                                   // the goal is over: done or not
};
}

namespace order_row { // an order: a row of the disc's ACTION table
inline constexpr u32 SIZE = 20;
inline constexpr Field<u16> number{0};            // the order's own number
inline constexpr Field<u16> sort{2};              // the sort of goal that carries it out (ai_goal_make.cpp)
inline constexpr Field<u16> part_count{4};        // the smaller orders it is made of, 0: its goal acts
inline constexpr Field<u32> time{8};              // how long it may take, in thousandths of a second
inline constexpr Field<u32> parts{12};            // -> u16 for each, in the order to carry them out
inline constexpr Field<u32> weight{16};
inline constexpr u32 NOT_INTERRUPTED = 2000;      // a weight: no vote takes a mind away from such an order
}

// ------------------------------------------------------------------ a type of vehicle
// What all the vehicles of one kind in a battle have in common: made from a row of VEHICLES.BIN and from the model.
namespace vehicle_type {
inline constexpr u32 SIZE = 408;
inline u32 wheel_at(u32 type, u32 wheel) { return type + 8 * wheel; }   // where its wheels are in its model, a position for each
inline constexpr Field<u16> half_120{120};         // cleared with each model; nothing is known to read it
inline constexpr Field<u16> wheels{122};
inline u16 wheel_marks(u32 type, u32 wheel) { return mem_read16(wheel_at(type, wheel) + 6); }   // where each of them is:
inline constexpr u16 ON_ONE_SIDE = 0x1, ON_OTHER_SIDE = 0x2, IN_FRONT = 0x4, AT_BACK = 0x8;
inline constexpr Field<u16> seats{124};
inline constexpr Field<u32> weapon_turns{128};    // not 0: its weapon turns on its mount
inline constexpr Field<u32> second_weapon_turns{132};
inline constexpr Field<s16> gunner_seat{136};
inline constexpr Field<s16> turn_radius{138};     // of one with wheels: goes to vehicle::turning_radius
inline constexpr Fields<s16> box{140, 3};         // its shape for collisions: how wide, high and long
inline constexpr Field<s16> length{144};
inline constexpr u32 BOX_MIDDLE = 156;            // where the way to the middle of that shape begins, from its place
inline constexpr Fields<s16> box_middle{BOX_MIDDLE, 3};
inline constexpr u32 SEATS_AT = 48;               // where the seats are in its model, a position for each
inline u32 seat_at(u32 type, u32 seat) { return type + SEATS_AT + 8 * seat; }
inline constexpr Fields<s16> track_parts{180, 2};  // the parts of its model that are its tracks, -1 none
inline constexpr Fields<s16> wheel_parts{184, 4};  // and its wheels
inline constexpr Field<s16> handles_part{194};     // and what who drives it holds; set only if its model has one
inline constexpr Fields<u16> track_pictures{196, 2};  // where the pictures of its tracks begin in its model (mesh_part::picture_begins)
inline constexpr Field<s16> gun_part{192};        // the part of its model that turns with who sits at the gun, -1 none does
// Where who sits in a seat looks at rest, and where they cannot look: from one angle round to another. They are angles
// from the vehicle's own; two alike leave the whole round free
struct SeatLook { s16 closed_from, closed_to, rest; };
inline constexpr u32 SEAT_LOOKS = 9;
inline u32 seat_look_at(u32 type, u32 seat) { return type + 200 + 6 * seat; }
inline SeatLook seat_look(u32 type, u32 seat) {
    const u32 at = seat_look_at(type, seat);
    return {(s16)mem_read16(at), (s16)mem_read16(at + 2), (s16)mem_read16(at + 4)};
}
inline constexpr Fields<s16> gun_box{148, 3};      // the shape of its gun; nothing is known to read it, nor where its middle is
inline constexpr Fields<s16> gun_middle{164, 3};
inline constexpr Field<s16> half_172{172};        // 500, the length that `turn_radius` is worked out for
inline constexpr Field<s16> half_176{176};        // 6000 of one that floats, 3000 of the others; nothing is known to read it
inline constexpr Field<s16> run_up{178};          // of a plane, from its speed and acceleration; nothing is known to read it either
inline constexpr Field<u16> turn_step{254};       // how far a player turns the gun in a step
inline constexpr u32 GUN_AT = 258;                // where in its model the gun is fixed, a position
inline constexpr Field<s16> engine_sound{256};    // -1 none
inline constexpr Fields<s16> propeller{282, 3};   // where in its model its propeller turns,
inline constexpr Field<s16> propeller_lies{288};  // and whether it lies flat, a helicopter's
inline constexpr Field<u32> species{296};         // what sort of vehicle it is, 1 to 12: vehicle::TURRET is one
inline constexpr u32 BOMBER = 74;                 // the number of the plane that flies low and drops black crates
inline constexpr Field<u32> number{300};          // the disc's number; a new vehicle's: that of the one it is like (vehicle_set.cpp)
inline constexpr Field<u32> sneaks{304};          // not 0: it can make itself invisible
inline constexpr Field<u32> toy{308};             // -> the toy that gives it
inline constexpr Field<s16> speed{312};           // a step
inline constexpr Field<s16> reverse_speed{314};
inline constexpr Field<s16> reverse_acceleration{316}, acceleration{318};
inline constexpr Field<s16> steering{320};        // how far its front wheels, or its tracks, turn it in a step
inline constexpr Field<s16> braking{322};
inline constexpr Field<s16> steering_back{324};   // how fast its front wheels go straight again,
inline constexpr Field<s16> most_steering{328};   // and how far from there they turn at most
inline constexpr Field<s16> slowing{334};         // how much slower it gets when its driver asks for nothing
inline constexpr Field<s16> drag{336};            // of one that flies: how much of its speed the air takes, of 4096
inline constexpr Field<s16> roll{340}, roll_sharply{342};   // the angle it leans aside at to turn, and with the hand brake,
inline constexpr Field<s16> turns_by_roll{344};   // how much it turns for that, in 64ths
inline constexpr Field<s16> pitch{346};           // and the angle it leans forwards or back at
inline constexpr Field<s16> highest{348};         // it climbs no higher
inline constexpr Field<s16> climb{350};           // how hard a helicopter climbs, in 64ths of gravity
// how fast it leans over at most and how much that changes in a step: aside, back from there, forwards and back from there
inline constexpr Field<s16> most_rolling{352}, rolling{354}, most_rolling_back{356}, rolling_back{358};
inline constexpr Field<s16> most_pitching{360}, pitching{362}, most_pitching_back{364}, pitching_back{366};
inline constexpr Field<s16> track_turning{338};   // how much of its acceleration its tracks turn it with, of 64
inline constexpr Field<s16> hover_most_turn{368}, hover_turning{370}, hover_turning_back{372};   // as the steering of wheels
inline constexpr Field<s16> base_turn_step{320};  // of a turret: the angle it turns by in a step, that of its weapon
inline constexpr Field<u16> life{330};
inline constexpr Field<s16> weapon{374};          // the number of the weapon it comes with; another in it is its second
inline constexpr Field<s16> second_weapon{376};   // and of that second one; NO_WEAPON: it has none
inline constexpr s16 NO_WEAPON = -1;
inline constexpr Field<s16> third_weapon{378};    // one more that the battle gets ready for it, -1 none
inline constexpr Field<u16> half_326{326}, half_332{332}, half_380{380};   // as its row says, and nothing is known to read them
inline constexpr Field<u32> model{384};           // -> its model; before it is ready WANTED: it has been read, or 0
inline constexpr u32 WANTED = 1;
inline constexpr Field<u16> ram_force{388};       // how hard it hits what it runs into: the life a unit loses
inline constexpr Field<u16> blast_radius{390};    // how far the blast reaches when it blows up; that hits as hard as it rams
inline constexpr Field<u16> most_crates{392};     // how many crates it can carry, 0 none
inline constexpr Field<u16> friction{394};        // how much of its speed is left after a step on the ground, of 4096
inline constexpr Field<u16> burns_from{396};      // so many degrees set it on fire
inline constexpr Fields<s16> engine_pitch{398, 2}, engine_loudness{402, 2};   // of its sound: standing, and at its fastest
}
// A row of the disc's VEHICLES.BIN: 44 numbers of 32 bits. What has the name of a field of the type above goes there
namespace vehicle_row {
inline constexpr u32 SIZE = 176;
inline constexpr Field<u32> species{0}, weapon{4}, second_weapon{8}, third_weapon{12};
inline constexpr Field<u32> speed{16}, reverse_speed{20}, reverse_acceleration{24}, acceleration{28};   // 64ths of a step
inline constexpr Field<u32> slowing{72}, hover_turning{80};
inline constexpr Field<u32> braking{36};           // the same, below 0
inline constexpr Field<u32> steering{32}, steering_back{40}, half_326{44}, hover_most_turn{84};         // 4096ths
inline constexpr Field<u32> most_rolling{116}, most_pitching{120}, most_rolling_back{124}, most_pitching_back{128};
inline constexpr Field<u32> most_steering{52}, life{56}, half_332{64}, climb{88}, drag{92}, roll{96}, pitch{100}, turns_by_roll{104};
inline constexpr Field<u32> roll_sharply{108};     // how many times `roll`, of 4096
inline constexpr Field<u32> highest{112}, rolling{132}, rolling_back{136}, pitching{140}, pitching_back{144}, sneaks{148}, friction{152};
inline constexpr Field<u32> half_380{156}, ram_force{160}, blast_radius{164}, most_crates{168}, burns_from{172};
}

// ------------------------------------------------------------------ a shot
// What a weapon sends out, from when it is fired until it hits: a bullet, a rocket, a grenade, the puddle it leaves.
// A direction or a share of something is a whole number, 4096 standing for one; y grows downward.
namespace shot {
inline constexpr u32 SIZE = 236;                  // how many there may be: shots_most() (places_routines.h)
inline constexpr Field<u32> thing{0};             // its number among all the things of the battle, UNKNOWN for one the battle does not know of
inline constexpr u32 UNKNOWN = 0xFFFFFFFFu;
inline constexpr Field<u32> routines{4};          // -> the table of the game's routines for its kind: a shot, a blow, a blast
inline constexpr Fields<s16> place{8, 3};         // x, y, z
inline constexpr Fields<u32> angles{16, 2};       // the angles anything in a battle is turned by, 16 bits each; a shot starts with none
inline constexpr Fields<s16> turned{24, 9};       // how its model is turned, a 3 x 3 matrix, 4096 = 1: its columns point across, up and ahead
inline constexpr Fields<s16> last_place{44, 3};   // where it was a step ago
inline constexpr Fields<s16> velocity{52, 3};     // how far it goes in a step
inline constexpr Fields<s16> heading{60, 3};      // the direction it goes in
inline constexpr Field<s16> speed{68};            // the length of its velocity
inline constexpr Field<s16> number{74};           // its own place in the list of shots
inline constexpr Field<u32> body_flags{80};       // FALLS: gravity pulls it (or the ground stopped it)
inline constexpr u32 FALLS = 4;
inline constexpr u32 SHOWN = 0x10;                // it is drawn, the same bit for all things; a ray is not
inline constexpr u32 ON_GROUND = 0x20;            // it is kept at the height of the ground
inline constexpr u32 BOUNCED = 0x40;              // it has touched the ground and gone on
inline constexpr u32 UNKNOWN_200 = 0x200;         // cleared as it does; nothing is known to set it
inline constexpr Field<u32> square{84};           // -> the square of ground it is over, 0 for none
inline constexpr Field<u32> model{100};           // -> what is drawn for it (drawn_thing), 0 for one that is not seen
inline constexpr Field<u32> shape{120};           // what it hits with; SPHERE for all that are launched
inline constexpr u32 SPHERE = 0;
inline constexpr Fields<s16> hits_at{108, 3};     // the middle of the sphere it hits with
inline constexpr Field<u32> reach_squared{152};   // the sphere it hits with: its radius times itself
inline constexpr Field<u16> reach{156};           // and its radius
inline constexpr Field<u32> type{184};            // -> its type
inline constexpr Field<s32> range_left{188};      // how far it still goes before it falls or goes off, for one with HAS_RANGE
inline constexpr Field<s16> fuse_left{192};       // steps before it explodes, once FUSE_BURNS
inline constexpr Field<s16> choose_again{194};    // steps before one that seeks may look for something to go for again
inline constexpr Field<u16> thrust{196};          // not 0 while it may still gain speed
inline constexpr Field<u16> unknown_198{198};    // zeroed as it is launched; nothing is known to read it
inline constexpr Field<s16> spin{200};            // the angle it has turned by around its path, a little more in every step
inline constexpr Field<s32> drag{204};            // share of its velocity the air takes in a step
inline constexpr Field<u32> state{208};           // the flags below
inline constexpr u32 HAS_FUSE = 1, FUSE_BURNS = 2, HAS_RANGE = 4;
inline constexpr u32 GOING = 8;                   // it has not come to its end
inline constexpr u32 UPGRADED = 16;               // fired by a weapon that was upgraded
inline constexpr u32 BETTER_WEAPON = 32;          // its weapon is the better one of two (weapon_set_weapon_end); its smoke looks another way
inline constexpr Field<u32> prey{212};            // -> what it seeks
inline constexpr Field<u32> owner{216};           // -> who its hits count for, and whom it does not hit
inline constexpr Field<u32> spares{220};          // -> one more that it does not hit as it leaves: what who fired it rides
inline constexpr Field<u32> shooter{224};         // -> who fired it; for a ray, what it struck last
inline constexpr Field<u32> trail{228};           // -> the effect it draws behind itself, 0 for none
inline constexpr Field<u16> age{232};             // steps since it was made
inline constexpr Field<u16> weapon{234};          // the number of the weapon that fired it
// a blow has no type and flies nowhere: it keeps two values of its own where a shot has its range and what follows the fuse
inline constexpr Field<u32> striking_bone{188};   // the bone of who strikes that it moves with: a hand, a foot
inline constexpr Field<s16> striking_move{194};   // which of the unit's two moves it lasts as long as (unit::IN_BODY, IN_ARMS)
}

// ------------------------------------------------------------------ what is drawn for a thing
namespace drawn_thing {
inline constexpr Field<u32> mesh{0};
inline constexpr Field<u32> figure{4};            // -> its animated figure, 0 for a thing that does not move by itself
}

// ------------------------------------------------------------------ an effect that is seen: smoke, a trail, sparks
// Fields that all kinds have come first; from `age` on each kind keeps its own.
namespace seen_effect {
inline constexpr u32 SIZE = 56;
inline constexpr Fields<s16> place{0, 3};         // the middle of its picture
inline constexpr Field<u16> x{0};
inline constexpr Field<u16> y{2};                 // up is negative
inline constexpr Field<u16> z{4};
inline constexpr Field<u16> size{8};
inline constexpr Field<u32> colour{12};           // blue, green and red, a byte each, from the third
inline constexpr Field<s16> turn{16};             // the angle its picture is turned by
inline constexpr Field<u8> primitive{18};         // how the picture is drawn, as the console's drawing commands say it
inline constexpr u8 PICTURE = 0x2C, SEE_THROUGH = 0x02;
inline constexpr Field<u8> blend{19};             // how one that is SEE_THROUGH mixes with what is behind it:
inline constexpr u8 HALF_OF_EACH = 0, ADDED = 1, TAKEN_AWAY = 2;
inline constexpr Fields<s16> drawn_aside{20, 2};  // it is drawn this far from its place, to the side and downwards
inline constexpr Field<s16> number{24};           // its place in the list of effects
inline constexpr Field<u8> look{26};              // which picture
inline constexpr Field<u8> flags{27};
inline constexpr u8 UNKNOWN_01 = 1;               // all begin with it; no rule looks at it
inline constexpr u8 GOES_ON = 2;                  // it goes on while the battle stands still
inline constexpr Field<u32> routines{28};         // -> the table of the game's routines for its kind
inline constexpr Fields<s16> speed{32, 3};        // of a cloud, a spark, a feather
inline constexpr Field<s16> turn_speed{38};       // of a spark, an eighth of its turn in a step
inline constexpr Field<s16> gravity{46};          // of a cloud: what each step adds to its speed downwards
}
// A puff or a flash: it stays where it is, and grows and fades as a row of the game's says (puff_course, flash_course)
namespace puff_effect {
inline constexpr Field<u16> age{32};              // in steps
inline constexpr Field<u32> course{36};           // -> the row
}
namespace puff_course {
inline constexpr Field<u16> size{0};              // it begins with
inline constexpr Field<u32> colour{4};
inline constexpr Field<u16> rise{8};              // in a step
inline constexpr Field<s32> last_size{12}, size_step{16}; // it grows until the one by the other in a step; below 0 it shrinks
inline constexpr Field<u32> colour_loss{20};      // in a step; with no more colour than that it is over
}
namespace flash_course {
inline constexpr Field<u32> brightens{0};         // so many steps,
inline constexpr Field<u32> lasts{4};             // and so many in all
inline constexpr Field<u32> gain{8}, loss{12};    // of colour, in a step
}
namespace cloud_effect {
inline constexpr Field<u32> colour_loss{40};      // in a step, once it fades
inline constexpr Field<u16> age{44};
inline constexpr Field<u16> lifetime{48};         // it is over when it is older than this,
inline constexpr Field<u16> fades_from{50};       // and fades when older than this
inline constexpr Field<u32> kind{52};             // how it moves (CloudKind, effects.h)
}
namespace feather_effect {
inline constexpr Field<u32> swing{40};            // how far it is in its swinging to and fro
inline constexpr Field<s32> ground{44};           // the ground's height where it began
}
namespace spark_effect {
inline constexpr Field<u32> landed{40};
inline constexpr Field<s32> ground{44};           // the ground's height under it, as far as it looked
}
// The effects that go with a thing (marks.h). A puff of breath or of dust:
namespace puff {
inline constexpr Field<u16> steps{32};
inline constexpr Field<s16> aside{34}, up{36};    // how far from whom it is of
inline constexpr Field<s16> speed_aside{38}, speed_up{40};
inline constexpr Field<u16> grows{42};            // by so much a step
inline constexpr Field<u32> whom{44};             // -> a thing
}
// a star around someone's head
namespace star {
inline constexpr Field<u16> steps{32};
inline constexpr Field<s16> angle{34};            // where around whom it is of,
inline constexpr Field<s16> away{36}, up{38};     // how far from the middle, and how high over the head
inline constexpr Field<u32> whom{40};             // -> a unit
}
// the mark over a seat that a player's unit can get into
namespace seat_mark {
inline constexpr Field<u32> vehicle{32}, unit{36};
inline constexpr Field<s16> seat{40};
inline constexpr Field<u16> height{42};           // it goes up and down,
inline constexpr Field<u32> rises{44};            // 1: up now
inline constexpr Field<u32> word_48{48};
}
// a mark that rises from a thing
namespace rising_mark {
inline constexpr Field<u16> steps{32};
inline constexpr Field<u32> way{36};              // -> how it rises, grows and fades (puff_course)
inline constexpr Field<u32> whom{40};             // -> a thing
inline constexpr Field<s16> aside{44}, up{46}, ahead{48};   // how far from it
}
// a glow that stays with a thing
namespace glow {
inline constexpr Field<u32> whom{32};             // -> the thing, 0 it stays where it is
inline constexpr Fields<s16> offset{36, 3};       // how far from it
inline constexpr Field<u16> first_look{44}, last_look{46};   // the pictures it goes through,
inline constexpr Field<u16> steps_a_look{48};     // each for so many steps
inline constexpr Field<u16> look_steps{50};       // how long it has had this one
inline constexpr Field<s16> lasts{52};            // so many steps, 0 no end
inline constexpr Field<u16> age{54};
}

// ------------------------------------------------------------------ a small effect: what lies on the ground, bursts, bolts
namespace small_effect {
inline constexpr u32 SIZE = 32;
inline constexpr Fields<s16> place{0, 3};
inline constexpr Field<u16> y{2};
inline constexpr Field<u16> chance{6};            // drawn by chance: what makes each of them look another way
inline constexpr Field<u32> follows{8};           // of a bolt: -> the place it begins at, 0 its own
inline constexpr Field<u32> colour{8};            // of a flying piece
inline constexpr Field<u16> age{12};              // in steps; one kind counts them down
inline constexpr Field<u16> look{14};             // those of each kind are in effects.h
inline constexpr Field<u16> size{16};
inline constexpr Field<s16> number{18};           // its place in the list of small effects
inline constexpr Fields<s16> speed{20, 3};        // of a flying piece
inline constexpr Fields<s16> end{20, 3};          // of a bolt: where it goes to
inline constexpr Field<s16> bounces{26};          // of a flying piece: how many it still makes
inline constexpr Field<u32> routines{28};
}

// ------------------------------------------------------------------ a line of the level that steam rises from
namespace steam_source {
inline constexpr u32 SIZE = 32;
inline constexpr Fields<s16> one_end{0, 3}, other_end{8, 3};
inline constexpr Fields<s16> drift{16, 2};        // how fast its puffs go east and south at most
inline constexpr Field<u32> word_20{20};          // from the file; nothing is known to read it
inline constexpr Field<u32> sound{24};            // the one that plays there, 0 none
inline constexpr Field<s16> number{28};           // its place in the list of sources
}

// The mark over a thing's head: what a buddy says, a bubble with an icon in it, or, over what an order is about, the order's
// picture
namespace over_head_mark {
inline constexpr Field<u32> whom{32};             // -> the thing it is over
inline constexpr Field<s16> swing{36};            // an order's picture goes up and down: how far up it is now,
inline constexpr Field<s16> highest{38};          // and at most
inline constexpr Field<u32> rises{40};            // 1: up now
inline constexpr Field<u16> steps{44};            // it still has
inline constexpr Field<u16> says{46};             // the icon's number,
inline constexpr u16 SAYS_NOTHING = 0xFFFF;       // it is an order's picture
inline constexpr Field<u32> team{48};             // -> whose order it is, 0 no one's
}

// ------------------------------------------------------------------ an object of the scenery
// A tree, a rock, a house, a base: what the level's terrain file sets on the map.
namespace scenery {
inline constexpr Field<s16> x{8};                 // where it stands, 512 to a square of ground, from the map's middle
inline constexpr Field<s16> z{12};
inline constexpr Fields<s16> turned{24, 9};       // the matrix that turns its model, row by row, 4096 is one
}

// ------------------------------------------------------------------ a type of shot
// What the battle makes from a row of the disc's PROJECTILES.BIN; every shot of the type points at it.
namespace shot_type {
inline constexpr u32 SIZE = 80;
inline constexpr Field<u32> number{0};            // which row
inline constexpr Field<u8> kind{5};               // how it behaves: RAY and those after it
inline constexpr u32 RAY = 1, STRAIGHT = 2, FUSED = 3, SEEKER = 4, FUSED_TOO = 5;   // no shot of the disc is of that last one
inline constexpr u32 CLUSTER = 6, PUDDLE = 7;     // CLUSTER: it bursts as it comes down
inline constexpr Field<u8> damage{6};
inline constexpr Field<u16> top_speed{8};
inline constexpr Field<u16> speed_gain{10};       // in a step
inline constexpr Field<u16> drag{12};             // share of its velocity the air takes in a step, for one that gains no speed
inline constexpr Field<u16> gravity{14};          // what each step adds to its speed downwards, and
inline constexpr Field<s16> lightness{42};        // what that is less by, beyond 4096
inline constexpr Field<u16> speed_loss{16};       // in a step, for the kind that slows down by itself
inline constexpr Field<u16> bend{18};             // the angle its path turns by in a step
inline constexpr Field<u16> range{20};            // how far it goes, 0 for no limit
inline constexpr Field<u16> reach{22};            // the radius of its explosion
inline constexpr Field<u16> bounce{24};           // share of its speed downwards that it keeps, upwards, when it touches the ground; 0 it does not bounce
inline constexpr Field<u16> fuse{26};             // steps before it explodes; for a puddle, that it lasts
inline constexpr Field<u32> has_fuse{28};
inline constexpr Field<s16> looks{44};            // as its row says; NO_LOOKS: it has no model
inline constexpr s16 NO_LOOKS = -1;
inline constexpr Field<u16> half_60{60};          // as its row says, and nothing is known to read it
inline constexpr Field<s32> palettes_on{76};       // its colours: so many palettes after those of its model
inline constexpr Field<u16> half_46{46}, half_48{48};   // the debris' type alone sets them (types_needed.cpp)
inline constexpr Field<u32> flags{32};            // what it does on its way:
inline constexpr u32 ENDS_WITH_RANGE = 1;         // it explodes at the end of its range; without this it falls from there
inline constexpr u32 BOUNCES_ASIDE = 2;           // it bounces a little to one side
inline constexpr u32 ENDS_ON_TOUCH = 4;           // it explodes where it touches the ground, or anything
inline constexpr u32 SLOWS_TO_TURN = 8;           // one that seeks: it gains speed only when it goes for its target straight
inline constexpr u32 GLIDES_ALONE = 16;           // one that seeks: with nothing to go for it slows down and comes down
inline constexpr u32 MAKES_CRATER = 32;
inline constexpr u32 UNKNOWN_200 = 0x200;         // some shots have it by their number; what looks at it is not known
inline constexpr u32 FRIGHTENS = 0x80;            // whom it hits lets go of everything and runs away
inline constexpr u32 LEAVES_SMOKE = 0x200;        // it leaves two puffs behind in each step
inline constexpr Field<u16> seek_distance{36};    // how far away it finds what it seeks; the computer also takes it for how far the shot is good for
inline constexpr Field<u16> seek_cone{38};        // how far to each side of its heading it finds it, as an angle
inline constexpr Field<u16> choose_every{40};     // steps between two choices of what it seeks
inline constexpr Field<u16> voice{50};             // what who fires it says of a hit, 0 to 5
inline constexpr Field<u32> beam{52};             // 1: a ray that strikes at once and does not fly; it finds its own side's units too
inline constexpr Field<u32> seeks_aside{56};      // 1: it finds all that is not behind it, whatever its cone
inline constexpr Field<s16> temperature{62};      // above 0 it burns, below 0 it freezes
inline constexpr Field<u32> keeps_level{64};      // 1: it does not turn around its own path
inline constexpr Field<u16> push{68};             // how hard it throws what it hits
inline constexpr Field<s16> child{70};            // the row of the shots it bursts into, below 0 it does not
inline constexpr Field<s16> children{72};         // how many of them
}
// A row of PROJECTILES.BIN: 27 numbers of 32 bits, the last but one of them two halves. After all the rows there is the
// kind of each shot, a word. What has the name of a field of the type above goes there
namespace shot_row {
inline constexpr u32 SIZE = 108;
inline constexpr Field<u32> looks{0}, speed_gain{4}, drag{8}, gravity{12}, speed_loss{16}, bend{20}, lightness{24}, bounce{28};
inline constexpr Field<u32> damage{32};
inline constexpr Field<s32> fuse{36};              // below 0 it has none
inline constexpr Field<u32> reach{40}, range{44}, seek_distance{48}, seek_cone{52}, choose_every{56}, top_speed{68}, flags{72};
inline constexpr Field<u32> beam{76}, seeks_aside{80}, half_60{84}, temperature{88}, keeps_level{92};
inline constexpr Field<u32> push{96};              // of 64
inline constexpr Field<s16> child{100}, children{102};
inline constexpr Field<u32> word_76{104};
}

// ------------------------------------------------------------------ a list of places
// How the game keeps nearly everything that comes and goes in a battle: a fixed number of places, and three rows of u16
// with one number for each place. The things themselves lie elsewhere, in the order of the places.
namespace game_list {
inline constexpr u32 SIZE = 24;
inline constexpr u32 END = 0xFFFF;                // in `first` and in the rows: no place
inline constexpr Field<u32> places{0};            // how many there are
inline constexpr Field<u32> used{4};              // how many of them are in use
inline constexpr Field<u32> first{8};             // the first place in use, END when none is
inline constexpr Field<u32> next_row{12};         // -> for each place in use, the one after it
inline constexpr Field<u32> previous_row{16};     // -> for each place in use, the one before it
inline constexpr Field<u32> free_row{20};         // -> the places, those that are free from number `used` on
inline u32 next(u32 list, u32 place) { return mem_read16(next_row(list) + 2 * place); }
inline bool full(u32 list) { return used(list) >= places(list); }
}

// ------------------------------------------------------------------ the power-ups that come by themselves
namespace powerup_place {                          // one of the places a level has for them
inline constexpr u32 SIZE = 4;
inline constexpr Field<u16> x{0}, z{2};
}
namespace powerup_timer {                          // times are in steps
inline constexpr u32 SIZE = 124;
inline constexpr Field<u32> toy_count{0};
inline constexpr Fields<u32> toys{4, 15};         // -> what it may bring, a toy each
inline constexpr Field<u32> place_count{64};
inline constexpr Fields<u32> places{68, 10};      // -> powerup_place
inline constexpr Field<u32> every{108}, steps_since{112};   // how often one comes, and how long ago one did
inline constexpr Field<u32> starts{116}, ends{120};         // when it does; ends 0: always, the same as starts: just once
}
namespace timer_row {                              // the same in the settings of a battle, times in seconds
inline constexpr u32 SIZE = 28;
inline constexpr Field<u32> once{0}, every{4}, starts{8}, ends{12};
inline constexpr Field<u32> place_count{16}, first_toy{20}, toy_count{24};
}
namespace powerup_row {                            // of POWERUP.BIN, the kinds of power-ups
inline constexpr u32 SIZE = 8;
inline constexpr Field<u32> word_0{0}, amount{4};    // of life the heart gives
}

// ------------------------------------------------------------------ an item
// It lies on the ground to be taken: a weapon, a heart.
namespace item {
inline constexpr u32 SIZE = 192;
inline constexpr u32 POSITION = 8;
inline constexpr Field<s16> y{10};                // up is negative
inline constexpr Field<s16> speed_y{54};
inline constexpr Field<s16> push{68};
inline constexpr Field<s16> list_place{74};       // its place in the list of items
inline constexpr Field<u32> state{80};
inline constexpr u32 IN_AIR = 0x4, LANDED = 0x40;
inline constexpr Field<u32> type{184};            // -> what it is, a toy (toy)
inline constexpr Field<u16> flags{188};
inline constexpr u16 WEARS_OFF = 0x2;             // a weapon that is gone in `steps_left`
inline constexpr u16 USED = 0x4;                  // a weapon someone had before: it brings no ammunition
inline constexpr u16 THROWN = 0x2;                // whoever had it threw it away
inline constexpr u16 TAKEN = 0x8;                 // someone has had what is in it; it hops up and is gone in `steps_left`
inline constexpr Field<u16> steps_left{190};
inline constexpr u16 FOR_EVER = 0xFFFF;
inline constexpr u16 BELL_COLOUR = 0x300;         // of the flags: which of the four a bell has
inline constexpr u16 GIVES_WEAPON = 0x1;
inline constexpr u16 BLINKS = 0x10;               // it is drawn in another way at this step
}

// ------------------------------------------------------------------ a sound that is being played
// There is a list of them with a place for each voice of the sound chip. Units, weapons and vehicles keep the address of
// the sound they make and read its pitch, loudness and serial there. The game's own record ends after those; the rest is
// the port's, in its own list (sound_routines.h, PLAYED_SOUNDS).
namespace played_sound {
inline constexpr u32 SIZE = 24;
inline constexpr u32 COUNT = 24;
inline constexpr Field<s16> voice{0};             // the voice of the sound chip that plays it, its place in the list
inline constexpr Field<s16> pitch{2};             // how fast its sample is played, 4096 for 44100 values a second
inline constexpr s16 OVER = -1;                   // in `pitch`: nothing is played there any more, the place is free
inline constexpr u32 POSITION = 4;                // where it is heard from, x, y and z
inline constexpr Field<s16> loudness{10};
inline constexpr Field<s16> to_start{12};         // the number of the sound (loaded_sound) that the next step starts, or:
inline constexpr s16 NOTHING = -1;                // it was started already;
inline constexpr s16 TO_STOP = -2;                // the next step makes the voice silent
inline constexpr Field<s16> serial{14};           // each new sound has another number, for its place in the list is used again
inline constexpr Field<u16> steps_left{16};       // of the battle, until it is over
inline constexpr u16 NEVER_ENDS = 0xFFFF;         // in `steps_left`: its sample repeats, until the game stops it
inline constexpr Field<s16> order{18};            // what `to_start` was in this step: what the sound chip is to be told
inline constexpr Field<s16> loudness_kept{20};    // while the battle is paused, and nothing is heard
inline constexpr Field<s16> number{22};           // which loaded_sound it is, once it was started
}

// The music after the end of the battle, as the rules order it (end_music.cpp)
namespace end_music {
inline constexpr Field<u16> what{0};
enum What : u32 { JINGLE_FOR_PLAYER = 1, JINGLE_FOR_NO_PLAYER, SONG, NO_SONG, SILENCE };   // NO_SONG: the jingle goes on
inline constexpr Field<u16> turns{2};             // of the match, since it was ordered
inline constexpr Field<u16> file{4}, song{6};     // which song of which file (SONG)
}

// A sound that was loaded for the battle, in the list of them.
namespace loaded_sound {
inline constexpr u32 SIZE = 20;
inline constexpr Field<u32> sample{0};            // where its sample begins in the sound chip's memory, 0 not loaded
inline constexpr Field<s16> pitch{8};
}
// The things a unit says, 72 of them, once for each set of voices and once for all
namespace voice_of_set {
inline constexpr u32 SIZE = 4;
inline constexpr u32 COUNT = 72;
inline constexpr Field<u16> number{0};            // which loaded_sound it is
inline constexpr Field<u16> is_loaded{2};         // 0: the battle did not ask the disc for it. Not 0 with a sample that found no room:
                                                  // then it is said without a sound
}
namespace voice_habit {
inline constexpr u32 SIZE = 4;
inline constexpr Field<u8> pause{2};              // for how many seconds no one says it again, at least
inline constexpr Field<s8> sign{3};               // below 0: the sign that is shown over who says it
}

// What the console's sound library is told of voices, and of the sound chip as a whole. `which` says what of it counts.
namespace voice_order {
inline constexpr u32 SIZE = 64;
inline constexpr Field<u32> voices{0};            // a bit for each voice it is for
inline constexpr Field<u32> which{4};
inline constexpr u32 LOUDNESS = 0x3, LOUDNESS_KIND = 0xC, PITCH = 0x10, SAMPLE = 0x80;
inline constexpr Field<s16> left{8};
inline constexpr Field<s16> right{10};
inline constexpr Field<u32> loudness_kinds{12};   // 0: both stay as they are set
inline constexpr Field<s16> pitch{20};
inline constexpr Field<u32> sample{28};
}
namespace sound_chip_order {
inline constexpr u32 SIZE = 40;
inline constexpr Field<u32> which{0};
inline constexpr u32 LOUDNESS = 0x3, LOUDNESS_KIND = 0xC, CD_LOUDNESS = 0xC0, CD_REVERB = 0x100, CD_HEARD = 0x200;
inline constexpr Field<s16> left{4};
inline constexpr Field<s16> right{6};
inline constexpr Field<u32> loudness_kinds{8};
inline constexpr Field<s16> cd_left{16};
inline constexpr Field<s16> cd_right{18};
inline constexpr Field<u32> cd_reverb{20};
inline constexpr Field<u32> cd_heard{24};
}

// ------------------------------------------------------------------ what a level says of units and teams
// The units the level itself puts on its map: two numbers, then a placed_unit for each.
namespace placed_units {
inline constexpr Field<u16> units{0};
inline constexpr Field<u16> groups{2};             // of how many groups they are
inline constexpr u32 FIRST = 4;
}
namespace placed_unit {
inline constexpr u32 SIZE = 8;
inline constexpr Field<u16> type{0};               // unit_type::number
inline constexpr Field<u8> group{2};
inline constexpr Field<u8> route{3};               // the way it goes, from 1 on, 0 none
inline constexpr Field<u16> x{4};
inline constexpr Field<u16> z{6};
}

// A unit the level placed that has died and is to come back: a place in the list of returns (unit_list.cpp)
namespace unit_return {
inline constexpr u32 SIZE = 16;
inline constexpr Field<s16> place{0};              // in that list
inline constexpr Field<u16> type{2};               // unit_type::number
inline constexpr Field<s16> when{4};               // the battle's clock at which it comes
inline constexpr Field<u16> team{6};               // the number of its team
inline constexpr u32 POSITION = 8;                 // where the position begins that it comes back to
}

// The units each team begins with: how many rows, how many slots, then the rows (one for each number of teams, a run of
// slots), the slots (one for each team, a run of units) and the units.
namespace first_units {
inline constexpr Field<u32> rows{0};
inline constexpr Field<u32> slots{4};
inline constexpr u32 ROWS = 8;
}
namespace first_run {                              // a row or a slot
inline constexpr u32 SIZE = 8;
inline constexpr Field<u32> count{0};
inline constexpr Field<u32> first{4};
}
namespace first_unit {
inline constexpr u32 SIZE = 16;
inline constexpr Field<u16> type{0};
inline constexpr Field<u32> weapon{4};             // which one it has from the start, NONE
inline constexpr Field<u32> vehicle{8};
inline constexpr u32 NONE = ~0u;
inline constexpr Field<u32> has_crate{12};         // not 0: it comes with one in its arms
}

// The script of a level sets up a team: this, then the numbers of its enemies and of its allies
namespace team_order {
inline constexpr u32 SIZE = 24;
inline constexpr Field<s32> enemies{0};            // how many of each
inline constexpr Field<s32> allies{4};
inline constexpr Field<u32> number{8};
inline constexpr Field<s32> angle{12};             // its camera's, NO_ANGLE: as it is; odd: the number is a group's, from 1 on
inline constexpr s32 NO_ANGLE = 360;
inline constexpr Field<u32> build_item{16};        // the item its build boxes have picked, 0 none
inline constexpr Field<u32> recipe{20};            // the item whose crates come down over its pad, 0 none
}

// ------------------------------------------------------------------ a file made of several
// The disc has files whose parts are files themselves. A row for each says its name and where it begins.
namespace parted_file {
inline constexpr Field<u32> mark{0};
inline constexpr u32 MARK = 0x444E4942;           // "BIND"
inline constexpr Field<u32> count{4};
inline constexpr u32 ROWS = 8, ROW_BYTES = 40, NAME_BYTES = 32;   // a row begins with the name, letters up to a 0
inline constexpr Field<u32> begins{32}, bytes{36};   // of a row: how far into the file, how long
inline u32 row(u32 file, u32 number) { return file + ROWS + number * ROW_BYTES; }
inline u32 part(u32 file, u32 number) { return file + begins(row(file, number)); }
}

// The memory for what is loaded with a battle (battle_storage.cpp): how it stands at each of its two ends. Addresses there are
// without their highest bit
namespace storage_end {
inline constexpr Field<u32> at{0};                // from where on nothing is taken, seen from this end
inline constexpr Field<u16> blocks{4}, marks{6};  // how many of each there are
}
namespace storage_block {
inline constexpr u32 SIZE = 8;
inline constexpr Field<u32> address{0}, bytes{4};
}
namespace marked_end {                            // how its end stood
inline constexpr u32 SIZE = 8;
inline constexpr Field<u32> at{0};
inline constexpr Field<u16> blocks{4};
}
// ------------------------------------------------------------------ how a match was set up in the menus
namespace setup {
inline constexpr Field<u16> views{0};              // so many teams, the first ones, have a part of the screen
inline constexpr Field<u16> players{2};            // so many teams, the first ones, are played by hand
inline constexpr Field<u16> teams{4};              // so many teams were asked for
inline constexpr Field<u16> map{6};                // the number of the battle's map
inline constexpr Field<u32> screens{8};             // how the screen is shared out; ONE_VIEW: it is not
inline constexpr u32 ONE_VIEW = 0;
inline constexpr Field<u32> word_12{12};           // NONE: the units of a player alone begin as the level says; else FIRST_TOYS
inline constexpr u32 FIRST_TOYS = 41;              // and which choice of toys the crates make
inline constexpr u32 NONE = ~0u;
inline constexpr Field<u16> mission{16};           // the number of its mission script
inline constexpr Field<s16> battle_type{18};
enum BattleType : s16 { STORY, DEATH_MATCH, CAPTURE, DOMINATION, BOMB_BALL };
inline constexpr u32 MAP_EMPTY_TEAM_STAYS = 7;      // on this map a team without members stays an enemy to the others
inline bool has(u32 setup, u32 trait) { return battle_type_has((u32)battle_type(setup), trait); } // battle_trait (rule_routines.h)
inline constexpr Field<u32> tutorial{20};         // not 0: two pads without bases and no mission, as the tutorial has
inline constexpr Field<u32> story{28};            // not 0: the story is played: what is won is kept (progress), and on four of
                                                   // the maps the enemies of player 1 begin as units of another type
inline constexpr Field<s16> steps_left{32};       // until time is up; below 0: it never is
inline constexpr Field<s16> time_limit{34};       // how many there are of them in a match without a points_limit
inline constexpr Field<u32> all_points{36};       // not 0: points count too that no rule of the level gave
inline constexpr Field<s16> points_limit{40};     // the points that win, below 0 none
inline constexpr Fields<u16> colours{42, 4};      // the colour each of the first four teams plays with
inline constexpr Fields<u16> stars{50, 4};        // and how strong it is
inline constexpr Field<u32> cheats{60};           // for the Buddies that players steer:
inline constexpr u32 NO_SLIDING = 0x02000000, FULL_AMMUNITION = 0x20000000, ALWAYS_HEALTHY = 0x40000000, BASE_UNHURT = 0x80000000;
inline constexpr Field<u32> bells{72};             // not 0: with `story`, bells may lie on the ground (toy::BELL)
inline constexpr Field<u32> dress{76};             // not 0: units of some types wear their other clothes, the first, the second ...
inline constexpr Field<u16> map_of_result{88};     // the results are about this map; and the texts they show:
inline constexpr Field<u16> end_text{90};         // of the way it ended,
inline constexpr Field<u16> prize_text{92};       // of what winning opened, and of what a bonus goal opened
inline constexpr Field<u16> bonus_prize_text{94};
inline constexpr Field<u16> chosen_type{100};      // what the players chose, each as the row of its list on BATTLE SELECT: the type,
inline constexpr Field<u16> chosen_map{102};       // the map, a custom level's too,
inline constexpr Field<u16> chosen_toys{104};      // what the crates make,
inline constexpr Field<u16> chosen_length{106};    // and how long it goes on
inline constexpr Field<u32> versus{108};          // not 0: teams that players set up; 0: a mission of the story
inline constexpr Fields<u8> played_by{112, 4};     // whose each of the first four teams is: 0 no one's, 1 the computer's, 2 a player's
inline constexpr Fields<u8> pads{120, 4};          // the place of each player's pad, NO_PAD: there is none
inline constexpr u8 NO_PAD = 40;
}

// ------------------------------------------------------------------ the end of a battle
// What the players chose in the game's options
namespace options {
inline constexpr Field<u16> language{0};
inline constexpr Field<s16> other_music{100};     // not 0: the battles' songs come from the second file of them
inline constexpr Fields<u16> team_colours{102, 4}; // the teams as TEAM SELECT had them last: their colours,
inline constexpr Fields<u8> behind_in_vehicle{80, 4};   // for each player, not 0: in a vehicle the camera follows from behind;
inline constexpr Fields<u8> camera_mode{84, 4};   // else it is in this one (camera::Mode)
inline constexpr Fields<u8> team_stars{162, 4};    // and how strong they are
}

// Which teams the results show as winners, from the fifth on elsewhere (shown_winner_place, rule_routines.h); then how it ended
namespace battle_end {
inline constexpr Field<s16> winner{0};            // the first of them, the number of the team
inline constexpr Field<u32> state{8};
inline constexpr u32 WINNERS = 0x3F;              // how many they are
inline constexpr u32 PLAYER_LOST = 0x40, NO_ENEMY_LEFT = 0x80;   // no one had any enemy left
inline constexpr u32 BELLS = 0xF00, A_BELL = 0x100;   // how many bells players have fetched, up to 15
inline constexpr u32 TIME_IS_UP = 0x1000, OVER = 0x2000, TUTORIAL_IS_DONE = 0x4000;
inline constexpr Fields<s16> winners{0, 4};       // the first four of them
inline constexpr Fields<s16> second_list{10, 4};  // emptied like the winners, and nothing read so far looks at it
inline constexpr s16 NO_TEAM = -1;
inline constexpr Field<u16> turns{18};            // for how many turns of the match the end has been shown
}

// What the player of the story has done so far; a save holds it
namespace progress {
inline constexpr Field<u32> won{0};               // a bit for each mission
inline constexpr Field<u32> won_with_bonus{4};    // the same
enum Mark : u32 { WON = 0, WON_WITH_BONUS = 1 };  // the second has a word like that of its own, after the first
inline constexpr Fields<u32> opened{12, 2};       // a bit for each thing that missions open
inline constexpr u32 MISSIONS = 44;               // where the best results begin, a mission_result for each map
}
namespace mission_result {
inline constexpr u32 SIZE = 16;
inline constexpr Field<u8> others_killed{0};      // ghosts, animals and the like, by whatever team
inline constexpr Field<u8> enemies_killed{1}, own_killed{2};
inline constexpr Field<u8> scenery_wrecked{3};    // by whatever team
inline constexpr Field<u8> killed_by_enemies{5}, bases_wrecked{7};
inline constexpr Field<u32> seconds{8}, best_seconds{12};
}

// ------------------------------------------------------------------ a lesson of the tutorial
// What the tutorial keeps of the lesson it is in: one record. Its script is a text, commands and their numbers one after the
// other; TUTO 8011AD58 reads the next one of them into `word` and `numbers`.
namespace lesson {
inline constexpr Field<s32> text{0};              // the text that is shown, 0 or less: none
inline constexpr Field<u32> buttons{4};           // the buttons that do something, a bit each
inline constexpr u32 ALWAYS_THERE = 0x10;         // of them: the one a lesson begins with
inline constexpr Field<u32> directions{8};        // 1: the pad's directions do something
inline constexpr Field<u32> script{12};           // -> what comes next in the script
inline constexpr u32 WORD = 20;                   // where the command that is carried out begins, a text that ends with 0
inline constexpr Field<u32> begins{100};          // -> where in the script this lesson begins
inline constexpr Fields<s16> numbers{116, 8};     // what stood after the command,
inline constexpr Field<u32> number_count{132};    // and how many of them
inline constexpr Field<s32> steps_left{136};      // of the clock the script winds up
// a bright ring with the screen dark around it, which points at what a text is about
inline constexpr Field<s32> ring_x{140}, ring_y{144};
inline constexpr Field<s32> darkness{148};        // of the screen around it, up to 255
inline constexpr Field<s32> ring_size{152};
inline constexpr Field<u32> ring_at{156};         // what it points at, 0 nothing (tutorial_ring.cpp)
inline constexpr Field<u32> texts_shown{160};     // a bit for each text that is shown only once and has been
}

// ------------------------------------------------------------------ the picture that is being put together
namespace picture {
inline constexpr Field<u32> next_packet{0};       // -> where the next thing to draw is written
inline constexpr Field<u32> packets{4};           // how many there are
inline constexpr Field<u32> front{120};           // -> the list of those that are drawn over everything else
}

// One of the game's pictures, which it finds by their names
namespace named_picture {
inline constexpr u32 SIZE = 24;
inline constexpr Field<s16> x{8}, y{10};          // where it is in the console's video memory, in words of it and in lines
inline constexpr Field<u16> wide{12};             // in such words
inline constexpr Field<u8> high{14};              // in pixels; its name is at the start
inline constexpr Field<u16> page{16};             // the page that has it, as the drawing commands say it
inline constexpr Field<s16> palette{18};          // its place in the list of palettes (namespace palette)
inline constexpr Field<u32> flags{20};
inline constexpr u32 DEPTH = 3, COLOURS_16 = 0, COLOURS_256 = 1, COLOURS_ALL = 2;   // how many points such a unit holds: 4, 2 or 1
}
// what the picture of a drawing command needs, as the game keeps it beside a thing: 8 bytes
namespace picture_place {
inline constexpr u32 SIZE = 8;
inline constexpr Field<u16> palette{0}, page{2}, x{4}, y{6};
}

namespace palette {
inline constexpr u32 SIZE = 12;
inline constexpr Field<s16> x{0}, y{2};           // where in the video memory
inline constexpr Field<u16> number{8};            // the same in one number, as the console wants it
}

// ------------------------------------------------------------------ a level's files
// The terrain's file: a piece of scenery, or a vehicle that the level wants
namespace scenery_in_file {
inline constexpr u32 SIZE = 20, NAME_BYTES = 32;  // NAME_BYTES: of each model, before the pieces
inline constexpr Field<u16> model{0};             // which of the names
inline constexpr Field<s16> x{4}, y{6}, z{8};     // from a corner of the map, 8 to a square; y is up, unlike in the battle
inline constexpr Field<s16> type{10};             // of the scenery (scenery_type)
inline constexpr Field<s16> tilt{12};
inline constexpr Field<u16> turned{14};
inline constexpr Field<u16> base{16}, vehicle{18};   // of a vehicle, on a custom level (placed_tank.cpp); else nothing or an angle
}
// and a square of the ground, or, the first 12 bytes alone, one of the pictures that a square shows in turn
namespace square_in_file {
inline constexpr u32 SIZE = 28, FRAME_SIZE = 12;
inline constexpr Field<u16> picture_x{0};
inline constexpr u32 NO_PICTURE = 0xFFFF;
inline constexpr Field<u8> picture_y{2};
inline constexpr Fields<s8> side{3, 4};           // from there to the corner far along x: across, down; and to the one far along z
inline constexpr Field<u8> palette_row{7};
inline constexpr Field<u16> shape{24};            // as ground_square's, of which the folds count
}

// ------------------------------------------------------------------ the rules of a match
// What a level's mission script becomes once the game has read it (GAME 800EC1C4 to 800F06F0). The level editor's
// docs/FORMATS.md, "Mission script", describes the script itself.

// A sensor measures one thing: units, vehicles' health, items or time, on the whole map or in zones.
namespace sensor {
inline constexpr u32 SIZE = 164, UNIT_PLACES = 12;
inline constexpr Field<s16> place{0};             // its place in the list of sensors
inline constexpr Field<u16> teams_in{2};          // how many of its teams it met (from a list: how many of their units)
inline constexpr Field<u16> vehicles_in{4};       // how many of its vehicles there are, or their health
inline constexpr Field<u16> flags{6};
inline constexpr u16 CLOCK_RUNS = 1;              // a bit of flags
inline constexpr Field<u16> count{8};             // units by type, items, or the steps of a clock
inline constexpr Field<u16> zone_count{10};
inline constexpr Field<u16> types_listed{12};     // how many types of unit it looks for ...
inline constexpr Field<s16> teams_listed{14};     // ... how many teams, -1 any ...
inline constexpr Field<u32> any_units_listed{12}; // ... those two at once: 0, no units at all
inline constexpr Field<s16> vehicles_listed{16};
inline constexpr Field<s16> items_listed{18};
inline constexpr Field<u32> any_things_listed{16};   // ... and those two at once
inline constexpr Field<s16> on{20};               // 0 off, below 0 always on, else a count that rules raise and lower
inline constexpr s16 ALWAYS_ON = -1;
inline constexpr Field<u16> units_in{22};         // how many of `units`
inline constexpr Fields<s16> zone_left{24, 4, 8};   // its zones, in half-tiles, the sides included
inline constexpr Fields<s16> zone_top{26, 4, 8};
inline constexpr Fields<s16> zone_right{28, 4, 8};
inline constexpr Fields<s16> zone_bottom{30, 4, 8};
inline constexpr Field<s16> middle_x{56}, middle_z{58};   // of its zone, in the world's units
inline constexpr Fields<u16> types{60, 4};        // what it looks for. One script of the disc lists six teams, which
inline constexpr Fields<u16> teams{68, 4};        // run on into the vehicles and the items
inline constexpr Fields<u16> vehicles{76, 2};
inline constexpr Fields<u16> items{80, 2};
inline constexpr Field<u32> mode{84};             // what it measures:
enum Mode : u32 {
    NOTHING = 0xFFFFFFFF,
    ON_MAP = 0,                                   // on the whole map; with nothing listed, a counter for the rules
    IN_ZONES = 1,
    HEALTH_ZONE = 2,                              // a zone that heals or hurts
    TEMPERATURE_ZONE = 3,                         // a zone that freezes or warms
    ZONE_TO_TAKE = 4,                             // a zone that belongs to the team alone in it
    CLOCK = 5,
    GOAL = 6,                                     // Capture's pens, Bomb Ball's goals
    ITEMS = 7,
    VEHICLE_HEALTH = 8
};
inline constexpr Field<u32> who{88};              // whose units count:
enum Who : u32 { EVERYBODY = 0, TEAMS = 1, ANIMALS = 2, PLAYED_BY_HAND = 3 };
inline constexpr Fields<u32> units{92, UNIT_PLACES};   // -> the units it counted
inline constexpr Field<u32> strength{140};        // of a zone that heals, hurts, freezes or warms
inline constexpr Field<u32> taken{144};           // 1: something is in the zone, and as much as a step before
inline constexpr Field<u32> taken_before{148};    // the same, a step before
inline constexpr Field<u16> total_before{152};    // how much was in it a step before
inline constexpr Field<s16> owner{154};           // the number of the team the zone belongs to, -1 none
inline constexpr Field<u32> teams_met{156};       // a bit for each team it met, the groups among them
inline constexpr Field<u32> routines{160};        // -> the table of the game's routines for its kind
}

// A condition compares a sensor with a number or with another sensor. The same record can be an action instead, done
// when its rule is done: the operation says which of the two.
namespace condition {
inline constexpr u32 SIZE = 24;
inline constexpr Field<u16> place{0};             // its place in the list of conditions
inline constexpr Field<u32> sensor_a{4};          // -> a sensor
inline constexpr Field<u32> sensor_b{8};          // -> the sensor it is compared with, for those operations
inline constexpr Field<u32> operation{12};
enum Operation : u32 {
    EQUALS, BELOW, ABOVE,                         // the sensor's total against `value`
    TAKE_FROM_COUNT, ADD_TO_COUNT,                // actions, by `value`
    LOWER_SWITCH, RAISE_SWITCH,                   // actions on the sensor's `on`, by `value`
    EQUALS_SENSOR, EQUALS_SWITCH,                 // against sensor_b's total, or against its `on`
    BELOW_SENSOR, BELOW_SWITCH,
    ABOVE_SENSOR, ABOVE_SWITCH,
    ZONE_JUST_TAKEN,                              // the zone's `taken` became `value` at this step
    ZONE_BELONGS_TO,                              // team number `value`
    START_CLOCK, STOP_CLOCK,                      // actions; the next two do the same
    START_CLOCK_2, STOP_CLOCK_2,
    SET_PLAYER_NUMBER,                            // action: `value` into the player's record; what it is for is not known
    SHOW_MESSAGE,                                 // action: text number `value`
    OPERATIONS,                                   // the port's own start at FIRST_NEW_OPERATION (rule_routines.h)
    NONE = 0xFFFFFFFF
};
inline constexpr Field<s32> value{16};
inline constexpr Field<u32> always_true{20};      // not 0: it holds, whatever the sensors say
}

// A rule does something when all its conditions hold, once, or again each time a rule makes it ready.
namespace rule {
inline constexpr u32 SIZE = 236;
inline constexpr Field<u32> routines{4};          // -> the table of the game's routines for it
inline constexpr Field<s16> place{8};             // its place in the list of rules
inline constexpr Field<u32> mode{12};             // what it does:
enum Mode : u32 {
    START_CRATE_ZONE, STOP_CRATE_ZONE,            // the zones where crates fall
    SEND_UNITS, TAKE_UNITS_AWAY,                  // away: those its sensors counted
    OBJECTS_ON, OBJECTS_OFF, PAINT_OBJECTS,       // paint: in the colour of the zone's team
    BRING_VEHICLES
};
inline constexpr Fields<u32> crate_zones{16, 2};  // -> the zones it starts or stops
inline u32 units_sent(u32 rule, u32 index) { return rule + 24 + index * 12; }      // what it sends to a place (rule_sends)
inline u32 vehicles_sent(u32 rule, u32 index) { return rule + 64 + index * 12; }   // the same
inline constexpr Fields<u32> objects{48, 2};      // -> objects and vehicles that must be destroyed first (0: destroyed)
inline constexpr Fields<u32> vehicles{56, 2};
inline constexpr Fields<u32> conditions{88, 6};   // -> its conditions and actions
inline constexpr Fields<u16> unit_types{112, 2, 4}, unit_counts{114, 2, 4};   // the units that come from their own place
inline u32 black_crate(u32 rule, u32 index) { return rule + 120 + index * 8; }     // a crate it drops (rule_drops)
inline constexpr Fields<u32> animations{136, 4};  // -> animations of the ground it changes
inline constexpr Fields<u16> rules_to_ready{152, 4, 4};     // places of rules it makes ready again,
inline constexpr Fields<u32> ready_as_in_script{152, 4};    // with the other half of each number as the script has it
inline constexpr Fields<u32> strength_sensors{168, 4, 8};   // -> the sensors it gives a strength ...
inline constexpr Fields<s32> strength_values{172, 4, 8};    // ... and which
inline constexpr Field<s16> shown_x{200}, shown_z{202};     // the middle of its objects, where the points it gives are shown
inline constexpr Field<u8> crate_zone_count{204}, place_unit_count{205};
inline constexpr Field<u8> object_count{206};
inline constexpr Field<u8> vehicle_count{207};
inline constexpr Field<u8> sent_vehicle_count{208};
inline constexpr Field<u8> condition_count{209};
inline constexpr Field<u8> unit_count{210};
inline constexpr Field<u8> state{211};
inline constexpr u8 DONE = 1, RUNNING = 2, READY_AGAIN = 4;   // bits of state
inline constexpr Field<u16> black_crate_count{212};
inline constexpr Field<u16> animation_count{214};
inline constexpr Field<u16> ready_count{216};
inline constexpr Field<u16> strength_count{218};
inline constexpr Field<u32> objects_off{220};     // 1: it has switched its objects off
inline constexpr Field<u32> any_points{224};      // the two below at once: 0, it gives none
inline constexpr Field<s16> owner_points{224};    // to the team the zone belongs to ...
inline constexpr Field<s16> other_points{226};    // ... and to each of the others
inline constexpr Field<s32> points_owner{228};    // the number of that team
inline constexpr s32 NO_OWNER = -1;
inline constexpr Field<u32> points_zone{232};     // -> the zone's sensor, once it was looked for
}

// Units or a vehicle that a rule sends to a place
namespace rule_sends {
inline constexpr Field<u16> type{0}, count{2};
inline constexpr u32 PLACE = 4;                   // where the position begins
}
// A crate that a rule drops
namespace rule_drops {
inline constexpr Field<s16> x{0}, y{2}, z{4};     // where it begins to fall
inline constexpr Field<s16> pick{6};              // what is in it
}

// An ending: when all its conditions hold the match is over, for the teams it lists.
namespace ending {
inline constexpr u32 SIZE = 84;
inline constexpr Field<s16> place{0};             // its place in the list of endings
inline constexpr Field<u32> type{4};
enum Type : u32 {
    WIN = 5, LOSE = 6,
    BONUS = 13,                                   // a mission's bonus goal, which ends nothing
    MOST_POINTS = 14, FEWEST_POINTS = 15,         // the time or the points are up: the first win, or the last lose
    SPENT = 17,                                   // a bonus goal that was reached
    NONE = 0xFFFFFFFF
};
inline constexpr Field<u16> condition_count{8};
inline constexpr Field<s16> team_count{10};
inline constexpr s16 EVERY_TEAM = -1;
inline constexpr Fields<u32> conditions{12, 10};  // -> its conditions
inline constexpr Fields<u16> teams{52, 4};
inline constexpr Fields<u16> unlocks{60, 4};      // what winning opens
inline constexpr Field<u16> unlock_count{68};
inline constexpr Fields<u8> unlock_options{70, 3};     // three numbers that go with them, NO_OPTION none
inline constexpr u8 NO_OPTION = 0xFF;
enum Option : u32 { TEXT_WHEN_WON = 0, TEXT_OF_PRIZE = 1, TEXT_WHEN_LOST = 2 };   // each the number of a text
inline constexpr Fields<u8> missions{73, 7};      // the missions that winning opens
inline constexpr Field<u32> mission_count{80};
}

// The script itself, as the file has it: its head, and those of its records. A record's lists stand behind its head, one after
// the other in the order of their counts here
namespace script_head {
inline constexpr u32 BEGINS = 16;                 // where, in the file
inline constexpr Field<u16> rule_count{0}, sensor_count{4}, condition_count{6};
inline constexpr Field<s16> won_count{8}, lost_count{10};     // the endings that say who wins, and those that say who loses
inline constexpr Field<u16> ground_animation_count{18};
inline constexpr Field<s16> steam_count{22};
inline constexpr Field<s16> record_count{24};
inline constexpr Field<s16> start_action_count{26};
inline constexpr Field<u32> milliseconds{28};     // until time is up
inline constexpr Field<s16> shown_sensor{32};     // the one whose count is on the screen, below 0 none,
inline constexpr Field<s16> shown_goal{34};       // and out of how many
inline constexpr Field<u32> powerups_come{36};    // 0: none comes by itself
inline u32 start_actions(u32 head) { return head + 40; }     // the numbers of the conditions that are done at once, a word each
}
// Of the records that no other place here describes: behind the number of its sort
namespace type_change_in_file {                   // how soon the units of a type are back
inline constexpr u32 SIZE = 12;
inline constexpr Field<u32> type{0};
inline constexpr Field<u16> comes_back_after{4};  // unit_type::comes_back_after
}
namespace condition_in_file {
inline constexpr u32 SIZE = 16;
inline constexpr Field<u32> sensor_a{0}, operation{4};
inline constexpr Field<s32> value{8};
inline constexpr Field<u32> sensor_b{12};         // of the sensors the numbers, ~0 none
}
namespace scenery_change_in_file {                // of what stands at a place: both below 0 to leave them as they are
inline constexpr u32 SIZE = 16;
inline constexpr Field<s32> colour{0}, life{4};
inline constexpr Field<u32> x{8}, z{12};
}
namespace steam_in_file {
inline constexpr Field<u16> pairs{2};             // so many pairs of words more than in
inline constexpr Field<u32> words{4};             // how long the rest is
inline constexpr u32 LINE = 8;                    // where that begins:
inline constexpr Field<u32> one_x{0}, one_z{4}, other_x{8}, other_z{12};     // the ends of the line,
inline constexpr Field<u32> drifts_to{16};        // the angle its puffs go off at
inline constexpr Field<u32> word_20{20};
}
namespace sensor_in_file {
inline constexpr Field<u32> mode{4}, who{8};
inline constexpr Field<u32> types_listed{12}, teams_listed{16}, zone_count{20};
inline constexpr Field<u32> on{24};
inline constexpr Field<s32> strength{28};
inline constexpr Field<u32> vehicles_listed{32};
inline constexpr Field<u32> owner{36};
inline constexpr Field<u32> items_listed{40};
inline constexpr u32 LISTS = 44;                  // types, teams, vehicles, items and zones
}
namespace rule_in_file {
inline constexpr Field<u32> mode{0};
inline constexpr Field<u8> crate_zone_count{4}, place_unit_count{6}, unit_count{7}, condition_count{8}, object_count{9};
inline constexpr Field<u8> vehicle_count{10}, black_crate_count{11}, animation_count{12}, ready_count{13}, strength_count{14};
inline constexpr Field<u8> unknown_count{15};     // words that nothing is known to read
inline constexpr Field<u16> owner_points{16}, other_points{18};
inline constexpr Field<u8> sent_vehicle_count{20};
inline constexpr Field<u32> sent_vehicles{20};    // the same number, as the length of the record goes by it
inline constexpr u32 LISTS = 24;                  // in the order of mode_rule_read_lists (mode_script.cpp)
}
namespace ending_in_file {
inline constexpr Field<u32> type{0};
inline constexpr Field<s8> condition_count{4}, team_count{5}, unlock_count{6};   // below 1 teams: all of them
inline constexpr Field<u8> text_when_lost{7}, text_of_prize{8}, text_when_won{10};
inline constexpr Field<u32> mission_count{12};
inline constexpr u32 LISTS = 16;                  // conditions, teams, what winning opens, missions
}
