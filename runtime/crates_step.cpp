// crates_step.cpp - the rewrite of the crates (crates.h), sixth part: what is done with all the crates of a battle, and the
// places of their list.
//
// Each step of the battle moves every crate in its turn, takes away those that are over, and then sees to what falls from
// the sky: a mission's black crate first, the drop zones' crates after it. A mission may also have a whole pile dropped
// over a pad, crate by crate, and the tutorial asks whether a pile grows as it told the player.
#include "crates.h"
#include "psx.h"
#include <algorithm>

using namespace crates;

namespace {
const u32 LIST = ra(0x8011603Cu);                 // of the crates in the battle (namespace game_list)
const u32 ZONE_COUNT = ra(0x80117790u);           // u16
const u32 ZONE_LIST = ra(0x80117794u);            // the address of the first zone

// A mission's black crate: one is in the battle at a time, and the next falls some steps after it was opened.
const u32 BLACK_DUE = ra(0x80119C08u);            // 1 while one is to fall
const u32 BLACK_WAIT = ra(0x80119C0Cu);           // u16: the steps left before it does
const u32 BLACK_SQUARE_COUNT = ra(0x80119C18u);   // u16: how many squares it may fall on, 0 in a battle without one
const u32 BLACK_SQUARES = ra(0x80119C1Cu);        // the address of those squares, u16 each
const u32 BLACK_CRATE = ra(0x80119C20u);          // -> the one in the battle, 0 none
const u32 BLACK_SHAPES = ra(0x80118B28u);         // the shapes (crate::sides) of two piles: an opened one gives the toy of either

// Routines of the game that are called from here.
const u32 ENG_LIST_TAKE = ra(0x800749C4u);        // (list): the number of a free place, which is in use from now on
const u32 ENG_LIST_GIVE_BACK = ra(0x80074A34u);   // (list, number)
const u32 ENG_EXPLOSION = ra(0x80084868u);        // (which one, place, 0)
const u32 EXPLOSION_OF_CRATE = 10;
const u32 ENG_BODY_MOVE = ra(0x80080EF4u);        // (body, position): its middle is there now
const u32 ENG_FORGET_TOUCHED = ra(0x80076954u);   // (thing, other): the thing no longer notes that it touched the other
const u32 GAME_ORDER_BOX = ra(0x800E4C50u);       // (order, three addresses): 0 when there is no such pile. Called by its
                                                  // address: the pads of 3 x 3 squares answer for it first (big_pad_shape)
const u32 GAME_SPECIAL_CRATES_STEP = ra(0x800EAA9Cu);   // (): the step of the crates that carry a mission's thing

const u32 FREED_WITH_THE_REST = 3;                // for METHOD_END, as the game always asks it

u32 crate_at(u32 place) { return crates_at() + place * crate::SIZE; }

void give(CPU* c, u32 crate) { call_method(c, crate, METHOD_END, FREED_WITH_THE_REST); }

// Takes the crate out of the battle when it is over. Gives whether it was.
bool end_when_over(CPU* c, u32 crate) {
    const u32 flags = crate::flags(crate);
    if (!(flags & crate::OVER)) return false;
    if (flags & crate::WITH_A_BANG) call_game(c, ENG_EXPLOSION, EXPLOSION_OF_CRATE, crate + crate::POSITION, 0);
    give(c, crate);
    return true;
}

// One of the squares at random. The flag that a crate is due is only set where there are some; without any the console
// would take the random number as it is, for it does not stop at a division by zero.
u32 any_black_square(CPU* c) {
    const u32 count = mem_read16(BLACK_SQUARE_COUNT);
    const u32 number = random_number(c);
    return mem_read16(mem_read32(BLACK_SQUARES) + 2 * (count ? number % count : number));
}

// A black crate comes down fast at first, and is a ball to what it meets until it lands.
void drop_black_one(CPU* c) {
    const s16 height = -4000;
    const s16 speed_at_first = 1920;
    const u16 radius = 192;
    const u32 square = any_black_square(c);
    const u32 crate = begin(c, take_place(c), true);
    if (!crate) return;

    make_black(c, crate);
    const Ground middle = middle_of_map_square(square);
    crate::x.set(crate, (s16)middle.x);
    crate::y.set(crate, height);
    crate::z.set(crate, (s16)middle.z);
    crate::speed_y.set(crate, speed_at_first);
    crate::zone.set(crate, 0);
    crate::flags.set(crate, crate::flags(crate) | crate::PARACHUTE);

    const u32 body = crate + crate::BODY;
    call_game(c, ENG_BODY_MOVE, body, crate + crate::POSITION);
    body::shape.set(body, body::BALL);
    body::radius.set(body, radius);
    body::radius_squared.set(body, radius * radius);
    crate::landing_x.set(crate, crate::x(crate));
    crate::landing_z.set(crate, crate::z(crate));
    mem_write32(BLACK_CRATE, crate);
    mem_write32(BLACK_DUE, 0);
}

// While the list is full nothing at all falls, and the zones' clocks stand still too.
void step_of_the_sky(CPU* c) {
    if (game_list::used(LIST) >= crates_most()) return;
    const u32 wait = mem_read16(BLACK_WAIT);
    if (wait) mem_write16(BLACK_WAIT, (u16)(wait - 1));
    else if (mem_read32(BLACK_DUE)) drop_black_one(c);

    const u32 crates_at_a_time = 1;
    for (u32 i = 0; i < mem_read16(ZONE_COUNT); i++)
        zone_step(c, mem_read32(ZONE_LIST) + i * zone::SIZE, crates_at_a_time);
}

// The game keeps each difference in 16 bits. map_sub16: on a map larger than its own they may not fit.
u32 distance_squared(u32 one_place, u32 other_place) {
    const s32 along_x = (s16)map_sub16((u16)position::x(one_place), (u16)position::x(other_place));
    const s32 along_y = (s16)map_sub16((u16)position::y(one_place), (u16)position::y(other_place));
    const s32 along_z = (s16)map_sub16((u16)position::z(one_place), (u16)position::z(other_place));
    return (u32)(along_x * along_x) + (u32)(along_y * along_y) + (u32)(along_z * along_z);
}

// The box of a pile that was ordered. False when there is no such order.
bool box_of_order(CPU* c, u32 order, Box& box) {
    const StackRoom room(c, 24);                  // 16 bytes for the routine, then its three answers of 16 bits
    const u32 wide_at = room.at(16);
    const u32 high_at = room.at(18);
    const u32 deep_at = room.at(20);
    const bool known = call_game(c, GAME_ORDER_BOX, order, wide_at, high_at, deep_at) != 0;
    box.wide = mem_read16(wide_at);
    box.high = mem_read16(high_at);
    box.deep = mem_read16(deep_at);
    return known;
}

// The higher in the pile a crate is to lie, the higher it starts; from the second layer on all start alike.
s32 height_to_fall_from(u32 layer) {
    const s32 lowest = 768;
    const s32 more = std::min((s32)(6250 * layer / 4), 1024);
    return -(lowest + more);
}

// Puts a new crate in the air over a square of the pad. Gives 0 when the battle has no room for it.
u32 crate_over_pad(CPU* c, u32 pad, Square square, bool blue) {
    if (game_list::used(LIST) >= crates_dropped_most()) return 0;
    const u32 crate = begin(c, take_place(c), true);
    if (!crate) return 0;
    if (blue) make_blue(c, crate);

    // the farther from the pad's corner, the faster it goes up first: so they do not all come down at once
    const s32 speed_for_each_square = -640;
    crate::x.set(crate, (s16)(pad::x(pad) + SQUARE / 2 + (s32)square.x * SQUARE));
    crate::y.set(crate, (s16)height_to_fall_from(square.y));
    crate::z.set(crate, (s16)(pad::z(pad) + SQUARE / 2 + (s32)square.z * SQUARE));
    crate::state.set(crate, crate::state(crate) | crate::LOOSE);
    crate::speed_y.set(crate, (s16)((s32)(square.x + square.z) * speed_for_each_square));
    return crate;
}

// From 19 on, the orders' numbers say the same seven piles again and again.
u32 order_in_table(u32 order) {
    const u32 orders = 19;
    const u32 again = 7;
    while (order >= orders) order -= again;
    return order;
}

bool is_order_of_blue_pile(u32 order) {
    const u32 first_blue = 8;
    const u32 red_among_them = 11;
    return order >= first_blue && order != red_among_them;
}

// Drops the crates of a pile over the squares that are still free, from the top layer down and from the far corner to
// the near one. With only_one it stops at the first, and gives it; otherwise it gives 0.
u32 drop_pile(CPU* c, u32 pad, u32 order, bool only_one) {
    Box box;
    if (!box_of_order(c, order, box)) return 0;
    const bool blue = is_order_of_blue_pile(order);
    for (u32 y = box.high; y-- > 0;)
        for (u32 x = box.wide; x-- > 0;)
            for (u32 z = box.deep; z-- > 0;) {
                if (pad::places(pad, square_number(x, y, z))) continue;
                const u32 crate = crate_over_pad(c, pad, {x, y, z}, blue);
                if (crate && only_one) return crate;
            }
    return 0;
}

// Watches where the crates of a pile stand, one after the other: can they still become the box that was ordered?
class PileSoFar {
public:
    explicit PileSoFar(Box ordered) : box(ordered) {}
    // Call it for each crate on the pad. False: this one stands where the pile would not have it.
    bool takes(Square square) {
        const bool is_square = box.wide >= 2 && box.deep >= 2;
        if (!is_square && !in_line(square)) return false;
        return box.high >= 2 || square.y == 0;
    }

private:
    // A pile one crate wide or deep may stand along either side of the pad: the second crate that is not over the first
    // decides, and the others follow it.
    bool in_line(Square square) {
        if (!begun) {
            begun = true;
            first = square;
            return true;
        }
        if (square.x == first.x && square.z == first.z) return true;
        if (box.wide == 1 && box.deep == 1) return false;
        if (!turned) {
            turned = true;
            along_z = square.x == first.x;
        }
        return along_z ? square.x == first.x : square.z == first.z;
    }

