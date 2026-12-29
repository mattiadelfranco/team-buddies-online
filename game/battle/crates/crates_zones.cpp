// crates_zones.cpp - the rewrite of the crates (crates.h), third part: the drop zones, where crates fall from the sky.
//
// A zone drops its red and its blue crates by two clocks of its own. Each time one runs out a crate falls on a square drawn
// at random, if there is room for one more: in the zone, where so many may lie untouched, and in the battle's list. A crate
// that found no room is lost, and counts as fallen. When few are left to fall in the whole battle they come more slowly.
//
// A custom level's zones may have settings of their own: crate_zones.cpp says how those differ, and zone_wait is its part here.
#include "crates.h"
#include "game/battle/map/map_size_routines.h"
#include "game/console/psx.h"
#include <algorithm>

using namespace crates;

namespace {
const u32 LIST = ra(0x8011603Cu);                 // of the crates in the battle (namespace game_list)
const u32 STEP_NOW = ra(0x800BDF98u);             // the battle's steps so far

u32 square_in_zone(u32 zone, u32 index) { return mem_read16(zone::squares(zone) + 2 * index); }

// A zone without squares is a level's mistake. The console does not stop at a division by zero, it leaves the number as it is,
// and the crate falls wherever the memory there says.
u32 any_square(u32 zone) {
    const u32 count = zone::square_count(zone);
    const u32 number = random_number();
    return square_in_zone(zone, count ? number % count : number);
}

// The first crates of a zone come down by themselves, fast; once a few lie there, under a parachute.
void choose_the_way_down(u32 zone, u32 crate) {
    const u32 few = 3;
    if (zone::waiting(zone, 0) + zone::waiting(zone, 1) < few)
        crate::state.set(crate, crate::state(crate) | crate::LOOSE);
    else
        crate::flags.set(crate, crate::flags(crate) | crate::PARACHUTE);
}

// With fewer than five left of the battle's supply each pause is a fifth longer than the one before.
void slow_down_at_the_end(u32 zone, u32 colour) {
    const s32 supply = zone::supply(zone, colour);
    const bool has_an_end = supply > 0;
    const bool nearly_out = supply - zone::fallen(zone, colour) < 5;
    if (!has_an_end || !nearly_out) return;
    const u32 longer = 4915;                      // 1.2, where 4096 is 1
    zone::pause.set(zone, colour, (u16)(zone::pause(zone, colour) * longer >> 12));
}

void drop_one(CPU* c, u32 zone, u32 colour) {
    const s32 height = -4000;
    zone::fallen.set(zone, colour, (u16)(zone::fallen(zone, colour) + 1));
    const u32 square = any_square(zone);
    if (game_list::used(LIST) >= crates_dropped_most()) return;
    const u32 crate = begin(c, take_place(c), true);
    if (!crate) return;

    const Ground middle = middle_of_map_square(square);
    crate::x.set(crate, (s16)middle.x);
    crate::y.set(crate, height);
    crate::z.set(crate, (s16)middle.z);
    choose_the_way_down(zone, crate);
    crate::zone.set(crate, zone);
    fall_from_sky(c, crate);
    if (colour == 1) make_blue(c, crate);
    call_game(c, ENG_LINK, zone, crate);
    zone::waiting.set(zone, colour, (u16)(zone::waiting(zone, colour) + 1));
    slow_down_at_the_end(zone, colour);
}

void drop(CPU* c, u32 zone, u32 how_many, u32 colour) {
    // the game takes one off before it looks whether any is left, so 0 stands for 65536
    for (u32 left = how_many ? how_many : 0x10000; left > 0; left--) {
        if (zone::waiting(zone, colour) >= zone::most(zone, colour)) return;
        drop_one(c, zone, colour);
    }
}

// Is it time for this colour's crates to fall? Once begun they go on until their time, or their supply, is over.
bool is_dropping(u32 zone, u32 colour) {
    const u32 now = mem_read32(STEP_NOW);
    const s32 from = zone::from(zone, colour);
    const s32 to = zone::to(zone, colour);
    const s32 supply = zone::supply(zone, colour);
    const bool begun = zone::dropping(zone, colour) || from <= 0 || now >= (u32)from;
    const bool over = to >= 0 && now >= (u32)to;
    const bool used_up = supply >= 0 && zone::fallen(zone, colour) >= supply;
    return begun && !over && !zone::closed(zone) && !used_up;
}
} // namespace

