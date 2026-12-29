// crates_step.cpp - the rewrite of the crates (crates.h), seventh part: what is done with all the crates of a battle, and the
// places of their list.
//
// Each step of the battle moves every crate in its turn, takes away those that are over, and then sees to what falls from
// the sky: a mission's black crate first, the drop zones' crates after it. A mission may also have a whole pile dropped
// over a pad, crate by crate.
#include "crates.h"
#include "game/battle/map/map_size_routines.h"
#include "game/console/psx.h"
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
const u32 BLACK_SHAPES = ra(0x80118B28u);         // two shapes (crate::sides): an opened one gives that pile's toy

// Routines of the game that are called from here.
const u32 ENG_LIST_TAKE = ra(0x800749C4u);        // (list): the number of a free place, which is in use from now on
const u32 ENG_LIST_GIVE_BACK = ra(0x80074A34u);   // (list, number)
const u32 ENG_EXPLOSION = ra(0x80084868u);        // (which one, place, 0)
const u32 EXPLOSION_OF_CRATE = 10;
const u32 ENG_BODY_MOVE = ra(0x80080EF4u);        // (body, position): its middle is there now
const u32 ENG_FORGET_TOUCHED = ra(0x80076954u);   // (thing, other): the thing no longer notes that it touched the other
const u32 GAME_SPECIAL_CRATES_STEP = ra(0x800EAA9Cu);   // (): the step of the crates that carry a mission's thing

const u32 FREED_WITH_THE_REST = 3;                // for METHOD_END, as the game always asks it

u32 crate_at(u32 place) { return crates_at() + place * crate::SIZE; }

void give(CPU* c, u32 crate) { call_own(c, crate, METHOD_END, FREED_WITH_THE_REST); }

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
u32 any_black_square() {
    const u32 count = mem_read16(BLACK_SQUARE_COUNT);
    const u32 number = random_number();
    return mem_read16(mem_read32(BLACK_SQUARES) + 2 * (count ? number % count : number));
}

// A black crate comes down fast at first, and is a ball to what it meets until it lands.
void drop_black_one(CPU* c) {
    const s16 height = -4000;
    const s16 speed_at_first = 1920;
    const u16 radius = 192;
    const u32 square = any_black_square();
    const u32 crate = begin(c, take_place(c), true);
    if (!crate) return;

    make_black(crate);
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
// Port changes inside: maps larger than the game's (MAP_W, MAP_H); up to 200 crates with the extended limits
// (crates_most).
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
    if (blue) make_blue(crate);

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

// Who carried the crate is gone: it flies out of the hands in some direction.
void fly_from_lost_holder(CPU* c, u32 crate) {
    const u32 full_turn = 4096;
    const u32 speed = 30;
    const u32 speed_down = (u32)-60;
    crate::holder.set(crate, 0);
    call_own(c, crate, METHOD_THROW, random_number() % full_turn, speed, speed_down);
}
} // namespace

namespace crates {
// Port changes inside: up to 200 crates with the extended limits (crates_most, crates_at).
u32 take_place(CPU* c) {
    if (game_list::used(LIST) >= crates_most()) return 0;
    const s16 place = (s16)call_game(c, ENG_LIST_TAKE, LIST);
    const u32 crate = crate_at((u32)(s32)place);
    crate::place.set(crate, place);
    return crate;
}

void give_back_place(CPU* c, u32 crate) { call_game(c, ENG_LIST_GIVE_BACK, LIST, (u32)(s32)crate::place(crate)); }

// Port change inside: the crates are elsewhere with the extended limits (crates_at).
void step_all(CPU* c) {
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

// Port change inside: the crates are elsewhere with the extended limits (crates_at).
void remove_all(CPU* c, bool with_a_bang, bool black_stays) {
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

// Port changes inside: maps larger than the game's (map_sub16); the crates are elsewhere with the extended limits
// (crates_at).
u32 nearest_crate(u32 found_at, u32 from_place, u32 farther_than, u32 nearer_than) {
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
    return nearest_distance;
}

u32 black_opened() {
    const u16 steps_to_the_next = 125;
    if (mem_read16(BLACK_SQUARE_COUNT)) mem_write32(BLACK_DUE, 1);
    mem_write16(BLACK_WAIT, steps_to_the_next);
    mem_write32(BLACK_CRATE, 0);
    const u32 which = random_number() & 1;
    return mem_read32(BLACK_SHAPES + 4 * which);
}

// Over the squares that are still free, from the top layer down and from the far corner to the near one.
// Port change inside: up to 195 crates with the extended limits (crates_dropped_most).
u32 drop_pile(CPU* c, u32 pad, u32 order, bool only_one) {
    order = order_in_table(order);
    const Box box = box_of_order(order);
    if (!box.wide) return 0;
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

// The game also looks for a place beside a lost holder here, and then makes no use of it: that is left out.
void thing_gone(CPU* c, u32 crate, u32 gone) {
    if (gone == crate::holder(crate)) fly_from_lost_holder(c, crate);
    else if (gone == crate::vehicle(crate)) out_of_vehicle(c, crate);
    call_game(c, ENG_FORGET_TOUCHED, crate, gone);
}

void zone_lost_one(u32 zone, u32 crate) {
    const u32 colour = crate::flags(crate) & crate::BLUE ? 1 : 0;
    zone::waiting.set(zone, colour, (u16)(zone::waiting(zone, colour) - 1));
}
} // namespace crates

// ---------------------------------------------------------------- still called by their addresses (recomp/crates.inc)
u32 crate_take_place(CPU* c) { return take_place(c); }                                  // GAME 800E4744
void crate_give_back_place(CPU* c) { give_back_place(c, c->r[4]); }                     // GAME 800E47B0
void crate_step_all(CPU* c) { step_all(c); }                                            // GAME 800E47D8
void crate_remove_all(CPU* c) { remove_all(c, c->r[4] != 0, c->r[5] != 0); }            // GAME 800E490C
void crate_step_sky(CPU* c) { step_of_the_sky(c); }                                     // GAME 800E49E8
u32 crate_nearest(CPU* c) { return nearest_crate(c->r[4], c->r[5], c->r[6], c->r[7]); } // GAME 800E4CA8
u32 crate_black_opened(CPU*) { return black_opened(); }                                 // GAME 800E4FA8
u32 crate_drop_pile(CPU* c) { return drop_pile(c, c->r[4], c->r[5], c->r[6] != 0); }    // GAME 800E500C
void crate_thing_gone(CPU* c) { thing_gone(c, c->r[4], c->r[5]); }                      // GAME 800E85F8
void crate_zone_lost_one(CPU* c) { zone_lost_one(c->r[4], c->r[5]); }                   // GAME 800EA0C8

// What the game asks of any thing, and crates and pads always answer alike
u32 crate_kind(CPU*) { return KIND_CRATE; }                                             // GAME 800E68F4
u32 crate_sort(CPU*) { return thing::CRATE; }                                           // GAME 800E68FC, as the computer's teams sort things
u32 crate_says_no(CPU*) { return 0; }                                                   // GAME 800E8C1C
u32 crate_pad_kind(CPU*) { return KIND_PAD; }                                           // GAME 800E9C04
u32 crate_pad_sort(CPU*) { return thing::PAD; }                                         // GAME 800E9C0C
u32 crate_pad_says_no(CPU*) { return 0; }                                               // GAME 800E9D28