    Box box;
    bool begun = false;                           // `first` is known
    bool turned = false;                          // `along_z` is known
    bool along_z = false;
    Square first = {};
};

// Do the crates on a pad fit the pile that was ordered, as far as it has come? With finished they must all be there.
// The tutorial's pads have two squares each way.
bool pad_follows_order(u32 pad, Box box, u32 blue_wanted, bool finished) {
    const u32 side = 2;
    PileSoFar pile(box);
    u32 crates = 0;
    u32 blue_found = 0;
    for (u32 x = 0; x < side; x++)
        for (u32 y = 0; y < side; y++)
            for (u32 z = 0; z < side; z++) {
                const u32 crate = pad::places(pad, square_number(x, y, z));
                if (!crate) continue;
                crates++;
                if ((crate::flags(crate) & crate::COLOURS) == crate::BLUE) {
                    if (!blue_wanted) return false;
                    blue_found = 1;
                }
                if (!pile.takes({x, y, z})) return false;
            }
    if (blue_found != blue_wanted) return false;
    return !finished || crates == box.wide * box.high * box.deep;
}

// Who carried the crate is gone: it flies out of the hands in some direction.
void fly_from_lost_holder(CPU* c, u32 crate) {
    const u32 full_turn = 4096;
    const u32 speed = 30;
    const u32 speed_down = (u32)-60;
    crate::holder.set(crate, 0);
    call_method(c, crate, METHOD_THROW, random_number(c) % full_turn, speed, speed_down);
}
} // namespace

