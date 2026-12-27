// ai_detour.cpp - a computer's buddy that got stuck finds its way round what is in front of it.
// The game walks a buddy to its goal in a straight line when a ray from one to the other meets nothing (GAME 800D36A4).
// The ray has no width and a buddy has: between two houses closer than that it pushes for ever, and so it does at a tree
// with a crate beside it. When the game's own way to get free, a few steps to one side and then to the other, has not
// helped (GAME 800D0528 gives up), the next goals of that buddy are looked for on a grid round it with everything as
// much larger as the buddy is wide. The same for one that stands still because each plan it makes only leads to another:
// the game's ways round a thing and along a cliff can put the next goal where the buddy already is.
// Only integers and the game's memory: every peer of an online match finds the same way.
#include "rec.h"
#include "region.h"
#include <algorithm>
#include <cstdlib>
#include <functional>
#include <queue>
#include <utility>
#include <vector>

namespace {
const u32 SECTORS = ra(0x800B2A00u), SECTOR_SIZE = 108;   // a block of 8 x 8 tiles each, with ten lists of what is in it
const u32 LIST_SCENERY = 6, LIST_LINES = 9;               // those the game's ray looks at
const u32 LINE_SHAPES = ra(0x800BFED8u);                  // -> the .CL2's shapes, 20 bytes each, their corners first
const u32 VERTICES = ra(0x800BB3E4u);                     // -> the ground's corners, 8 bytes each, their height (down) first
const u32 TILES = ra(0x800BB3F4u);                        // -> the ground's tiles, 16 bytes each
const u32 UNIT_TOUCHED = 180, UNIT_TARGET = 288 + 204;    // the thing it bumps into, the crate it goes for
const u32 THING_BODY = 104;
const s32 CELL = 128, HALF = 32, SIDE = 2 * HALF + 1;     // 4096 units each way, 8 tiles
const s32 HOP = 768;         // what is taller than this above the buddy can't be hopped over (as in GAME 800D0528)
const s32 RADIUS = 113;      // a buddy's
const s32 TIGHT = 80;        // nearer than this to a side nobody fits, up to EASY it is slow going
const s32 EASY = RADIUS + 16;
const u32 AHEAD = 3;         // cells: a goal is reached when it is about one away
const u32 USES = 8;          // how many goals after getting stuck are looked for here
const u32 STANDING = 4;      // so many plans made on one spot and it only plans
const u32 LONG = 25;         // thoughts of a buddy that walks, 4 seconds, and still within NO_WAY of one spot: it gets nowhere
const s32 NO_WAY = 400;
const s32 NEAR = 4 * CELL;   // a goal so near is not worth a search: two that wait for each other would circle for ever
const u32 PLACES = 96;       // {buddy, goals left to look for here, where it last made a plan, how many it made there,
const u32 PLACE_SIZE = 32;   //  where it began to get nowhere, for how long; 8 bytes free} each

const s32 WEDGED = 3;        // so many cells round it a thing is no wall: it is pressed into its corner and must get out
enum { FREE, SLOW, THING, LINE };

s32 s16_at(u32 a) { return (s16)mem_read16(a); }

struct Grid {
    s32 x, z;                // of the cell in the middle, where the buddy is
    u8 cost[SIDE * SIDE];    // FREE, or what is there
    s32 y[SIDE * SIDE];      // the ground's height, down
    s32 at_x(s32 i) const { return x + (i % SIDE - HALF) * CELL; }
    s32 at_z(s32 i) const { return z + (i / SIDE - HALF) * CELL; }
};
Grid g;

// marks the cells near a thing: far2(x, z) is the square of how far a point is from it
template <class F> void mark(s32 x0, s32 z0, s32 x1, s32 z1, s32 tight, u8 what, F far2) {
    auto low = [](s32 v) { return std::max(0, v / CELL + HALF - 1); };
    auto high = [](s32 v) { return std::min(SIDE - 1, v / CELL + HALF + 1); };
    for (s32 j = low(z0 - EASY - g.z); j <= high(z1 + EASY - g.z); j++)
        for (s32 i = low(x0 - EASY - g.x); i <= high(x1 + EASY - g.x); i++) {
            const s32 n = j * SIDE + i;
            const s64 d = far2(g.at_x(n), g.at_z(n));
            if (d < (s64)EASY * EASY) g.cost[n] = std::max<u8>(g.cost[n], d < (s64)tight * tight ? what : SLOW);
        }
}

void mark_box(s32 x, s32 z, s32 w, s32 d) {
    mark(x - w, z - d, x + w, z + d, TIGHT, THING, [=](s32 px, s32 pz) {
        const s64 dx = std::max(0, std::abs(px - x) - w), dz = std::max(0, std::abs(pz - z) - d);
        return dx * dx + dz * dz;
    });
}

void mark_thing(u32 thing, s32 y) {
    u32 b = thing + THING_BODY;
    for (u32 n = 0; b && n < 16; b = mem_read32(b), n++) {   // a house is made of several
        const u32 shape = mem_read32(b + 16);
        if (shape != 1 && shape != 3) continue;
        const s32 x = s16_at(b + 4), z = s16_at(b + 8), h = s16_at(b + (shape == 1 ? 54 : 50)) / 2;
        if (s16_at(b + 6) - h - y >= -HOP || s16_at(b + 6) + h < y - HOP) continue;   // low enough, or overhead
        s32 w = s16_at(b + 52), d = w;
        if (shape == 3) {
            w = s16_at(b + 48) / 2, d /= 2;
            if ((mem_read16(b + 30) + 512u) & 1024u) std::swap(w, d);   // a quarter turn
            mark_box(x, z, w, d);
        } else {
            mark(x - w, z - w, x + w, z + w, TIGHT, THING, [=](s32 px, s32 pz) {
                const s64 dx = px - x, dz = pz - z, r = dx * dx + dz * dz, in = w + TIGHT, out = w + EASY;
                return r < in * in ? (s64)0 : r < out * out ? (s64)TIGHT * TIGHT : (s64)EASY * EASY;
            });
        }
    }
}

// a line where the land ends, a cliff's or a lake's
void mark_line(u32 line) {
    const u32 points = mem_read32(mem_read32(LINE_SHAPES) + mem_read8(line) * 20u);
    const u32 count = mem_read16(line + 2);
    for (u32 i = 0; i < count; i++) {
        const u32 a = points + mem_read8(line + 4 + 4 * i) * 8u, b = points + mem_read8(line + 5 + 4 * i) * 8u;
        const s64 ax = s16_at(a), az = s16_at(a + 4), vx = s16_at(b) - ax, vz = s16_at(b + 4) - az;
        const s64 len2 = std::max<s64>(1, vx * vx + vz * vz);
        mark((s32)std::min(ax, ax + vx), (s32)std::min(az, az + vz), (s32)std::max(ax, ax + vx), (s32)std::max(az, az + vz), 72, LINE,
             [=](s32 px, s32 pz) {
            const s64 t = std::min(len2, std::max<s64>(0, (px - ax) * vx + (pz - az) * vz));
            const s64 dx = px - ax - vx * t / len2, dz = pz - az - vz * t / len2;
            return dx * dx + dz * dz;
        });
    }
}

// the ground's height at a point. A tile is two triangles, cut from its first corner to the last or between the other two
s32 ground(s32 x, s32 z) {
    const s32 fx = std::min((s32)g_map_w * 512 - 1, std::max(0, x + (s32)MAP_HX)), fz = std::min((s32)g_map_h * 512 - 1, std::max(0, z + (s32)MAP_HZ));
    const u32 at = mem_read32(VERTICES) + (u32)(fz >> 9) * MAP_VROW + (u32)(fx >> 9) * 8;
    const s32 a = s16_at(at), b = s16_at(at + 8), c = s16_at(at + MAP_VROW), d = s16_at(at + MAP_VROW + 8), u = fx & 511, v = fz & 511;
    s32 rise;
    if (mem_read16(mem_read32(TILES) + (u32)(fz >> 9) * MAP_TROW + (u32)(fx >> 9) * 16 + 10) & 2)
        rise = u + v < 512 ? (b - a) * u + (c - a) * v : (d - a) * 512 + (c - d) * (512 - u) + (b - d) * (512 - v);
    else
        rise = u > v ? (b - a) * u + (d - b) * v : (c - a) * v + (d - c) * u;
    return a + (rise >> 9);
}

// is the ground from one cell to the one beside it too steep to climb? Seen in battles: up to 1.6 they get up, from 1.8 on
// they slide back, also when they take it slantwise. Down they go anywhere
bool steep(s32 from, s32 to) {
    const s32 most = CELL * 17 / 10, beside = from - from % SIDE + to % SIDE;   // from's row, to's column
    if (g.y[from] - g.y[beside] > most || g.y[beside] - g.y[to] > most) return true;
    return beside != from && beside != to && g.y[from] - g.y[to] > CELL * 24 / 10;
}

void fill(u32 unit) {
    for (s32 i = 0; i < SIDE * SIDE; i++) {
        const s32 x = g.at_x(i), z = g.at_z(i);
        g.cost[i] = std::abs(x) < (s32)MAP_HX - CELL && std::abs(z) < (s32)MAP_HZ - CELL ? FREE : LINE;   // the map ends there
        g.y[i] = ground(x, z);
    }
    const s32 y = s16_at(unit + 10), w = (s32)MAP_BW, h = (s32)MAP_BH;
    const s32 bx = (g.x + (s32)MAP_HX) >> 12, bz = (g.z + (s32)MAP_HZ) >> 12;
    const u32 sectors = MAP_BIG ? MAP_SECT_BIG : SECTORS;
    for (s32 j = std::max(0, bz - 2); j <= std::min(h - 1, bz + 2); j++)
        for (s32 i = std::max(0, bx - 2); i <= std::min(w - 1, bx + 2); i++) {
            const u32 lists = sectors + (u32)(j * w + i) * SECTOR_SIZE + 4;
            for (u32 o = mem_read32(lists + 4 * LIST_SCENERY); o; o = mem_read32(o + 88)) mark_thing(o, y);
            for (u32 l = mem_read32(lists + 4 * LIST_LINES); l; l = mem_read32(l)) mark_line(mem_read32(l + 12));
        }
    const u32 touched = mem_read32(unit + UNIT_TOUCHED);
    if (touched && touched != mem_read32(unit + UNIT_TARGET)) mark_thing(touched, y);
}

// what a step to a cell costs, times what the same step costs in the open; 0: it can't be taken
s32 slow(s32 n) {
    const s32 away = std::max(std::abs(n % SIDE - HALF), std::abs(n / SIDE - HALF));
    return g.cost[n] == FREE ? 1 : g.cost[n] == SLOW ? 6 : away <= (g.cost[n] == THING ? WEDGED : 1) ? 60 : 0;
}

// the buddy's place in the port's list, given to it the first time
u32 place_of(u32 unit) {
    for (u32 p = AI_STUCK; p < AI_STUCK + PLACES * PLACE_SIZE; p += PLACE_SIZE) {
        if (!mem_read32(p)) mem_write32(p, unit);
        if (mem_read32(p) == unit) return p;
    }
    return 0;
}

// can a buddy walk straight from one cell to another?
bool clear(s32 from, s32 to) {
    const s32 x0 = from % SIDE, z0 = from / SIDE, dx = to % SIDE - x0, dz = to / SIDE - z0;
    const s32 steps = 2 * std::max(std::abs(dx), std::abs(dz));
    for (s32 i = 1, last = from; i <= steps; i++) {
        const s32 x = (2 * (x0 * steps + dx * i) + steps) / (2 * steps), z = (2 * (z0 * steps + dz * i) + steps) / (2 * steps);
        const s32 n = z * SIDE + x;
        if (g.cost[n] || steep(last, n)) return false;
        last = n;
    }
    return true;
}
} // namespace

