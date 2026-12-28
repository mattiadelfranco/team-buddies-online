// crates_read.cpp - the rewrite of the crates (crates.h), first part: the routines that only answer a question, and the
// two that change the squares of a pad.
//
// First come the versions the port's other crate routines call, with ordinary arguments. After them, one crate_*(CPU*)
// for each routine of the game they replace: it takes its arguments from the registers r4 to r7 and gives its result in
// r2, as the game's code expects.
#include "crates.h"
#include "psx.h"
#include "region.h"

using namespace crates;

namespace {
// The crates in use are a chain of numbers: the first is in the list's head, and a table gives for each the next one.
const u32 LIST = ra(0x8011603Cu);
constexpr Field<u32> list_first{8};
constexpr Field<u32> list_next_table{12};
const u32 LIST_END = 0xFFFF;

const u32 PADS = ra(0x801166A0u);
const u32 ZONE_COUNT = ra(0x80117790u);           // u16
const u32 ZONE_LIST = ra(0x80117794u);            // the address of the first zone
const u32 STEP_NOW = ra(0x800BDF98u);             // the battle's steps so far
const u32 PILE_ORDERS = ra(0x80118ADCu);          // the box of each pile a computer's team can be told to build
const u32 PILE_TOYS = ra(0x80117E94u);            // the toy of each kind of pile in this battle
const u32 GAME_PILE_KINDS = 18;
const u32 HIDDEN_TOYS = ra(0x8011A320u);          // the two toys a map hides, which no pile gives
const u32 HIDDEN_TOY_COUNT = 2;

// Routines of the game that are called from here.
const u32 ENG_GROUND_HEIGHT = ra(0x800A91BCu);    // (a place): the ground's height there
const u32 ENG_FIRST_AHEAD = ra(0x8005A480u);      // (who looks, how far ...): the first thing in front of it, 0 none
const u32 ENG_PLACE_IN_BODY = ra(0x800808ACu);    // (a body, a place, 1): a bit for each axis along which the place is within the body
const u32 RETURN_ADDRESS = ra(0x800E4B20u);       // any address of the game's code: these routines come back to C++

u32 call_game(CPU* c, u32 routine, u32 first, u32 second = 0, u32 third = 0, u32 fourth = 0) {
    c->r[4] = first;
    c->r[5] = second;
    c->r[6] = third;
    c->r[7] = fourth;
    c->r[31] = RETURN_ADDRESS;
    rec_lookup(routine)(c);
    return c->r[2];
}

struct Square {
    u32 x, y, z;   // y is the layer, 0 on the ground
};

// The game numbers a pad's squares along x, then z, then up.
Square square_of(u32 number) {
    Square square;
    square.x = number % pad::SIDE;
    square.y = number / pad::LAYER;
    square.z = number / pad::SIDE % pad::SIDE;
    return square;
}

Field<u32> pad_square(u32 x, u32 y, u32 z) { return pad::squares.at(x + pad::SIDE * z + pad::LAYER * y); }

// The square of the distance on the ground. The game keeps each difference in 16 bits.
u32 ground_distance_squared(u32 one_place, u32 other_place) {
    const s32 along_x = (s16)(place::x(one_place) - place::x(other_place));
    const s32 along_z = (s16)(place::z(one_place) - place::z(other_place));
    return (u32)(along_x * along_x) + (u32)(along_z * along_z);
}

// The list goes on after the game's kinds on a custom level: the piles of pads of 3 x 3 squares, then the toys of hidden
// crates that found no place in it (battle_toys.cpp).
u32 pile_kinds() { return GAME_PILE_KINDS + battle_toys_more(); }

u32 pile_toy(u32 pile_kind) { return mem_read32(battle_toy(PILE_TOYS + 4 * pile_kind)); }
u32 hidden_toy(u32 which) { return mem_read32(HIDDEN_TOYS + 4 * which); }

bool is_toy(u32 record, u32 kind, u32 number) {
    return record && toy::kind(record) == kind && toy::number(record) == number;
}
} // namespace

