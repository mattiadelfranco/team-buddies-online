// ground_craters.cpp - the rewrite, family OURS_GROUND: what an explosion does to the ground (ground.h). It pushes the corners near
// it down, the nearest most, and scorches them.
#include "ground.h"
#include "game/battle/buddies/units.h"
#include <algorithm>

namespace terrain {
namespace {

// ---------------------------------------------------------------- how deep
constexpr s32 LOWEST = 400, HIGHEST = -32767;   // a corner is not moved past these
constexpr s32 CLIFF = 900;                      // two corners next to each other further apart than this are a cliff, which stays one,
constexpr s32 SLOPE = 500;                      // and others are never moved further apart than this

bool may_be_next_to(s32 height, s32 before, s32 after) {
    if (abs(before - height) > CLIFF) return before > height ? after > height + CLIFF : after < height - CLIFF;
    return abs(before - height) <= SLOPE && abs(after - height) <= SLOPE;
}

// The four squares a corner is of are folded from now on, for they are even no more, and their pictures stand still
void fold_squares_around(Cell at) {
    for (s32 row = std::max(at.row - 1, 0); row <= std::min(at.row, (s32)MAP_H - 1); row++)
        for (s32 column = std::max(at.column - 1, 0); column <= std::min(at.column, (s32)MAP_W - 1); column++) {
            const u32 one = square({column, row});
            ground_square::shape.set(one, (u16)((ground_square::shape(one) | ground_square::FOLDED) & ~ground_square::MOVES));
        }
}

// Nothing happens where the ground around would become too steep. The last corners of a row and of a column are not looked at
void push_corner(Cell at, s32 by) {
    const u32 one = corner(at);
    const s32 before = ground_corner_point::height(one), after = std::clamp(before + by, HIGHEST, LOWEST);
    const s32 last_column = std::min(at.column + 1, (s32)MAP_W - 1), last_row = std::min(at.row + 1, (s32)MAP_H - 1);
    for (s32 column = std::max(at.column - 1, 0); column <= last_column; column++)
        for (s32 row = std::max(at.row - 1, 0); row <= last_row; row++) {
            if (column == at.column && row == at.row) continue;
            if (!may_be_next_to(ground_corner_point::height(corner({column, row})), before, after)) return;
        }
    if (after == before) return;
    ground_corner_point::height.set(one, (s16)after);
    fold_squares_around(at);
}

// Keeps how the squares lean now. As the game has it the last ROW ends the columns too: where the explosion is further along x than
// along z its last columns, or all of them, keep how they leaned before, and where it is less, squares beyond it are done again
void lean_squares(CPU* c, Cell from, s32 last_row) {
    for (s32 row = from.row; row <= last_row; row++)
        for (s32 column = from.column; column <= last_row; column++) {
            const u32 one = square({column, row});
            const IntoGround directions = directions_into(heights_of({column, row}), ground_square::shape(one));
            for (const Triangle which : {FIRST, SECOND}) {
                const Vector& way = directions.of[which];
                const InverseRoot root = inverse_root(c, (u32)(way.x * way.x) + (u32)(way.y * way.y) + (u32)(way.z * way.z));
                keep_direction(c, one, which, way.y * root.factor >> root.shift, -way.x, -way.z);
            }
        }
}

// ---------------------------------------------------------------- how dark
// Each colour of a corner goes towards a dark one of the corner's own, `strength` of the way, of 4096, less up to a quarter by chance
void scorch_corner(CPU* c, u32 one, Cell at, s32 strength) {
    constexpr s32 DARKEST = 4, DARK_SHADES = 16;
    const s32 shades[] = {at.column * 3 + at.row * 5, at.column ^ at.row, at.column ^ (at.row * -3)};
    for (u32 i = 0; i < std::size(shades); i++) {
        const s32 dark = (shades[i] & (DARK_SHADES - 1)) + DARKEST;
        const s32 part = (s32)(random_number(c) % 1024) + shots::ONE * 3 / 4;
        const s32 stays = shots::ONE - (strength * part >> 12);
        ground_corner_point::colour.set(one, i, (u8)(dark + ((ground_corner_point::colour(one, i) - dark) * stays >> 12)));
    }
}

} // namespace

// ENG 800AC1F0 (-> a place, how far it reaches, how dark, how deep): an explosion there changes the ground. Below 0, how deep is by
// chance, up to that much. In the tutorial nothing else changes it
void make_crater(CPU* c) {
    const Vector place = vector_at(c->r[4]);
    const s32 reach = (s32)c->r[5], dark = (s32)c->r[6], deep = (s32)c->r[7];
    const u32 SETUP = ra(0x8004B394u);                 // how the match was set up (setup)
    if ((setup::tutorial(SETUP) && deep >= 0) || reach <= 0) return;

    const s32 x = from_edge_x(place.x), z = from_edge_z(place.z);
    const Cell from = {std::max((x - reach) / SQUARE, 0), std::max((z - reach) / SQUARE, 0)};
    const Cell end = {std::min((x + reach) / SQUARE, (s32)MAP_W), std::min((z + reach) / SQUARE, (s32)MAP_H)};
    const s32 share_of_one = shots::ONE * shots::ONE / reach;
    const u32 ROUTINE_SQUARE_ROOT = ra(0x80023180u);   // (a number)
    for (s32 column = from.column; column < end.column; column++)
        for (s32 row = from.row; row < end.row; row++) {
            const u32 one = corner({column, row});
            const s32 to_x = column * SQUARE - x, to_z = row * SQUARE - z, to_y = ground_corner_point::height(one) - place.y;
            const s32 distance_squared = (s32)((u32)(to_x * to_x) + (u32)(to_z * to_z) + (u32)to_y * (u32)to_y);
            if ((s32)((u32)reach * (u32)reach) < distance_squared) continue;
            const s32 away = (s32)(shots::call_game(c, ROUTINE_SQUARE_ROOT, (u32)distance_squared) * (u32)share_of_one) >> 12;   // of 4096

            const s32 strength = std::max(dark - (away * dark >> 12), 0);
            const u32 flags = ground_corner_point::flags(one);
            if (strength > 0 && !(flags & ground_corner_point::KEEPS_COLOUR)) scorch_corner(c, one, {column, row}, strength);
            if (!deep || flags & ground_corner_point::KEEPS_HEIGHT) continue;
            const s32 near = shots::ONE - away;
            if (deep < 0) push_corner({column, row}, (near & (s32)random_number(c)) * -deep >> 12);
            else push_corner({column, row}, near * deep >> 12);
        }
    if (deep) lean_squares(c, {std::max(from.column - 1, 0), std::max(from.row - 1, 0)}, std::min(end.row, (s32)MAP_H - 1));
}

} // namespace terrain