namespace crates {
u32 take_place(CPU* c) {
    if (game_list::used(LIST) >= crates_most()) return 0;
    const s16 place = (s16)call_game(c, ENG_LIST_TAKE, LIST);
    const u32 crate = crate_at((u32)(s32)place);
    crate::place.set(crate, place);
    return crate;
}

void give_back_place(CPU* c, u32 crate) { call_game(c, ENG_LIST_GIVE_BACK, LIST, (u32)(s32)crate::place(crate)); }
} // namespace crates

// GAME 800E4744: takes a free place of the crates' list. Takes nothing. Gives the crate that will be there, 0 when the list
// is full.
// Port changes inside: up to 200 crates with the extended limits (crates_most, crates_at).
void crate_take_place(CPU* c) {
    const u32 crate = take_place(c);
    c->r[2] = crate;
}

// GAME 800E47B0: a crate's place in the list is free again. Takes the crate.
void crate_give_back_place(CPU* c) {
    const u32 crate = c->r[4];
    give_back_place(c, crate);
}

// GAME 800E47D8: a step of the battle for all the crates. Takes nothing.
// Port change inside: the crates are elsewhere with the extended limits (crates_at).
void crate_step_all(CPU* c) {
    u32 place = game_list::first(LIST);
    while (place != game_list::END) {
        const u32 crate = crate_at(place);
        place = game_list::next(LIST, place);     // before the crate can leave the list
        if (end_when_over(c, crate)) continue;
        move(c, crate);
        end_when_over(c, crate);
    }
    step_of_the_sky(c);
    call_game(c, GAME_SPECIAL_CRATES_STEP, 0);
}

// GAME 800E490C: all crates leave the battle. Takes whether they do so at the next step, each with an explosion, or at once,
// and whether a mission's black one stays.
// Port change inside: the crates are elsewhere with the extended limits (crates_at).
void crate_remove_all(CPU* c) {
    const bool with_a_bang = c->r[4] != 0;
    const bool black_stays = c->r[5] != 0;
    u32 place = game_list::first(LIST);
    while (place != game_list::END) {
        const u32 crate = crate_at(place);
        const u32 flags = crate::flags(crate);
        place = game_list::next(LIST, place);
        if ((flags & crate::BLACK) && black_stays) continue;
        if (with_a_bang) crate::flags.set(crate, flags | crate::OVER | crate::WITH_A_BANG);
        else give(c, crate);
    }
}

// GAME 800E49E8: a step of what falls from the sky, a mission's black crate and the drop zones' crates. Takes nothing.
// Port changes inside: maps larger than the game's (MAP_W, MAP_H); up to 200 crates with the extended limits
// (crates_most).
void crate_step_sky(CPU* c) { step_of_the_sky(c); }