namespace crates {
Box box_of(u32 sides) {
    Box box;
    box.wide = sides & 3;
    box.high = sides >> 2 & 3;
    box.deep = sides >> 4 & 3;
    return box;
}

u32 pad_record(u32 number) {
    if (number == crate::NO_PAD) return 0;
    return PADS + number * pad::BYTES;
}

void pad_fill(u32 pad, u32 crate, u32 content) {
    const Box box = box_of(crate::sides(crate));
    const u32 first_x = crate::pad_x(crate);
    const u32 first_y = crate::pad_y(crate);
    const u32 first_z = crate::pad_z(crate);
    // the game keeps the ends in a byte: a crate whose first square was never set (255) covers none
    const u8 end_x = (u8)(first_x + box.wide);
    const u8 end_y = (u8)(first_y + box.high);
    const u8 end_z = (u8)(first_z + box.deep);
    for (u32 x = first_x; x < end_x; x++)
        for (u32 y = first_y; y < end_y; y++)
            for (u32 z = first_z; z < end_z; z++)
                pad_square(x, y, z).set(pad, content);
}

void pad_leave(u32 crate) {
    pad_fill(PADS + crate::pad(crate) * pad::BYTES, crate, 0);
    crate::pad.set(crate, crate::NO_PAD);
    crate::look.set(crate, crate::look(crate) & ~(crate::LOOK_ON_PAD | crate::LOOK_JOINED));
}

bool zone_open(u32 zone) {
    if (zone::off(zone)) return false;
    const s32 now = (s32)mem_read32(STEP_NOW);
    for (u32 colour = 0; colour < zone::COLOURS; colour++) {
        const s32 end = zone::to.at(colour)(zone);
        const bool begun = zone::from.at(colour)(zone) < now;
        const bool over = end >= 0 && end <= now;
        if (begun && !over && zone::most.at(colour)(zone)) return true;
    }
    return false;
}

// A kind past the last pile is a hidden toy, and the colour then says which of the two. The game also lets -1 through,
// which reads the word before the piles' toys: the second hidden toy.
u32 toy_of_pile(u32 pile_kind, bool blue) {
    const bool is_pile = pile_kind + 1 <= pile_kinds();
    return is_pile ? pile_toy(pile_kind) : hidden_toy(blue);
}
} // namespace crates

// GAME 800E4C50: the box of the pile a computer's team is told to build.
// Takes the order's number and three addresses, for the width, the height and the depth. Gives the box as it is stored.
// Port change inside: none here; the pads of 3 x 3 squares answer first with orders of their own (big_pad_shape).
void crate_order_box(CPU* c) {
    const u32 order = c->r[4] & 0xFFFF;
    const u32 wide_at = c->r[5];
    const u32 high_at = c->r[6];
    const u32 deep_at = c->r[7];
    const u32 stored = mem_read32(PILE_ORDERS + 4 * order);
    const Box box = box_of(stored);
    mem_write16(wide_at, (u16)box.wide);
    mem_write16(high_at, (u16)box.high);
    mem_write16(deep_at, (u16)box.deep);
    c->r[2] = stored & 0xFFFF;
}

// GAME 800E4DC8: the nearest drop zone worth walking to: still open, with a crate lying in it.
// Takes where to write the middle of the zone, and the place to measure from. Gives the zone, 0 when there is none (and
// then nothing is written).
void crate_zone_nearest(CPU* c) {
    const u32 found_place = c->r[4];
    const u32 from_place = c->r[5];
    const u32 count = mem_read16(ZONE_COUNT);
    const u32 first_zone = mem_read32(ZONE_LIST);
    u32 nearest = 0;
    u32 nearest_distance = 0xFFFFFFFF;
    for (u32 i = 0; i < count; i++) {
        const u32 zone = first_zone + i * zone::BYTES;
        const u32 waiting = zone::waiting.at(0)(zone) + zone::waiting.at(1)(zone);
        if (!waiting || !zone_open(zone)) continue;
        const u32 distance = ground_distance_squared(from_place, zone + zone::PLACE);
        if (distance < nearest_distance) {
            nearest_distance = distance;
            nearest = zone;
        }
    }
    if (nearest)
        for (u32 i = 0; i < place::BYTES; i += 4)
            mem_write32(found_place + i, mem_read32(nearest + zone::PLACE + i));
    c->r[2] = nearest;
}

