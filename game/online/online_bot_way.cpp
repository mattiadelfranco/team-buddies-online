// online_bot_way.cpp - test harness, part of online_bot.h: how the bot finds its way over the map.
#ifdef TB_BOT
#include "online_bot.h"
#include "game/battle/map/ground.h"
#include "game/battle/physics/physics.h"
#include "game/battle/camera/view_camera.h"
#include <algorithm>
#include <cmath>
#include <functional>
#include <queue>
#include <utility>

namespace bot {
namespace {

constexpr s32 CELL = 128;                  // 4 to a square of ground
constexpr s32 BUDDY_RADIUS = 113;
constexpr s32 MOST_RISE = CELL * 17 / 10;  // from a cell to the next: steeper than this a Buddy slides back (ai_detour.cpp)
constexpr s32 TOO_STEEP = 880;             // no one stands where a square of ground rises by more (ground_squares.cpp)
constexpr s32 LEVEL = 16;                  // on such ground a Buddy goes along or down, but up by no more than this
constexpr s32 LOW = 100;                   // a thing no higher than this is walked over
constexpr s32 HEADROOM = 512;              // and one that begins higher than this is walked under
constexpr s32 PRESSED_IN = 3;              // cells: so near to where it stands nothing is a wall, or it could never get out

}

s32 distance(const Vector& one, const Vector& other) {
    return (s32)std::hypot((double)(one.x - other.x), (double)(one.z - other.z));
}

s32 angle_to(const Vector& from, const Vector& to) {
    constexpr double HALF_CIRCLE = 2048, PI = 3.14159265358979;
    return (s32)std::lround(std::atan2((double)(to.x - from.x), (double)(to.z - from.z)) * HALF_CIRCLE / PI) & 4095;
}

Ground::Cell Ground::cell_at(const Vector& place) const {
    return {std::clamp((place.x + (s32)MAP_HX) / CELL, 0, columns - 1), std::clamp((place.z + (s32)MAP_HZ) / CELL, 0, rows - 1)};
}

Vector Ground::middle(s32 cell) const {
    return {cell % columns * CELL + CELL / 2 - (s32)MAP_HX, 0, cell / columns * CELL + CELL / 2 - (s32)MAP_HZ};
}

// ---------------------------------------------------------------- reading the map
void Ground::look() {
    constexpr s32 CELLS_TO_SQUARE = terrain::SQUARE / CELL;
    constexpr u32 IN_THE_WAY = 1u << KIND_SCENERY | 1u << KIND_CRATE | 1u << KIND_VEHICLE;
    columns = (s32)MAP_W * CELLS_TO_SQUARE;
    rows = (s32)MAP_H * CELLS_TO_SQUARE;
    blocked.assign((size_t)(columns * rows), 0);
    height.resize(blocked.size());
    for (s32 cell = 0; cell < columns * rows; cell++) {
        const Vector place = middle(cell);
        height[cell] = (s16)view_ours::height_under(place);
        const bool on_edge = cell % columns == 0 || cell % columns == columns - 1 || cell < columns || cell >= columns * (rows - 1);
        blocked[cell] = on_edge || terrain::kind_at(place) == terrain::LAVA;
    }
    look_for_slopes();
    for (u32 number = 0; number < MAP_NS; number++)
        physics::for_each_in(physics::sector_numbered(number), IN_THE_WAY, [&](u32 thing) { block_body(thing); });
}

// How much the ground rises over a square, from the cells to both sides of each
void Ground::look_for_slopes() {
    constexpr s32 PARTS_OF_SQUARE = terrain::SQUARE / (2 * CELL);
    steep.assign(blocked.size(), 0);
    for (s32 row = 1; row < rows - 1; row++)
        for (s32 column = 1; column < columns - 1; column++) {
            const s32 cell = number({column, row});
            const s32 along_x = std::abs(height[cell + 1] - height[cell - 1]), along_z = std::abs(height[cell + columns] - height[cell - columns]);
            steep[cell] = (along_x + along_z) * PARTS_OF_SQUARE > TOO_STEEP;
        }
}

// Every part of a thing's body that is as high as a Buddy walks
void Ground::block_body(u32 thing) {
    for (u32 part = thing + thing::BODY; part; part = body::next(part)) {
        const u32 shape = body::shape(part);
        if (shape != body::PILLAR && shape != body::BOX) continue;
        const Vector at = {body::x(part), body::y(part), body::z(part)};
        const s32 half_height = (shape == body::PILLAR ? body::pillar_height(part) : body::box_height(part)) / 2;
        const s32 floor = height[number(cell_at(at))];
        if (at.y - half_height > floor - LOW || at.y + half_height < floor - HEADROOM) continue;
        s32 half_width = body::radius(part), half_depth = half_width;
        if (shape == body::BOX) {
            constexpr u32 EIGHTH = 512, QUARTER = 1024;
            half_width = body::box_width(part) / 2;
            half_depth = body::box_depth(part) / 2;
            if (((u32)body::angles(part, 1) + EIGHTH) & QUARTER) std::swap(half_width, half_depth);
        }
        block(at, half_width, half_depth);
    }
}

// The cells in which a Buddy's middle would be too near to a thing
void Ground::block(const Vector& at, s32 half_width, s32 half_depth) {
    const Cell from = cell_at({at.x - half_width - BUDDY_RADIUS, 0, at.z - half_depth - BUDDY_RADIUS});
    const Cell to = cell_at({at.x + half_width + BUDDY_RADIUS, 0, at.z + half_depth + BUDDY_RADIUS});
    for (s32 row = from.row; row <= to.row; row++)
        for (s32 column = from.column; column <= to.column; column++) {
            const s32 cell = number({column, row});
            const Vector place = middle(cell);
            const bool touches = std::abs(place.x - at.x) < half_width + BUDDY_RADIUS && std::abs(place.z - at.z) < half_depth + BUDDY_RADIUS;
            if (touches) blocked[cell] = 1;
        }
}

// ---------------------------------------------------------------- the way
bool Ground::climbs(s32 from, s32 to) const { return height[from] - height[to] <= (steep[from] || steep[to] ? LEVEL : MOST_RISE); }

bool Ground::straight(const Vector& from, const Vector& to) const {
    const s32 steps = std::max(1, distance(from, to) * 2 / CELL);
    s32 last = number(cell_at(from));
    for (s32 i = 1; i <= steps; i++) {
        const s32 cell = number(cell_at({from.x + (to.x - from.x) * i / steps, 0, from.z + (to.z - from.z) * i / steps}));
        if (blocked[cell] || !climbs(last, cell)) return false;
        last = cell;
    }
    return true;
}

// A* over the cells
Vector Ground::first_step(const Vector& from, const Vector& to, s32 near) const {
    constexpr s32 FAR_AWAY = 0x7FFFFFFF;
    constexpr s32 STRAIGHT = CELL, SLANTED = CELL * 181 / 128;
    typedef std::pair<s32, s32> Open;      // the length of the whole way at best, the cell
    std::priority_queue<Open, std::vector<Open>, std::greater<Open>> open;
    std::vector<s32> length(blocked.size(), FAR_AWAY), before(blocked.size(), -1);
    const Cell first = cell_at(from);
    const s32 start = number(first);
    s32 best = start, best_left = distance(middle(start), to);
    length[start] = 0;
    open.push({best_left, start});
    while (!open.empty() && best_left > near) {
        const auto [whole, cell] = open.top();
        open.pop();
        const s32 left = distance(middle(cell), to);
        if (whole > length[cell] + left) continue;             // a shorter way to it was found since
        if (left < best_left) best_left = left, best = cell;
        for (s32 row = cell / columns - 1; row <= cell / columns + 1; row++)
            for (s32 column = cell % columns - 1; column <= cell % columns + 1; column++) {
                if (row < 0 || column < 0 || row >= rows || column >= columns) continue;
                const s32 next = number({column, row});
                const bool pressed_in = std::max(std::abs(column - first.column), std::abs(row - first.row)) <= PRESSED_IN;
                if ((blocked[next] && !pressed_in) || !climbs(cell, next)) continue;
                const bool slanted = column != cell % columns && row != cell / columns;
                const s32 so_far = length[cell] + (slanted ? SLANTED : STRAIGHT);
                if (so_far >= length[next]) continue;
                length[next] = so_far;
                before[next] = cell;
                open.push({so_far + distance(middle(next), to), next});
            }
    }
    // the farthest place on that way it can walk to without a turn, or else a few cells along it
    std::vector<s32> way;
    for (s32 cell = best; cell != start; cell = before[cell]) way.push_back(cell);
    if (way.empty()) return to;
    for (const s32 cell : way)
        if (straight(from, middle(cell))) return middle(cell);
    return middle(way[way.size() - std::min<size_t>(way.size(), PRESSED_IN)]);
}

}
#endif
