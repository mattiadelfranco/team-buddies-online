// crates_read.cpp - the rewrite of the crates (crates.h), first part: the routines that only answer a question, and the
// two that change the squares of a pad.
//
// The lines at the end are for whoever still calls them as the game's code does: the arguments in the registers r4 to r7,
// the answer in r2.
#include "crates.h"
#include "game/battle/ai/ai_routines.h"
#include "game/battle/map/map_size_routines.h"
#include "game/battle/memory/pad_table.h"
#include "game/data/crate_numbers.h"
#include "game/console/psx.h"
#include "game/recompiled/region.h"
#include <iterator>

using namespace crates;

namespace {
const u32 LIST = ra(0x8011603Cu);                 // of the crates in the battle (namespace game_list); they are at crates_at()
const u32 ZONE_COUNT = ra(0x80117790u);           // u16
const u32 ZONE_LIST = ra(0x80117794u);            // the address of the first zone
const u32 STEP_NOW = ra(0x800BDF98u);             // the battle's steps so far
const u32 PILE_TOYS = ra(0x80117E94u);            // the toy of each kind of pile in this battle
const u32 GAME_PILE_KINDS = 18;
const u32 HIDDEN_TOYS = ra(0x8011A320u);          // the two toys a map hides, which no pile gives
const u32 HIDDEN_TOY_COUNT = 2;

// Routines of the game that are called from here.
const u32 ENG_GROUND_HEIGHT = ra(0x800A91BCu);    // (a place): the ground's height there
const u32 ENG_FIRST_AHEAD = ra(0x8005A480u);      // (who looks, how far ...): the first thing in front of it, 0 none
const u32 ENG_PLACE_IN_BODY = ra(0x800808ACu);    // (a body, a place, 1): a bit for each axis along which the place is within the body

// The game numbers a pad's squares along x, then z, then up. A mistake of the game's, kept: a computer's buddy may ask for a
// number below 0. What the game works out then does not fit the byte it has for each of the three, and they run into each
// other: a square far off the pad, but always the same one.
Square square_of(u32 number) {
    constexpr u32 LOW_16_BITS = 0xFFFF, BYTE = 0xFF;
    const u32 y = number / pad::LAYER & LOW_16_BITS;
    const u32 in_layer = number - y * pad::LAYER;
    const u32 z = in_layer / pad::SIDE & LOW_16_BITS;
    const u32 x = in_layer - z * pad::SIDE;
    const u32 together = x | y << 8 | z << 16;
    Square square;
    square.x = together & BYTE;
    square.y = together >> 8 & BYTE;
    square.z = together >> 16 & BYTE;
    return square;
}

// The square of the distance on the ground. The game keeps each difference in 16 bits. map_sub16: on a map larger than its
// own they may not fit.
u32 ground_distance_squared(u32 one_place, u32 other_place) {
    const s32 along_x = (s16)map_sub16((u16)position::x(one_place), (u16)position::x(other_place));
    const s32 along_z = (s16)map_sub16((u16)position::z(one_place), (u16)position::z(other_place));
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

u32 sides_of(Box box) { return box.wide | box.high << 2 | box.deep << 4; }

u32 square_number(u32 x, u32 y, u32 z) { return x + pad::SIDE * z + pad::LAYER * y; }

u32 pad_record(u32 number) {
    if (number == crate::NO_PAD) return 0;
    return pad_at(number);
}

u32 pad_of(u32 crate) { return pad_record(crate::on_pad(crate)); }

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
                pad::places.set(pad, square_number(x, y, z), content);
}

void pad_leave(u32 crate) {
    pad_fill(pad_at(crate::on_pad(crate)), crate, 0);
    crate::on_pad.set(crate, crate::NO_PAD);
    crate::flags.set(crate, crate::flags(crate) & ~(crate::PUT_ON_PAD | crate::REFUSED));
}

bool zone_open(u32 zone) {
    if (zone::closed(zone)) return false;
    const s32 now = (s32)mem_read32(STEP_NOW);
    for (u32 colour = 0; colour < zone::COLOURS; colour++) {
        const s32 end = zone::to(zone, colour);
        const bool begun = zone::from(zone, colour) < now;
        const bool over = end >= 0 && end <= now;
        if (begun && !over && zone::most(zone, colour)) return true;
    }
    return false;
}

// A kind past the last pile is a hidden toy, and the colour then says which of the two. The game also lets -1 through,
// which reads the word before the piles' toys: the second hidden toy.
// Port change inside: a custom level's longer list of toys (battle_toys_more, battle_toy).
u32 toy_of_pile(u32 pile_kind, bool blue) {
    const bool is_pile = pile_kind + 1 <= pile_kinds();
    return is_pile ? pile_toy(pile_kind) : hidden_toy(blue);
}

// A number that is none of a black crate's toys gives the first pile's
u32 pile_of_black(u32 toy) {
    const auto& piles = crate_numbers().pile_of_black;
    return toy < std::size(piles) ? piles[toy] : 0;
}

// The pads of 3 x 3 squares have orders of their own (big_pad_sides).
Box box_of_order(u32 order) {
    Box box;
    return big_pad_sides(order, box.wide, box.high, box.deep) ? box : box_of(crate_numbers().sides_of_item[order]);
}

// Port change inside: maps larger than the game's (map_sub16).
u32 nearest_zone(u32 found_place, u32 from_place) {
    const u32 count = mem_read16(ZONE_COUNT);
    const u32 first_zone = mem_read32(ZONE_LIST);
    u32 nearest = 0;
    u32 nearest_distance = 0xFFFFFFFF;
    for (u32 i = 0; i < count; i++) {
        const u32 zone = first_zone + i * zone::SIZE;
        const u32 waiting = zone::waiting(zone, 0) + zone::waiting(zone, 1);
        if (!waiting || !zone_open(zone)) continue;
        const u32 distance = ground_distance_squared(from_place, zone + zone::POSITION);
        if (distance < nearest_distance) {
            nearest_distance = distance;
            nearest = zone;
        }
    }
    if (nearest)
        for (u32 i = 0; i < position::SIZE; i += 4)
            mem_write32(found_place + i, mem_read32(nearest + zone::POSITION + i));
    return nearest;
}

u32 count_loose() {
    u32 loose = 0;
    for (u32 number = game_list::first(LIST); number != game_list::END; number = game_list::next(LIST, number)) {
        const u32 crate = crates_at() + number * crate::SIZE;
        const bool on_pad = crate::on_pad(crate) != crate::NO_PAD;
        const bool taken = crate::state(crate) & (crate::CARRIED | crate::IN_VEHICLE);
        if (!on_pad && !taken) loose++;
    }
    return loose;
}

void write_size(u32 crate, u32 size_at, bool half) {
    const Box box = box_of(crate::sides(crate));
    const int square = half ? SQUARE / 2 : SQUARE;
    position::x.set(size_at, (s16)(box.wide * square));
    position::y.set(size_at, (s16)(box.high * square));
    position::z.set(size_at, (s16)(box.deep * square));
}

// Also when what is first stands over the crate, seen from above.
bool is_first_ahead(CPU* c, u32 crate, u32 buddy) {
    const u32 HOW_FAR = 640;
    const u32 HOW_WIDE = 900;
    const u32 LOOK_FOR = 2;                          // the kinds of things that count
    const u32 OVER_IT = 1 | 4;                       // within the body along x, and along z (2 would be its height)

    const u32 first = call_game(c, ENG_FIRST_AHEAD, {buddy, HOW_FAR, 0, HOW_WIDE, LOOK_FOR, 0, 0});

    bool meets_it = false;
    if (first == crate) {
        meets_it = first && unit::touched(buddy) == crate;
    } else if (first) {
        const u32 bits = call_game(c, ENG_PLACE_IN_BODY, crate + crate::BODY, first + crate::POSITION, 1);
        meets_it = (bits & OVER_IT) == OVER_IT;
    }
    return meets_it;
}

void square_middle(u32 pad, u32 middle, u32 number) {
    const Square square = square_of(number);
    position::y.set(middle, 0);
    position::x.set(middle, (s16)(pad::x(pad) + (int)square.x * SQUARE + SQUARE / 2));
    position::z.set(middle, (s16)(pad::z(pad) + (int)square.z * SQUARE + SQUARE / 2));
}

u32 on_square(u32 pad, u32 number) {
    const Square square = square_of(number);
    return pad::places(pad, square_number(square.x, square.y, square.z));
}

s16 top_of_pad(CPU* c, u32 pad, u32 at_place) {
    const u32 x = (u16)((position::x(at_place) - pad::x(pad)) / SQUARE);
    const u32 z = (u16)((position::z(at_place) - pad::z(pad)) / SQUARE);
    // the lowest crate is taken for granted: the count begins at one even where the ground is bare
    u32 crates_high = 1;
    while (crates_high < pad::SIDE && pad::places(pad, square_number(x, crates_high, z))) crates_high++;
    const u32 ground = call_game(c, ENG_GROUND_HEIGHT, at_place);
    return (s16)(ground - crates_high * SQUARE);
}

bool blue_on_pad(u32 pad) {
    bool blue = false;
    for (u32 i = 0; i < pad::SQUARES && !blue; i++) {
        const u32 crate = pad::places(pad, i);
        if (crate) blue = (crate::flags(crate) & crate::COLOURS) == crate::BLUE;
    }
    return blue;
}

u32 squares_taken(u32 pad) {
    u32 taken = 0;
    for (u32 i = 0; i < pad::SQUARES; i++)
        if (pad::places(pad, i)) taken++;
    return taken;
}

// So 1 stands for the second hidden toy and for the first kind of pile alike: the game's own ambiguity, kept as it is.
// Port change inside: a custom level's longer list of toys (battle_toys_more, battle_toy).
u32 toy_place(u32 kind, u32 number) {
    u32 found = NOT_IN_BATTLE;
    for (u32 i = pile_kinds(); i-- > 0;)
        if (is_toy(pile_toy(i), kind, number)) found = i + 1;
    for (u32 i = HIDDEN_TOY_COUNT; i-- > 0;)
        if (is_toy(hidden_toy(i), kind, number)) found = i;
    return found;
}
} // namespace crates

