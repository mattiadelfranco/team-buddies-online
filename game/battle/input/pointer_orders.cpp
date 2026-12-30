// pointer_orders.cpp - an order that a player gives with the pointer: about the thing the pointer is on or about that place of the
// ground, and to the free Buddy nearest to it, to the one the player chose, or to all.
//
// The orders themselves are the game's. A player's Buddy has a mind too: with the game's own button that mind looks at what is
// before the Buddy, finds what can be asked about it and tells the others (values/minds.txt, states 5 and 38 to 50). With the
// pointer two things differ, what the Buddy looks at (ai_find.cpp) and who goes (ai_team_orders.cpp), and both ask here.
//
// An order comes as one frame of its player's pad, as a pick of a Buddy does (buddy_pick.cpp): all four directions at once, which
// no pad can press, with SELECT and L3; to whom in the four shape buttons, what is there in three more, and the place, to a
// quarter of a square, in the left stick and the two buttons that are left. The right stick stays the aim's (battle_mouse.cpp).
// Every machine takes that frame off the pad at the same moment, and puts in its place what the battle read of that pad the
// last time, so that nothing held is let go. A thing is named by its kind and its place, never by where it is in the memory:
// each machine finds it again, and an order about one that is gone by then does nothing.
#include "input_routines.h"
#include "battle_pads.h"
#include "game/battle/match/battle_program.h"
#include "game/battle/physics/physics.h"
#include "game/recompiled/region.h"