void ai_detour_reset() {
    for (u32 i = 0; i < PLACES * PLACE_SIZE; i += 4) mem_write32(AI_STUCK + i, 0);
}

u32 ai_gave_up(u32 unit) {
    if (const u32 p = place_of(unit)) {
        mem_write32(p + 4, USES);
        mem_write32(p + 20, 0);
    }
    return 0;
}

u32 ai_walks(u32 unit, u32 count) {
    const u32 p = place_of(unit);
    if (!p) return count;
    const u32 n = mem_read32(p + 20);
    if (!n || std::abs(s16_at(unit + 8) - s16_at(p + 16)) + std::abs(s16_at(unit + 12) - s16_at(p + 18)) > NO_WAY) {
        mem_write16(p + 16, mem_read16(unit + 8));
        mem_write16(p + 18, mem_read16(unit + 12));
        mem_write32(p + 20, 1);
        return count;
    }
    if (n >= LONG) return std::max(count, 54u);
    mem_write32(p + 20, n + 1);
    return count;
}

u32 ai_detour(u32 unit, u32 from, u32 to, u32 out) {
    const u32 p = place_of(unit);
    if (!p) return 0;
    mem_write32(p + 20, 0);
    const s32 tx = s16_at(to), tz = s16_at(to + 4);
    if (std::abs(tx - s16_at(from)) + std::abs(tz - s16_at(from + 4)) < NEAR) return 0;
    const u32 here = mem_read16(from) | (u32)mem_read16(from + 4) << 16, last_here = mem_read32(p + 8);
    if (std::abs((s16)here - (s16)last_here) + std::abs((s16)(here >> 16) - (s16)(last_here >> 16)) < CELL) {
        const u32 plans = mem_read32(p + 12) + 1;
        mem_write32(p + 12, plans % STANDING);
        if (plans == STANDING) mem_write32(p + 4, USES);
    } else {
        mem_write32(p + 8, here);
        mem_write32(p + 12, 0);
    }
    if (!mem_read32(p + 4)) return 0;
    mem_write32(p + 4, mem_read32(p + 4) - 1);

    g.x = s16_at(from), g.z = s16_at(from + 4);
    fill(unit);
    static s32 cost[SIDE * SIDE], back[SIDE * SIDE];
    std::fill(cost, cost + SIDE * SIDE, 0x7FFFFFFF);
    const s32 start = HALF * SIDE + HALF;
    typedef std::pair<s32, s32> Step;   // what it costs to get there, the cell: no two are equal, so the order is one
    std::priority_queue<Step, std::vector<Step>, std::greater<Step>> open;
    cost[start] = 0, back[start] = start;
    open.push({0, start});
    s32 best = start;
    s64 best_far = 0x7FFFFFFFFFFFll;
    while (!open.empty()) {
        const Step s = open.top();
        open.pop();
        const s32 n = s.second, x = n % SIDE, z = n / SIDE;
        if (s.first != cost[n]) continue;
        const s64 fx = g.at_x(n) - tx, fz = g.at_z(n) - tz, far2 = fx * fx + fz * fz;
        if (far2 < best_far) best_far = far2, best = n;
        for (s32 dz = -1; dz <= 1; dz++)
            for (s32 dx = -1; dx <= 1; dx++) {
                const s32 nx = x + dx, nz = z + dz, m = nz * SIDE + nx;
                if ((!dx && !dz) || nx < 0 || nz < 0 || nx >= SIDE || nz >= SIDE || !slow(m) || steep(n, m)) continue;
                if (dx && dz && (!slow(z * SIDE + nx) || !slow(nz * SIDE + x))) continue;
                const s32 c = s.first + (dx && dz ? 7 : 5) * slow(m);
                if (c >= cost[m]) continue;
                cost[m] = c, back[m] = n;
                open.push({c, m});
            }
    }
    if (best == start) return 0;

    // the first place to walk to: the farthest on the way there is a straight line to, but never so near that the game says
    // it is there already
    std::vector<s32> way;
    for (s32 n = best; n != start; n = back[n]) way.push_back(n);
    const size_t last = way.size() > AHEAD ? way.size() - AHEAD : 0;
    s32 next = way[last];
    for (size_t i = 0; i < last; i++)
        if (clear(start, way[i])) { next = way[i]; break; }
    // a straight way to the goal is the game's to walk: only so does it end where the buddy's weapon reaches
    if (next == best && best_far < (s64)CELL * CELL) return 0;
    mem_write16(out, (u16)g.at_x(next));
    mem_write16(out + 2, mem_read16(from + 2));
    mem_write16(out + 4, (u16)g.at_z(next));
    return out;
}