// ---------------------------------------------------------------- still called by their addresses (recomp/crates.inc)
// GAME 800E4C50 (an order's number, where to write the width, the height and the depth): it answers in three places
u32 crate_order_box(CPU* c) {
    const Box box = box_of_order(c->r[4] & 0xFFFF);
    mem_write16(c->r[5], (u16)box.wide);
    mem_write16(c->r[6], (u16)box.high);
    mem_write16(c->r[7], (u16)box.deep);
    return sides_of(box);
}
u32 crate_zone_nearest(CPU* c) { return nearest_zone(c->r[4], c->r[5]); }      // GAME 800E4DC8
u32 crate_count_loose(CPU*) { return count_loose(); }                          // GAME 800E4F14
void crate_pad_leave(CPU* c) { pad_leave(c->r[4]); }                           // GAME 800E5D60
void crate_pad_fill(CPU* c) { pad_fill(c->r[4], c->r[5], c->r[6]); }           // GAME 800E5DD4
void crate_size(CPU* c) { write_size(c->r[4], c->r[5], c->r[6] != 0); }        // GAME 800E8B94
u32 crate_pad_of(CPU* c) { return pad_of(c->r[4]); }                           // GAME 800E91B0
u32 crate_first_ahead(CPU* c) { return is_first_ahead(c, c->r[4], c->r[5]); }  // GAME 800E91EC
void crate_square_middle(CPU* c) { square_middle(c->r[4], c->r[5], c->r[6]); } // GAME 800E939C
u32 crate_on_square(CPU* c) { return on_square(c->r[4], c->r[5]); }            // GAME 800E942C
u32 crate_top(CPU* c) { return (u32)(s32)top_of_pad(c, c->r[4], c->r[5]); }    // GAME 800E9AC8
u32 crate_blue_on_pad(CPU* c) { return blue_on_pad(c->r[4]); }                 // GAME 800E9C14
u32 crate_squares_taken(CPU* c) { return squares_taken(c->r[4]); }             // GAME 800E9CA0
u32 crate_zone_open(CPU* c) { return zone_open(c->r[4]); }                     // GAME 800EA254
u32 crate_toy(CPU* c) { return toy_of_pile(c->r[4], c->r[5] & 1); }            // GAME 800EA494
u32 crate_toy_place(CPU* c) { return toy_place(c->r[4], c->r[5]); }            // GAME 800EA4DC