// GAME 800E4CA8: the crate nearest to a place. Takes where to write it, the place, and the squares of two distances: only
// crates farther than the first and nearer than the second count, 0 for the second is no end. Gives the square of its
// distance, the greatest number when there is none (and then nothing is written).
// Port changes inside: maps larger than the game's (map_sub16); the crates are elsewhere with the extended limits
// (crates_at).
void crate_nearest(CPU* c) {
    const u32 found_at = c->r[4];
    const u32 from_place = c->r[5];
    const u32 farther_than = c->r[6];
    const u32 nearer_than = c->r[7];
    u32 nearest_distance = 0xFFFFFFFF;
    for (u32 place = game_list::first(LIST); place != game_list::END; place = game_list::next(LIST, place)) {
        const u32 crate = crate_at(place);
        const u32 distance = distance_squared(crate + crate::POSITION, from_place);
        const bool counts = distance > farther_than && (distance < nearer_than || !nearer_than);
        if (counts && distance < nearest_distance) {
            nearest_distance = distance;
            mem_write32(found_at, crate);
        }
    }
    c->r[2] = nearest_distance;
}

// GAME 800E4FA8: a mission's black crate was opened: the next one falls after a while. Takes nothing. Gives the
// shape of the pile whose toy the opened one gives, one of two at random.
void crate_black_opened(CPU* c) {
    const u16 steps_to_the_next = 125;
    if (mem_read16(BLACK_SQUARE_COUNT)) mem_write32(BLACK_DUE, 1);
    mem_write16(BLACK_WAIT, steps_to_the_next);
    mem_write32(BLACK_CRATE, 0);
    const u32 which = random_number(c) & 1;
    c->r[2] = mem_read32(BLACK_SHAPES + 4 * which);
}

// GAME 800E500C: drops the crates of a pile over a pad. Takes the pad, the order's number, and whether to drop only the first
// crate there is a free square for. Gives that crate, 0 when it was not asked for or there is none.
// Port change inside: up to 195 crates with the extended limits (crates_dropped_most).
void crate_drop_pile(CPU* c) {
    const u32 pad = c->r[4];
    const u32 order = order_in_table(c->r[5]);
    const bool only_one = c->r[6] != 0;
    c->r[2] = drop_pile(c, pad, order, only_one);
}

// GAME 800E85F8: a thing of the battle that this crate is linked to is gone. Takes the crate and the thing.
// The game also looks for a place beside a lost holder here, and then makes no use of it: that is left out.
void crate_thing_gone(CPU* c) {
    const u32 crate = c->r[4];
    const u32 gone = c->r[5];
    if (gone == crate::holder(crate)) fly_from_lost_holder(c, crate);
    else if (gone == crate::vehicle(crate)) out_of_vehicle(c, crate);
    call_game(c, ENG_FORGET_TOUCHED, crate, gone);
}

// GAME 800E94C4: does a pad hold the pile the tutorial asked for, or the beginning of it? Takes the pad, the order's number,
// 1 when there must be a blue crate in it and 0 when there must be none, and whether it must be finished. Gives 1 or 0.
void crate_pad_follows_order(CPU* c) {
    const u32 pad = c->r[4];
    const u32 order = c->r[5] & 0xFFFF;
    const u32 blue_wanted = c->r[6];
    const bool finished = c->r[7] != 0;
    Box box;
    box_of_order(c, order, box);
    c->r[2] = pad_follows_order(pad, box, blue_wanted, finished);
}

// GAME 800EA0C8: a crate that a drop zone is linked to is gone: one less lies there. Takes the zone and the crate.
void crate_zone_lost_one(CPU* c) {
    const u32 zone = c->r[4];
    const u32 crate = c->r[5];
    const u32 colour = crate::flags(crate) & crate::BLUE ? 1 : 0;
    zone::waiting.set(zone, colour, (u16)(zone::waiting(zone, colour) - 1));
}

// What the game asks of any thing, and crates, pads and drop zones always answer alike. None takes anything.

// GAME 800E68F4: a crate's kind.
void crate_kind(CPU* c) { c->r[2] = KIND_CRATE; }

// GAME 800E68FC: a crate's sort, as the computer's teams sort things.
void crate_sort(CPU* c) { c->r[2] = thing::CRATE; }

// GAME 800E8C1C: a crate says no.
void crate_says_no(CPU* c) { c->r[2] = 0; }

// GAME 800E9C04: a pad's kind.
void crate_pad_kind(CPU* c) { c->r[2] = KIND_PAD; }

// GAME 800E9C0C: a pad's sort.
void crate_pad_sort(CPU* c) { c->r[2] = thing::PAD; }

// GAME 800E9D28: a pad says no.
void crate_pad_says_no(CPU* c) { c->r[2] = 0; }