// GAME 800E4F14: how many crates a team could still pick up: on no pad and in no one's hands. Takes nothing.
void crate_count_loose(CPU* c) {
    const u32 next_table = list_next_table(LIST);
    u32 loose = 0;
    for (u32 number = list_first(LIST); number != LIST_END; number = mem_read16(next_table + 2 * number)) {
        const u32 crate = crate_list() + number * CRATE_BYTES;
        const bool on_pad = crate::pad(crate) != crate::NO_PAD;
        const bool taken = crate::state(crate) & (crate::STATE_HELD | crate::STATE_GONE);
        if (!on_pad && !taken) loose++;
    }
    c->r[2] = loose;
}

// GAME 800E5D60: a crate is taken off its pad: the squares it covered are free again. Takes the crate.
void crate_pad_leave(CPU* c) {
    const u32 crate = c->r[4];
    pad_leave(crate);
}

// GAME 800E5DD4: writes something into every square of a pad that a crate covers: the crate itself when it is put down,
// 0 when it goes. Takes the pad, the crate, what to write.
void crate_pad_fill(CPU* c) {
    const u32 pad = c->r[4];
    const u32 crate = c->r[5];
    const u32 content = c->r[6];
    pad_fill(pad, crate, content);
}

// GAME 800E8B94: how big a crate is in the world. Takes the crate, where to write width, height and depth (s16 each),
// and whether to give half of them, from its middle to its sides.
void crate_size(CPU* c) {
    const u32 crate = c->r[4];
    const u32 size_at = c->r[5];
    const bool half = c->r[6] != 0;
    const Box box = box_of(crate::sides(crate));
    const int square = half ? SQUARE / 2 : SQUARE;
    place::x.set(size_at, (s16)(box.wide * square));
    place::y.set(size_at, (s16)(box.high * square));
    place::z.set(size_at, (s16)(box.deep * square));
}

// GAME 800E91B0: the pad a crate stands on. Takes the crate. Gives the pad's record, 0 when it stands on none.
void crate_pad_of(CPU* c) {
    const u32 crate = c->r[4];
    c->r[2] = pad_record(crate::pad(crate));
}

// GAME 800E91EC: would a computer's buddy that goes straight on meet this crate first? Also yes when what it meets first
// stands over the crate, seen from above. Takes the crate and the buddy. Gives 1 or 0.
void crate_first_ahead(CPU* c) {
    const u32 crate = c->r[4];
    const u32 buddy = c->r[5];
    const u32 stack = c->r[29];
    const u32 HOW_FAR = 640;
    const u32 HOW_WIDE = 900;
    const u32 LOOK_FOR = 2;                          // the kinds of things that count
    const u32 OVER_IT = 1 | 4;                       // within the body along x, and along z (2 would be its height)
    constexpr Field<u32> aimed_at{180};              // of a buddy: the thing it is about to act on

    // The routine that looks ahead takes seven arguments: from the fifth on they are on the stack, 16 bytes up.
    c->r[29] = stack - 48;
    mem_write32(c->r[29] + 16, LOOK_FOR);
    mem_write32(c->r[29] + 20, 0);
    mem_write32(c->r[29] + 24, 0);
    const u32 first = call_game(c, ENG_FIRST_AHEAD, buddy, HOW_FAR, 0, HOW_WIDE);

    bool meets_it = false;
    if (first == crate) {
        meets_it = first && aimed_at(buddy) == crate;
    } else if (first) {
        const u32 bits = call_game(c, ENG_PLACE_IN_BODY, crate + crate::BODY, first + crate::PLACE, 1);
        meets_it = (bits & OVER_IT) == OVER_IT;
    }
    c->r[29] = stack;
    c->r[2] = meets_it;
}

