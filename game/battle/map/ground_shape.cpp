// ground_shape.cpp - the rewrite, family OURS_GROUND: what is worked out from the heights of a level's ground while it is loaded
// (ground.h): how low and high each part of it goes, which squares are folded, which way each leans, and how light its corners are.
#include "ground_load.h"
#include "game/battle/maths/calculations.h"
#include "game/battle/buddies/units.h"
#include <algorithm>

namespace terrain {
namespace {

template <class Work> void for_each_square(Work work) {
    for (s32 row = 0; row < (s32)MAP_H; row++)
        for (s32 column = 0; column < (s32)MAP_W; column++) work(Cell{column, row});
}
template <class Work> void for_each_corner(Work work) {
    for (s32 row = 0; row <= (s32)MAP_H; row++)
        for (s32 column = 0; column <= (s32)MAP_W; column++) work(Cell{column, row});
}

s16 shortened(s32 side, const maths::InverseRoot& root) { return (s16)((u32)(side * (s32)root.factor) >> root.shift); }

// The direction square to the ground at a corner, 4096 long: that of the triangles of the squares around it together. It is
// taken to be less upwards than it is, by half, so that slopes stand out in the light
Vector direction_of_corner(Cell of) {
    Vector sum = {0, 0, 0};
    for (s32 row = std::max(of.row - 1, 0); row <= std::min(of.row, (s32)MAP_H - 1); row++)
        for (s32 column = std::max(of.column - 1, 0); column <= std::min(of.column, (s32)MAP_W - 1); column++)
            for (const Triangle which : {FIRST, SECOND}) {
                const Vector way = square_to(square({column, row}), which);
                sum = {sum.x + way.x, sum.y + way.y, sum.z + way.z};
            }
    sum.y /= 2;
    const s32 x = (s16)sum.x, y = (s16)sum.y, z = (s16)sum.z;
    const maths::InverseRoot root = maths::inverse_root((u32)(x * x) + (u32)(y * y) + (u32)(z * z));
    return {shortened(sum.x, root), shortened(sum.y, root), shortened(sum.z, root)};
}

// A square that is even can be drawn as two triangles either way. It is cut between the two corners that are more alike in
// colour, by chance when both pairs are
void choose_folds() {
    for_each_square([&](Cell at) {
        const u32 one = square(at);
        if (ground_square::shape(one) & ground_square::FOLDED) return;
        const auto red = [](Cell of) { return (s32)ground_corner_point::colour(corner(of), 0); };
        const s32 chance = (s32)(random_number() % 2);
        const s32 first_to_last = abs(red(at) - red({at.column + 1, at.row + 1}));
        const s32 across = abs(red({at.column + 1, at.row}) - red({at.column, at.row + 1}));
        if (across < first_to_last + chance) ground_square::shape.set(one, (u16)(ground_square::shape(one) | ground_square::OTHER_FOLD));
    });
}

} // namespace

maths::Lights lights_of_level() {
    const u32 LIGHTS = ra(0x800BE7ACu);                // namespace lights
    const auto three = [&](const auto& field, u32 first) {
        return Vector{field(LIGHTS, first), field(LIGHTS, first + 1), field(LIGHTS, first + 2)};
    };
    return {{three(lights::towards, 0), three(lights::towards, 3), three(lights::towards, 6)},
            {three(lights::colours, 0), three(lights::colours, 3), three(lights::colours, 6)},
            three(lights::shade, 0)};
}

// Of each block of 8 squares, and of all the ground. Up is negative
void measure_all_blocks(u32 write_highest, u32 write_lowest, u32 corners) {
    const u32 HIGHEST_OF_ALL = ra(0x800C0514u), LOWEST_OF_ALL = ra(0x800C0500u);
    constexpr s32 BLOCK = 8;                           // squares a side: the corners at its end are of it too
    s32 highest_of_all = 32767, lowest_of_all = -32768;
    for (s32 block_row = 0; block_row < (s32)MAP_BH; block_row++)
        for (s32 block_column = 0; block_column < (s32)MAP_BW; block_column++) {
            s32 highest = 65536, lowest = -65536;
            for (s32 row = block_row * BLOCK; row <= (block_row + 1) * BLOCK; row++)
                for (s32 column = block_column * BLOCK; column <= (block_column + 1) * BLOCK; column++) {
                    const s32 height = ground_corner_point::height(corners + number_of_corner({column, row}) * ground_corner_point::SIZE);
                    highest = std::min(highest, height);
                    lowest = std::max(lowest, height);
                }
            mem_write16(write_highest, (u16)highest);
            mem_write16(write_lowest, (u16)lowest);
            write_highest += 2;
            write_lowest += 2;
            highest_of_all = std::min(highest_of_all, highest);
            lowest_of_all = std::max(lowest_of_all, lowest);
        }
    mem_write16(HIGHEST_OF_ALL, (u16)highest_of_all);
    mem_write16(LOWEST_OF_ALL, (u16)lowest_of_all);
}

// A square whose corners do not lie in one plane is folded, the other way if the level's file says so
void fold_squares() {
    for_each_square([](Cell at) {
        const u32 one = square(at);
        const Heights of = heights_of(at);
        const bool is_even = of.first + of.last == of.far_x + of.far_z;
        const bool other_way = (ground_square::shape(one) & ground_square::FOLD) == ground_square::FOLD;
        ground_square::shape.set(one, is_even ? 0 : other_way ? ground_square::FOLD : ground_square::FOLDED);
    });
}

// ENG 800A7354 and 800A73E8 are parts of it
void direct_squares() {
    for_each_square([&](Cell at) {
        const u32 one = square(at);
        const IntoGround directions = directions_into(heights_of(at), ground_square::shape(one));
        for (const Triangle which : {FIRST, SECOND}) {
            const Vector& way = directions.of[which];
            const maths::InverseRoot root = maths::inverse_root((u32)(way.x * way.x) + (u32)(way.y * way.y) + (u32)(way.z * way.z));
            const auto out = [&](s32 side) { return (s32)(s16)-(side * (s32)root.factor >> root.shift); };
            keep_direction(one, which, -out(way.y), out(way.x), out(way.z));
        }
    });
    // Nothing reads those of the corners any more: light_corners works them out again. The first row and column have none, for the
    // game counts from "the square before" in numbers that can't go below 0
    u32 write_to = mem_read32(CORNER_DIRECTIONS);
    for_each_corner([&](Cell at) {
        write_vector(write_to, at.row && at.column ? direction_of_corner(at) : Vector{0, 0, 0});
        write_to += CORNER_DIRECTION_BYTES;
    });
}

void light_corners() {
    constexpr u32 GREY = 0x808080;
    const maths::Lights level_lights = lights_of_level();
    for_each_corner([&](Cell at) {
        const u32 light = maths::lit(GREY, direction_of_corner(at), level_lights);
        mem_write32(ground_corner_point::colour.at(corner(at), 0), light);
    });
    choose_folds();
}

// ---------------------------------------------------------------- still called by their addresses (recomp/ground.inc)
void measure_blocks(CPU* c) { measure_all_blocks(c->r[4], c->r[5], c->r[6]); }                              // ENG 800AA4B0
void fold_squares(CPU*) { fold_squares(); }                                                                 // ENG 800A96A0
void direct_squares(CPU*) { direct_squares(); }                                                             // ENG 800A99B4
void light_corners(CPU*) { light_corners(); }                                                               // ENG 800A8BE0

} // namespace terrain
