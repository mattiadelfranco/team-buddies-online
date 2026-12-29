// ai_pad.cpp - how the computer's Buddies pile crates on their team's pad (ai.h).
//
// A team builds one item at a time, and the item says how wide, high and deep its pile is. A Buddy with a crate asks which
// square to fill and from where. The pads here are the game's, of 2 x 2 squares; those of 3 x 3 are the port's own
// (big_pad_ai.cpp), which answers before these do.
#include "game/data/mind_numbers.h"
#include "ai.h"
#include <iterator>

namespace ai {
namespace {

namespace routine {
constexpr u32 PILE_OF_ITEM = ra(0x800E4C50u);       // item, where to write u16 how wide, high and deep its pile is
constexpr u32 SQUARE_MIDDLE = ra(0x800E939Cu);      // pad, where to write it, which square
constexpr u32 GROUND_HEIGHT = ra(0x800AB6B0u);      // place
constexpr u32 NEW_EFFECT = ra(0x80084314u);         // (): the record of a new effect, 0 when there are too many
constexpr u32 SHOW_ICON = ra(0x80086228u);          // effect, place, 0, how it moves; size, icon, colour, 0
}

constexpr u32 TOYS_OF_PILES = ra(0x8011A328u);      // -> the toy each item gives, from item 1 on
constexpr s32 SQUARE = 256, HALF_SQUARE = SQUARE / 2;
constexpr u32 NO_SQUARE = ~0u;

// ------------------------------------------------------------------ the pile of an item
struct Pile {
    u32 width, height, depth;                       // in crates: along x, up, along z
};

Pile pile_to_build(CPU* c, u32 of_team) {
    const u32 WIDTH = 0, HEIGHT = 2, DEPTH = 4;
    const StackRoom room(c, position::SIZE);
    const u32 item = team::build_item(of_team) & 0xFFFF;
    call_game(c, routine::PILE_OF_ITEM, item, room.address() + WIDTH, room.address() + HEIGHT, room.address() + DEPTH);
    return {mem_read16(room.address() + WIDTH), mem_read16(room.address() + HEIGHT), mem_read16(room.address() + DEPTH)};
}

u32 square_number(u32 x, u32 z, u32 layer) { return x + pad::SIDE * z + pad::LAYER * layer; }
bool is_filled(u32 its_pad, u32 x, u32 z, u32 layer) { return pad::places(its_pad, square_number(x, z, layer)) != 0; }

// An empty square of the pile's top layer, 0 to 26; NO_SQUARE: none is left. The one it gave last time only if it is the only one
u32 empty_square(u32 of_team, const Pile& pile) {
    const u32 its_pad = team::pad(of_team);
    const u32 given_last = team::empty_square(of_team);
    u32 found = NO_SQUARE;
    for (u32 x = 0; x < pile.width; x++) {
        for (u32 z = 0; z < pile.depth; z++) {
            if (is_filled(its_pad, x, z, pile.height - 1)) continue;
            found = square_number(x, z, pile.height - 1);
            if (found != given_last) return found;
        }
    }
    return found;
}

// ENG 80079260: the number of a square of the team's pad (pad::places) where a crate is missing, which the team keeps too;
// NO_SQUARE: none, or no pad
u32 missing_square(CPU* c, u32 of_team) {
    if (!team::pad(of_team)) return NO_SQUARE;
    const u32 found = empty_square(of_team, pile_to_build(c, of_team));
    team::empty_square.set(of_team, found);
    return found;
}

// ------------------------------------------------------------------ where to stand
// There are eight places to put a crate from, two on each side of the pad, one before each square:
//
//            0   1               x goes to the right, z down
//        4  [0,0][1,0]  6
//        5  [0,1][1,1]  7
//            2   3
//
// The one opposite to a place has the number with 2 more or less. Bit n of a set of them is place n.
constexpr u32 PLACES = 8, ALL_PLACES = 0xFF;
constexpr u32 ON_SIDE_OF_X = 4, ON_FAR_SIDE = 2, SECOND_OF_SIDE = 1;    // the bits of a place's number

constexpr u32 place_bit(u32 number) { return 1u << number; }
constexpr u32 above(u32 x) { return place_bit(x); }
constexpr u32 below(u32 x) { return place_bit(ON_FAR_SIDE + x); }
constexpr u32 left_of(u32 z) { return place_bit(ON_SIDE_OF_X + z); }
constexpr u32 right_of(u32 z) { return place_bit(ON_SIDE_OF_X + ON_FAR_SIDE + z); }
constexpr u32 before_column(u32 x) { return above(x) | below(x); }
constexpr u32 before_row(u32 z) { return left_of(z) | right_of(z); }
constexpr u32 before_square(u32 x, u32 z) {         // the two that face that square across no other
    return (z == 0 ? above(x) : below(x)) | (x == 0 ? left_of(z) : right_of(z));
}

// A pile one crate high: a place whose first square has its crate is of no use
u32 places_for_one_layer(u32 its_pad) {
    u32 useful = ALL_PLACES;
    for (u32 z = 0; z < 2; z++)
        for (u32 x = 0; x < 2; x++)
            if (is_filled(its_pad, x, z, 0)) useful &= ~before_square(x, z);
    return useful;
}

// A higher one, two crates wide: from a place the crate can go on either square of the line before it, as long as one of
// the two is empty in the second layer. With only one row the line along z is that one square.
u32 places_for_more_layers(u32 its_pad, u32 depth) {
    const u32 LAYER = 1;
    const bool two_rows = depth == 2;
    u32 useful = ALL_PLACES;
    for (u32 z = 0; two_rows && z < 2; z++)
        if (is_filled(its_pad, 0, z, LAYER) && is_filled(its_pad, 1, z, LAYER)) useful &= ~before_row(z);
    for (u32 x = 0; x < 2; x++)
        if (is_filled(its_pad, x, 0, LAYER) && (!two_rows || is_filled(its_pad, x, 1, LAYER))) useful &= ~before_column(x);
    return useful;
}

u32 only_if_both(u32 useful, u32 two_places) { return (useful & two_places) == two_places ? useful : useful & ~two_places; }

// A pile only one crate wide, or deep: no place before the squares it does not use, and those at its two ends only together
u32 places_for_a_thin_pile(u32 useful, const Pile& pile) {
    if (pile.width == 1) {
        useful &= ~before_column(1);
        useful = only_if_both(useful, before_row(0));
        useful = only_if_both(useful, before_row(1));
    }
    if (pile.depth == 1) {
        useful &= ~before_row(1);
        useful = only_if_both(useful, before_column(0));
        useful = only_if_both(useful, before_column(1));
    }
    return useful;
}

// Crates that lie on the squares beside a high thin pile are in the way
u32 places_past_other_crates(u32 useful, u32 its_pad, const Pile& pile) {
    const bool is_high = pile.height >= 2, is_thin = pile.width < 2 || pile.depth < 2;
    if (!is_high || !is_thin) return useful;
    if (pile.depth == 1 && is_filled(its_pad, 0, 1, 0)) useful &= ~before_square(0, 1);
    if (pile.width == 1 && is_filled(its_pad, 1, 0, 0)) useful &= ~before_square(1, 0);
    if (is_filled(its_pad, 1, 1, 0)) useful &= ~before_square(1, 1);
    return useful;
}

u32 useful_places(u32 its_pad, const Pile& pile) {
    u32 useful = ALL_PLACES;
    if (pile.height == 1) useful = places_for_one_layer(its_pad);
    else if (pile.width == 2) useful = places_for_more_layers(its_pad, pile.depth);
    return places_past_other_crates(places_for_a_thin_pile(useful, pile), its_pad, pile);
}

// The places in the order to try them, the nearest first, by where the Buddy is from the middle of the pad: which way it is
// further, then on which side. A fault of the game's: from one of the eight ways it never tries place 0, the last one.
constexpr u32 NOT_TRIED = PLACES;
struct Order {
    u32 places[PLACES];
};
const Order& order_to_try(s32 x, s32 z) {
    static const Order k_from_above_or_below[2][2] = { // [it is on the right][it is above]
        {{{2, 3, 5, 4, 7, 6, 0, 1}}, {{0, 1, 4, 5, 6, 7, 2, 3}}},
        {{{3, 2, 7, 6, 5, 4, 1, NOT_TRIED}}, {{1, 0, 6, 7, 4, 5, 3, 2}}},
    };
    static const Order k_from_a_side[2][2] = {
        {{{5, 4, 2, 3, 0, 1, 7, 6}}, {{4, 5, 0, 1, 2, 3, 6, 7}}},
        {{{7, 6, 3, 2, 1, 0, 5, 4}}, {{6, 7, 1, 0, 3, 2, 4, 5}}},
    };
    const bool on_the_right = x >= 0, is_above = z < 0;
    return size_of(x) < size_of(z) ? k_from_above_or_below[on_the_right][is_above] : k_from_a_side[on_the_right][is_above];
}

u32 best_place(u32 its_pad, const Pile& pile, u32 buddy) {
    const s32 x = position::x(buddy + unit::POSITION) - SQUARE - pad::x(its_pad);
    const s32 z = position::z(buddy + unit::POSITION) - SQUARE - pad::z(its_pad);
    const u32 useful = useful_places(its_pad, pile);
    for (const u32 place : order_to_try(x, z).places)
        if (place != NOT_TRIED && useful & place_bit(place)) return place;
    return NO_SQUARE;
}

// ------------------------------------------------------------------ what to do there
struct Square {
    u32 x, z;
};

// The first square before a place, across the pile's edge
Square square_before(u32 place, const Pile& pile) {
    const u32 along = place & SECOND_OF_SIDE;
    if (place & ON_SIDE_OF_X) return {place & ON_FAR_SIDE ? pile.width - 1 : 0, along};
    return {along, place & ON_FAR_SIDE ? pile.depth - 1 : 0};
}

// The middle of a square as it would be there, just off the pile
void write_standing_place(u32 to, u32 its_pad, u32 place, const Pile& pile) {
    const s32 along = place & SECOND_OF_SIDE ? SQUARE : 0;
    const bool is_side_of_x = place & ON_SIDE_OF_X;
    const s32 beyond = (s32)(is_side_of_x ? pile.width : pile.depth) * SQUARE;
    const s32 off = place & ON_FAR_SIDE ? beyond : -SQUARE;
    const s32 corner_x = pad::x(its_pad) + HALF_SQUARE, corner_z = pad::z(its_pad) + HALF_SQUARE;
    write_place(to, corner_x + (is_side_of_x ? off : along), 0, corner_z + (is_side_of_x ? along : off));
    position::half_6.set(to, 0); // no one reads it: the game copied along what lay there
}

Square the_one_behind(Square front, u32 place) {
    if (place & ON_SIDE_OF_X) return {1 - front.x, front.z};
    return {front.x, 1 - front.z};
}

// Two layers high, with the square before it full up to the second: the crate goes over that one to the square behind
void tell_mind(CPU* c, u32 of_mind, u32 its_pad, u32 place, const Pile& pile) {
    const Square front = square_before(place, pile);
    const bool goes_over = pile.height == 2 && is_filled(its_pad, front.x, front.z, 1);
    const Square filled = goes_over ? the_one_behind(front, place) : front;
    mind::pad_square.set(of_mind, square_number(front.x, front.z, goes_over ? 2 : pile.height - 1));
    mind::pad_place.set(of_mind, square_number(filled.x, filled.z, pile.height - 1));

    const StackRoom room(c, position::SIZE);
    write_standing_place(room.address(), its_pad, place, pile);
    position::y.set(room.address(), (s16)call_game(c, routine::GROUND_HEIGHT, room.address()));
    set_point(of_mind, room.address());
}

// ENG 80079370: tells a unit's mind which square to fill, and from where
void choose_square(CPU* c, u32 of_team, u32 buddy, u32 of_mind) {
    const u32 its_pad = team::pad(of_team);
    if (!its_pad) return mind::pad_square.set(of_mind, NO_SQUARE);
    const Pile pile = pile_to_build(c, of_team);
    const u32 place = best_place(its_pad, pile, buddy);
    if (place == NO_SQUARE) mind::pad_square.set(of_mind, NO_SQUARE);
    else tell_mind(c, of_mind, its_pad, place, pile);
}

// ------------------------------------------------------------------ the next item
// The icon of what it will give rises over the pile
void show_item(CPU* c, u32 of_team) {
    const u32 PAD_MIDDLE = 4, RISING = 11, SIZE = 512, GREY = 0x808080;
    const u32 toy_of_item = word_at(TOYS_OF_PILES, team::build_item(of_team) - 1);
    const s32 height = (s32)pile_to_build(c, of_team).height * SQUARE;
    const StackRoom room(c, position::SIZE);
    const u32 place = room.address();
    call_game(c, routine::SQUARE_MIDDLE, team::pad(of_team), place, PAD_MIDDLE);
    position::y.set(place, (s16)((s32)call_game(c, routine::GROUND_HEIGHT, place) - height));
    position::half_6.set(place, 0);
    const u32 effect = call_game(c, routine::NEW_EFFECT);
    call_game(c, routine::SHOW_ICON, {effect, place, 0, RISING, SIZE, (u32)toy::icon(toy_of_item), GREY, 0u});
}

// 0: none, as after the port's own items, the piles of a pad of 3 x 3
s8 item_after(u32 item) {
    const auto& after = mind_numbers().item_after;
    return item < std::size(after) ? after[item] : 0;
}

} // namespace

// ENG 80079BB8
void build_next_item(CPU* c, u32 of_team, u32 buddy) {
    const u32 STEPS_UNTIL_IT_SAYS = 50;
    const s8 next = item_after(team::build_item(of_team));
    team::build_item.set(of_team, (u32)(s32)next);
    team::captain.set(of_team, next ? buddy : 0);
    if (!next || pad::off(team::pad(of_team))) return;
    show_item(c, of_team);
    team::builder.set(of_team, buddy);
    unit::tell_toy_steps.set(buddy, STEPS_UNTIL_IT_SAYS);
}

} // namespace ai

// ------------------------------------------------------------------ still called by their addresses (recomp/ai.inc)
using namespace ai;

u32 ai_empty_square(CPU* c) { return missing_square(c, c->r[4]); }              // ENG 80079260
void ai_choose_square(CPU* c) { choose_square(c, c->r[4], c->r[5], c->r[6]); }  // ENG 80079370
void ai_build_next_item(CPU* c) { build_next_item(c, c->r[4], c->r[5]); }       // ENG 80079BB8