// GAME 800E939C: the middle of a pad's square in the world, at ground level (height 0). Takes the pad, where to write
// the place, the square's number.
void crate_square_middle(CPU* c) {
    const u32 pad = c->r[4];
    const u32 middle = c->r[5];
    const Square square = square_of(c->r[6]);
    place::y.set(middle, 0);
    place::x.set(middle, (s16)(pad::x(pad) + (int)square.x * SQUARE + SQUARE / 2));
    place::z.set(middle, (s16)(pad::z(pad) + (int)square.z * SQUARE + SQUARE / 2));
}

// GAME 800E942C: the crate on a pad's square. Takes the pad and the square's number. Gives the crate, 0 when it is free.
void crate_on_square(CPU* c) {
    const u32 pad = c->r[4];
    const Square square = square_of(c->r[5]);
    c->r[2] = pad_square(square.x, square.y, square.z)(pad);
}

// GAME 800E9AC8: how high a buddy stands on the crates of a pad. Takes the pad and a place over it. Gives the height.
void crate_top(CPU* c) {
    const u32 pad = c->r[4];
    const u32 at_place = c->r[5];
    const u32 x = (u16)((place::x(at_place) - pad::x(pad)) / SQUARE);
    const u32 z = (u16)((place::z(at_place) - pad::z(pad)) / SQUARE);
    // the lowest crate is taken for granted: the count begins at one even where the ground is bare
    u32 crates_high = 1;
    while (crates_high < pad::SIDE && pad_square(x, crates_high, z)(pad)) crates_high++;
    const u32 ground = call_game(c, ENG_GROUND_HEIGHT, at_place);
    c->r[2] = (u32)(s32)(s16)(ground - crates_high * SQUARE);
}

// GAME 800E9C14: is there a blue crate, or a pile with one in it, on this pad? Takes the pad. Gives 1 or 0.
void crate_blue_on_pad(CPU* c) {
    const u32 pad = c->r[4];
    bool blue = false;
    for (u32 i = 0; i < pad::SQUARES && !blue; i++) {
        const u32 crate = pad::squares.at(i)(pad);
        if (crate) blue = (crate::look(crate) & crate::LOOK_COLOURS) == crate::LOOK_BLUE;
    }
    c->r[2] = blue;
}

// GAME 800E9CA0: how many squares of a pad are taken, on all its layers. Takes the pad.
void crate_squares_taken(CPU* c) {
    const u32 pad = c->r[4];
    u32 taken = 0;
    for (u32 i = 0; i < pad::SQUARES; i++)
        if (pad::squares.at(i)(pad)) taken++;
    c->r[2] = taken;
}

// GAME 800EA254: may crates still fall in this zone? Takes the zone. Gives 1 or 0.
void crate_zone_open(CPU* c) {
    const u32 zone = c->r[4];
    c->r[2] = zone_open(zone);
}

// GAME 800EA494: the toy a pile gives. Takes the kind of pile, and its colour for the hidden toys (odd: the second).
// Gives the toy's record.
// Port change inside: a custom level's longer list of toys (battle_toys_more, battle_toy).
void crate_toy(CPU* c) {
    const u32 pile_kind = c->r[4];
    const bool blue = c->r[5] & 1;
    c->r[2] = toy_of_pile(pile_kind, blue);
}

// GAME 800EA4DC: is this toy in the battle, and where? Takes a kind of toy and a number of that kind.
// Gives 0 or 1 for the two hidden toys, 1 plus the kind of pile for the others, -1 when the battle does not have it. So 1
// stands for the second hidden toy and for the first kind of pile alike: the game's own ambiguity, kept as it is.
// Port change inside: a custom level's longer list of toys (battle_toys_more, battle_toy).
void crate_toy_place(CPU* c) {
    const u32 kind = c->r[4];
    const u32 number = c->r[5];
    u32 found = 0xFFFFFFFF;
    for (u32 i = pile_kinds(); i-- > 0;)
        if (is_toy(pile_toy(i), kind, number)) found = i + 1;
    for (u32 i = HIDDEN_TOY_COUNT; i-- > 0;)
        if (is_toy(hidden_toy(i), kind, number)) found = i;
    c->r[2] = found;
}
