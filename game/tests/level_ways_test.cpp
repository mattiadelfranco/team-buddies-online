// level_ways_test.cpp - test harness: the cases on which the routines of level_ways.cpp are compared with the game's own
// (routine_test.h). What a level lacks is made up for the case, in the records of things that are in the battle.
#include "game/battle/map/level_routines.h"
#include "game/battle/camera/view_routines.h"
#include "game/battle/map/map_size_routines.h"
#include "game/battle/memory/game_records.h"
#include "game/recompiled/region.h"
#include "routine_test.h"

namespace {

const u32 ROUND_COUNT = ra(0x800BFEDCu), ROUNDS = ra(0x800BC130u);
const u32 LAND_COUNT = ra(0x800BFED4u), LANDS = ra(0x800BFED8u);
const u32 TUNNEL_COUNT = ra(0x800BFEECu), TUNNELS = ra(0x800BFEE8u);
const u32 LEVEL_SECTORS = ra(0x800B2A00u);           // those of a map of the game's own size
constexpr u32 MOST_ROUNDS = 10, MOST_TUNNELS = 3;

void set_place(RoutineCase& test, u32 at, s32 x, s32 z) {
    test.set16(position::x.at(at), (u32)x);
    test.set16(position::z.at(at), (u32)z);
}

// Now and then far enough for the subtractions to go past 16 bits
s32 anywhere(RoutineCase& test) {
    const s32 half = test.chance(20) ? 32767 : 16000;
    return test.random_between(-half, half);
}

void as_the_level_says(RoutineCase&) {}

void any_level_lands(RoutineCase& test) {
    constexpr u32 COUNT_BYTES = 4;
    if (!mem_read32(LAND_COUNT)) return test.skip();
    test.argument(0, land::corners(mem_read32(LANDS)) - land_in_file::CORNERS - COUNT_BYTES);
}

void any_number(RoutineCase& test) { test.argument(0, test.random(MOST_ROUNDS + 1) + test.pick({0u, 0x100u, 0xFFFFFF00u})); }

void any_place_and_rounds(RoutineCase& test) {
    const auto things = different_things(test, 2);
    if (test.skipped()) return;
    const u32 place = things[0] + thing::POSITION, points = things[1];
    const u32 count = test.random(MOST_ROUNDS + 1);
    test.argument(0, place);
    set_place(test, place, anywhere(test), anywhere(test));
    test.set32(ROUND_COUNT, count);
    for (u32 i = 0; i < count; i++) {
        const u32 first = points + i * route_point::SIZE;
        test.set32(route::points.at(ROUNDS + i * route::ROUND_SIZE), first);
        test.set16(route_point::x.at(first), (u32)anywhere(test));
        test.set16(route_point::z.at(first), (u32)anywhere(test));
    }
}

// Some tunnels, one of them as given back, all on the same corner of the map
u32 any_tunnels(RoutineCase& test, u32 around_x, u32 around_z) {
    const auto things = different_things(test, 1);
    if (test.skipped()) return 0;
    const u32 count = 1 + test.random(MOST_TUNNELS);
    test.set32(TUNNEL_COUNT, count);
    test.set32(TUNNELS, test.chance(10) ? 0 : things[0]);
    for (u32 i = 0; i < count; i++) {
        const u32 some_tunnel = things[0] + i * tunnel::SIZE;
        const s32 left = (s32)around_x + test.random_between(-4, 4), top = (s32)around_z + test.random_between(-4, 4);
        test.set32(tunnel::other_end.at(some_tunnel), test.chance(20) ? 0 : 0x01000000);   // the last byte: is it open
        test.set16(tunnel::left.at(some_tunnel), (u32)left);
        test.set16(tunnel::top.at(some_tunnel), (u32)top);
        test.set16(tunnel::right.at(some_tunnel), (u32)left + test.random(4));
        test.set16(tunnel::bottom.at(some_tunnel), (u32)top + test.random(4));
        test.set32(tunnel::mouth.at(some_tunnel), test.random(5) * 0x400);
    }
    return things[0];
}

constexpr u32 HALF_SQUARES = 128;
constexpr u32 OUT_OF_THEIR_WAY = 512;                // in the same record as the tunnels

void any_half_square(RoutineCase& test) {
    const u32 x = test.random(HALF_SQUARES), z = test.random(HALF_SQUARES);
    test.argument(0, x + test.random(2) * 0x10000);
    test.argument(1, z);
    any_tunnels(test, x, z);
}

void any_two_half_squares(RoutineCase& test) {
    any_half_square(test);
    test.argument(2, test.random(HALF_SQUARES));
    test.argument(3, test.random(HALF_SQUARES));
}

void any_tunnel(RoutineCase& test) {
    const u32 some_tunnel = any_tunnels(test, test.random(HALF_SQUARES), test.random(HALF_SQUARES));
    test.argument(0, some_tunnel);
    test.argument(1, some_tunnel + OUT_OF_THEIR_WAY);
}

void any_place_and_tunnels(RoutineCase& test) {
    const u32 tunnels = any_tunnels(test, test.random(HALF_SQUARES), test.random(HALF_SQUARES));
    if (test.skipped()) return;
    const u32 place = tunnels + OUT_OF_THEIR_WAY;
    test.argument(0, place);
    set_place(test, place, anywhere(test), anywhere(test));
}

const RoutineTests tests("rules", {
    {"level_outlines_read", ra(0x80081DDCu), level_outlines_read, NO_ANSWER, any_level_lands},
    {"level_rounds_read", ra(0x80081ED0u), level_rounds_read, NO_ANSWER, as_the_level_says},
    {"level_lands_read", ra(0x80081F60u), level_lands_read, NO_ANSWER, any_level_lands},
    {"level_round_numbered", ra(0x80082054u), level_round_numbered, ANSWERS, any_number},
    {"level_round_nearest", ra(0x80082088u), level_round_nearest, ANSWERS, any_place_and_rounds},
    {"level_tunnels_read", ra(0x80082AB4u), level_tunnels_read, NO_ANSWER, as_the_level_says},
    {"level_tunnel_at", ra(0x80082B88u), level_tunnel_at, ANSWERS, any_half_square},
    {"level_tunnel_between", ra(0x80082C28u), level_tunnel_between, ANSWERS, any_two_half_squares},
    {"level_tunnel_mouth", ra(0x80082FB8u), level_tunnel_mouth, NO_ANSWER, any_tunnel},
    {"level_tunnel_middle", ra(0x800830C4u), level_tunnel_middle, NO_ANSWER, any_tunnel},
    {"level_tunnel_nearest", ra(0x80083100u), level_tunnel_nearest, ANSWERS, any_place_and_tunnels},
});

}