namespace pointer_orders {
namespace {

using pointer_order::Whom;

const u32 BATTLE_STATE = ra(0x800BDF8Cu);            // 1: running
constexpr u32 PLAYERS = 8;
constexpr u16 DPAD = PAD_UP | PAD_RIGHT | PAD_DOWN | PAD_LEFT, MARK = DPAD | PAD_SELECT | PAD_L3;
// In a frame with the mark: to whom, a place in the team's list or one of these two; then what is at the place
constexpr u32 WHOM_SHIFT = 12, TO_NEAREST = 14, TO_ALL = 15;
constexpr u32 ABOUT_SHIFT = 8, ABOUT_BITS = 7;
// The place: nine bits for each of its two numbers, the lowest sixteen of them in the left stick
constexpr u32 PLACE_BITS = 9, PLACE_SHIFT = 16 - PLACE_BITS, HALF_A_STEP = 1u << (PLACE_SHIFT - 1), LOWEST_PLACE = 0x8000;
constexpr u16 PLACE_BIT_16 = PAD_R1, PLACE_BIT_17 = PAD_R3;
// How long an order waits for the Buddy to look, and then for the choice of who goes: the game's orders take a few steps each
constexpr u32 FRAMES_TO_LOOK = 90, FRAMES_TO_CHOOSE = 120;

static_assert(team::UNIT_PLACES <= TO_NEAREST, "the four shape buttons hold no more places");
static_assert(KIND_SCENERY + 1 <= ABOUT_BITS, "three buttons hold no more kinds");

u32 order_of_player(u32 player) { return POINTER_ORDERS + player * pointer_order::SIZE; }

// The order that this Buddy is to give, 0 none: its player gave it while steering this very Buddy, and still does
u32 order_of(u32 buddy) {
    if (unit::control(buddy) != unit::BY_PLAYER) return 0;
    for (u32 player = 0; player < PLAYERS; player++) {
        const u32 order = order_of_player(player);
        if (pointer_order::whom(order) != pointer_order::NO_ONE && pointer_order::giver(order) == buddy) return order;
    }
    return 0;
}

void give_up(u32 order) {
    pointer_order::whom.set(order, pointer_order::NO_ONE);
    pointer_order::frames_left.set(order, 0);
}

bool can_be_about(u32 kind) { return kind == KIND_UNIT || kind == KIND_CRATE || kind == KIND_VEHICLE || kind == KIND_SCENERY; }

// ---------------------------------------------------------------- the frame of the pad
bool brings_order(const PadState& pad) { return (pad.buttons & MARK) == MARK; }

u32 part_of_place(s32 number) { return (u32)(number + (s32)LOWEST_PLACE) >> PLACE_SHIFT & ((1u << PLACE_BITS) - 1); }
s32 number_of_place(u32 part) { return (s32)(part << PLACE_SHIFT | HALF_A_STEP) - (s32)LOWEST_PLACE; }

Order order_in(const PadState& pad) {
    Order order;
    const u32 whom = pad.buttons >> WHOM_SHIFT, about = pad.buttons >> ABOUT_SHIFT & ABOUT_BITS;
    order.whom = whom == TO_ALL ? pointer_order::ALL : whom == TO_NEAREST ? pointer_order::NEAREST : pointer_order::MEMBER;
    order.member = whom;
    order.about_thing = about != 0;
    order.kind = (ThingKind)(about ? about - 1 : 0);
    const u32 place = (pad.buttons & PLACE_BIT_17 ? 1u << 17 : 0) | (pad.buttons & PLACE_BIT_16 ? 1u << 16 : 0) | (u32)pad.ly << 8 | pad.lx;
    order.place = {number_of_place(place >> PLACE_BITS), 0, number_of_place(place & ((1u << PLACE_BITS) - 1))};
    return order;
}

void wait_for(u32 order, const Order& given, u32 giver) {
    pointer_order::whom.set(order, (u8)given.whom);
    pointer_order::member.set(order, (u8)given.member);
    pointer_order::about.set(order, (u8)(given.about_thing ? given.kind + 1 : 0));
    pointer_order::seen.set(order, 0);
    pointer_order::x.set(order, (s16)given.place.x);
    pointer_order::z.set(order, (s16)given.place.z);
    pointer_order::frames_left.set(order, (u16)FRAMES_TO_LOOK);
    pointer_order::giver.set(order, giver);
}

}  // namespace

void put_in_frame(PadState& pad, const Order& order) {
    const u32 whom = order.whom == pointer_order::ALL ? TO_ALL : order.whom == pointer_order::NEAREST ? TO_NEAREST : order.member;
    const u32 about = order.about_thing ? (u32)order.kind + 1 : 0;
    const u32 place = part_of_place(order.place.x) << PLACE_BITS | part_of_place(order.place.z);
    pad.buttons = (u16)(MARK | whom << WHOM_SHIFT | about << ABOUT_SHIFT | (place >> 16 & 1 ? PLACE_BIT_16 : 0) | (place >> 17 ? PLACE_BIT_17 : 0));
    pad.lx = (u8)place;
    pad.ly = (u8)(place >> 8);
}

void apply(AllPads& pads, int frames, u32 (*unit_of_player)(int player)) {
    const bool battle = mem_read32(BATTLE_STATE) == 1 && battle_is_loaded();
    for (u32 player = 0; player < PLAYERS; player++) {
        const u32 order = order_of_player(player);
        if (pointer_order::whom(order) != pointer_order::NO_ONE) {
            const u32 left = pointer_order::frames_left(order);
            if (!battle || left <= (u32)frames) give_up(order);
            else pointer_order::frames_left.set(order, (u16)(left - (u32)frames));
        }
        PadState& pad = pads[player];
        if (!brings_order(pad)) continue;
        const Order given = order_in(pad);
        const PadState last_read = pad_as_last_read(player);
        pad.buttons = last_read.buttons;
        pad.lx = last_read.lx;
        pad.ly = last_read.ly;
        const u32 giver = battle ? unit_of_player((int)player) : 0;
        const bool is_possible = giver && (!given.about_thing || can_be_about(given.kind)) &&
                                 (given.whom != pointer_order::MEMBER || given.member < team::UNIT_PLACES);
        if (is_possible) wait_for(order, given, giver);
    }
}

bool is_waiting(u32 player) { return pointer_order::whom(order_of_player(player)) != pointer_order::NO_ONE; }

Whom waits_for(u32 buddy) {
    const u32 order = order_of(buddy);
    if (!order || pointer_order::seen(order)) return pointer_order::NO_ONE;
    return pointer_order::whom(order) == pointer_order::ALL ? pointer_order::ALL : pointer_order::NEAREST;
}

bool scenery_takes_orders(u32 one) {
    const u32 flags = scenery::flags(one), type = scenery::type(one);
    if (flags & scenery::NO_TARGET) return false;
    if (flags & scenery::BASE) return true;
    // the minds have no order about what answers to be of sort 13 (scenery_life.cpp)
    return type && !(flags & (scenery::ON_SHARED_MAP | scenery::SORT_13)) && !(scenery_type::flags(type) & scenery_type::UNHARMED);
}

u32 thing_at(ThingKind kind, const maths::Vector& place) {
    constexpr s32 REACH = 512, MOST_SECTORS = 4;
    u32 found = 0;
    s64 least = (s64)REACH * REACH + 1;
    for (const u32 the_sector : physics::sectors_within(place, REACH, MOST_SECTORS))
        physics::for_each_in(the_sector, 1u << kind, [&](u32 one) {
            if (kind == KIND_SCENERY && !scenery_takes_orders(one)) return;
            const maths::Vector at = shots::vector_at(one + thing::POSITION);
            const s64 x = at.x - place.x, z = at.z - place.z, distance = x * x + z * z;
            if (distance >= least) return;
            least = distance;
            found = one;
        });
    return found;
}

std::optional<Pointed> look(u32 buddy) {
    const u32 order = order_of(buddy);
    if (!order || pointer_order::seen(order)) return std::nullopt;
    const maths::Vector place = {pointer_order::x(order), 0, pointer_order::z(order)};
    const u32 about = pointer_order::about(order);
    // one for all is over with this: no one is chosen
    if (pointer_order::whom(order) == pointer_order::ALL) give_up(order);
    else {
        pointer_order::seen.set(order, 1);
        pointer_order::frames_left.set(order, (u16)FRAMES_TO_CHOOSE);
    }
    return Pointed{about != 0, about ? thing_at((ThingKind)(about - 1), place) : 0, place};
}

std::optional<Chosen> choose(u32 buddy) {
    const u32 order = order_of(buddy);
    if (!order || !pointer_order::seen(order)) return std::nullopt;
    const Chosen chosen = {(Whom)pointer_order::whom(order), pointer_order::member(order), pointer_order::about(order)};
    give_up(order);
    return chosen;
}

}  // namespace pointer_orders