namespace crates {
Ground middle_of_map_square(u32 number) {
    const u32 row = MAP_W * 2;                    // a tile of ground is two squares wide
    Ground middle;
    middle.x = ((s32)(number % row) - (s32)MAP_W) * SQUARE + SQUARE / 2;
    middle.z = ((s32)(number / row) - (s32)MAP_H) * SQUARE + SQUARE / 2;
    return middle;
}

void zone_begin(u32 zone, u32 squares, u32 count) {
    const u32 place = zone + zone::POSITION;
    const u16 most_at_first = 5;
    zone::squares.set(zone, squares);
    zone::square_count.set(zone, (u16)count);
    for (u32 colour = 0; colour < zone::COLOURS; colour++) {
        zone::most.set(zone, colour, most_at_first);
        zone::waiting.set(zone, colour, 0);
    }

    // with no square at all the ends stay the wrong way round, and the sums below overflow like the game's
    Ground least = {INT32_MAX, INT32_MAX};
    Ground greatest = {INT32_MIN, INT32_MIN};
    for (u32 i = 0; i < count; i++) {
        const Ground middle = middle_of_map_square(square_in_zone(zone, i));
        least.x = std::min(least.x, middle.x);
        least.z = std::min(least.z, middle.z);
        greatest.x = std::max(greatest.x, middle.x);
        greatest.z = std::max(greatest.z, middle.z);
    }
    const s32 half_x = (s32)((u32)greatest.x - (u32)least.x) / 2;
    const s32 half_z = (s32)((u32)greatest.z - (u32)least.z) / 2;
    position::x.set(place, (s16)((u32)least.x + (u32)half_x));
    position::y.set(place, 0);
    position::z.set(place, (s16)((u32)least.z + (u32)half_z));
    zone::reach.set(zone, (s16)std::max(half_x, half_z));
}

void zone_step(CPU* c, u32 zone, u32 at_a_time) {
    for (u32 colour = 0; colour < zone::COLOURS; colour++) {
        const bool dropping = is_dropping(zone, colour);
        zone::dropping.set(zone, colour, dropping);
        if (!dropping) continue;
        const u32 steps_left = zone_wait(zone, colour, zone::steps_left(zone, colour));
        if (steps_left) {
            zone::steps_left.set(zone, colour, (u16)(steps_left - 1));
        } else {
            drop(c, zone, at_a_time, colour);
            zone::steps_left.set(zone, colour, zone::pause(zone, colour));
        }
    }
}
} // namespace crates

// GAME 800E9D58: makes a zone out of its squares: where its middle is, how far it reaches, no crate in it yet.
// Takes the zone, where its squares are, how many.
// Port change inside: maps larger than the game's (MAP_W, MAP_H).
void crate_zone_begin(CPU* c) {
    const u32 zone = c->r[4];
    const u32 squares = c->r[5];
    const u32 count = c->r[6] & 0xFFFF;
    zone_begin(zone, squares, count);
}

// GAME 800E9E58: drops crates in a zone, as many as asked while there is room. Takes the zone, how many, the colour (0 red,
// 1 blue).
// Port changes inside: maps larger than the game's (MAP_W, MAP_H); up to 195 crates with the extended limits
// (crates_dropped_most).
void crate_zone_drop(CPU* c) {
    const u32 zone = c->r[4];
    const u32 how_many = c->r[5] & 0xFFFF;
    const u32 colour = c->r[6];
    drop(c, zone, how_many, colour);
}

// GAME 800EA0F0: a zone's part in a step of the battle. Takes the zone, and how many crates fall at a time.
// Port change inside: a custom level's own settings (zone_wait), by which a crate waits for room instead of being lost.
void crate_zone_step(CPU* c) {
    const u32 zone = c->r[4];
    const u32 at_a_time = c->r[5] & 0xFFFF;
    zone_step(c, zone, at_a_time);
}
