// big_pad.cpp - a custom level's pads of 3 x 3 squares ("pad_size": 3 in its manifest; docs/TBMAP_FORMAT.md).
// The game's pads are 2 x 2, but the list of crates each one keeps has room for 3 x 3 (3 high), and so has the table
// that says which piles join. What was missing is here: every square can be reached by hand, the squares may lie off the
// ground's own grid (the pad's picture is made of whole tiles, so its centre is a tile's), only piles in line join, and
// the six piles three crates long build toys of their own. Those toys are the last 6 pairs of the manifest's "crates";
// they are kept in the port's RAM as places 18 to 30 of the battle's list of toys, which has 18, and the game's loaders
// of the models go through them too (recomp/region_*.inc). Without "pad_size" none of this changes anything.
#include <algorithm>
#include <cstring>
#include <vector>
#include "psx.h"
#include "rec.h"
#include "region.h"

const std::vector<std::pair<int, int>>* pack_big_pad();   // cdrom.cpp: the picked level's crates, null when its pads are the game's

namespace {
const u32 TOYS = ra(0x80117E94u), GAME_PLACES = 18;      // a pointer to each toy's record, 0 none
const u32 TOY_RECORDS = ra(0x800BC32Cu), TOY_BYTES = 24; // TOYS.BIN's records: +4 class, +8 index in the class
const u32 PLACED_COUNT = ra(0x800BB408u), PLACED_LIST = ra(0x800BB410u);   // the placed vehicles (placed_tank.cpp)
const u32 CLASS_VEHICLE = 1, CLASSES = 4;
const u32 NEW_PILES = 6, MEGA = 7;                       // a blue pile's toy is 7 places after the red one's
const u32 MORE_PLACES = NEW_PILES + MEGA;
const u32 BIGGEST_OLD = 10;                              // the place of the toy of 2 x 2 x 2 crates
const u32 MAX_VEHICLES = 8, MAX_OTHERS = 12;             // toys the game's lists of what to load have room for

const u32 PADS = ra(0x801166A0u), PAD_COUNT = ra(0x8011669Cu), PAD_BYTES = 328, NO_PAD = 0xFACEFACEu;
const u32 PAD_X = 184, PAD_Z = 186, PAD_W = 188, PAD_D = 190, PAD_GRID = 192, PAD_OFF = 308;
const int SQUARE = 256, BIG = 3 * SQUARE, HALF = 128;
const u32 TEAM = 792, TEAM_PAD = 216, FACING = 18, X = 8, Z = 12;   // of a unit; X and Z of a crate too
const u32 FLAGS = 184, SHAPE = 192, ON_PAD = 196, PLACE = 200, BODY = 104, BODY_KIND = 16, BOX = 3;   // of a crate
const u32 JUST_PUT = 1, REFUSED = 2, GOES = 4, BLUE = 0x40, STILL = 0x100;

const u32 ENG_MARK_TILE = ra(0x800A5500u);     // a0, a1 = x, z, a2 = 1: the ground's tile there is a pad's, 0: no more
const u32 GAME_FILL = ra(0x800E3908u);         // a0 = a pad, a1 = a pile: its squares hold a2
const u32 GAME_MAKE_BLUE = ra(0x800E6C94u);    // a0 = a crate
const u32 ENG_BODY_SIZE = ra(0x8007EBD0u);     // a0 = a body, a1 = its three sides
const u32 ENG_BODY_OFFSET = ra(0x8007E978u);   // a0 = a body, a1 = its centre from its place

int at16(u32 a) { return (s16)mem_read16(a); }

u32 call(CPU* c, u32 fn, u32 a0, u32 a1, u32 a2) {
    c->r[4] = a0;
    c->r[5] = a1;
    c->r[6] = a2;
    c->r[31] = ra(0x800E4B20u);
    rec_lookup(fn)(c);
    return c->r[2];
}

struct Pile { int x, y, z, w, h, d; };         // in squares of its pad, y up

Pile pile_at(u32 crate) {
    const u32 s = mem_read16(crate + SHAPE), p = mem_read32(crate + PLACE);
    return {(int)(p & 255), (int)(p >> 8 & 255), (int)(p >> 16 & 255), (int)(s & 3), (int)(s >> 2 & 3), (int)(s >> 4 & 3)};
}

u32 square(u32 pad, int x, int y, int z) { return mem_read32(pad + PAD_GRID + 4 * (u32)(x + 3 * z + 9 * y)); }

// the crates of box, a whole pile of them: false when a square is empty or a pile sticks out
bool whole(u32 pad, const Pile& b, std::vector<u32>& crates) {
    crates.clear();
    for (int y = b.y; y < b.y + b.h; y++)
        for (int z = b.z; z < b.z + b.d; z++)
            for (int x = b.x; x < b.x + b.w; x++) {
                const u32 e = square(pad, x, y, z);
                if (!e || (mem_read32(e + FLAGS) & (GOES | REFUSED))) return false;
                if (std::find(crates.begin(), crates.end(), e) != crates.end()) continue;
                const Pile p = pile_at(e);
                if (p.x < b.x || p.y < b.y || p.z < b.z || p.x + p.w > b.x + b.w || p.y + p.h > b.y + b.h || p.z + p.d > b.z + b.d) return false;
                crates.push_back(e);
            }
    return true;
}

// v on the ground's grid of squares, as the game puts a crate down
int ground_grid(int v) { return (v | HALF) & -HALF; }

// the nearest place of that grid for a crate beside from..to, v being outside of it
int beside(int v, int from, int to) {
    int at = ground_grid(v < (from + to) / 2 ? from - HALF : to + HALF);
    while (v < (from + to) / 2 ? at > from - HALF : at < to + HALF) at += v < (from + to) / 2 ? -SQUARE : SQUARE;
    return at;
}

// where a crate let go at x, z comes to stand: a pad's square, or the ground's, which never half covers a pad
void settle(int& x, int& z) {
    const int gx = ground_grid(x), gz = ground_grid(z);
    for (u32 i = 0, n = mem_read32(PAD_COUNT); i < n; i++) {
        const u32 pad = PADS + i * PAD_BYTES;
        const int px = at16(pad + PAD_X), pz = at16(pad + PAD_Z);
        if (mem_read32(pad + PAD_OFF)) continue;
        const bool in_x = x >= px && x < px + BIG, in_z = z >= pz && z < pz + BIG;
        if (in_x && in_z) {
            x = px + (x - px) / SQUARE * SQUARE + HALF;
            z = pz + (z - pz) / SQUARE * SQUARE + HALF;
            return;
        }
        if (gx <= px - HALF || gx >= px + BIG + HALF || gz <= pz - HALF || gz >= pz + BIG + HALF) continue;
        x = in_x ? gx : beside(x, px, px + BIG);
        z = in_x ? beside(z, pz, pz + BIG) : gz;
        return;
    }
    x = gx;
    z = gz;
}

u32 toy_at(u32 place) { return mem_read32(big_pad_toy(TOYS + 4 * place)); }

// more of this toy's class than the battle can load, counted as the game's loaders do: every place of the list, twice
// the same toy too, then the placed vehicles of kinds that are not there yet
bool too_many(u32 toy) {
    const u32 kind = mem_read32(toy + 4);
    std::vector<u32> list;
    for (u32 i = 0; i < GAME_PLACES + MORE_PLACES; i++)
        if (const u32 t = toy_at(i))
            if (mem_read32(t + 4) == kind) list.push_back(mem_read16(t + 8));
    if (kind == CLASS_VEHICLE)
        for (u32 i = 0, n = mem_read16(PLACED_COUNT); i < n; i++) {
            const u32 v = mem_read16(mem_read32(PLACED_LIST) + 8 * i + 6);
            if (std::find(list.begin(), list.end(), v) == list.end()) list.push_back(v);
        }
    return list.size() > (kind == CLASS_VEHICLE ? MAX_VEHICLES : MAX_OTHERS);
}
} // namespace

bool big_pad() { return pack_big_pad() != nullptr; }
u32 big_pad_width(u32 width) { return big_pad() ? (u32)BIG : width; }
u32 big_pad_more() { return big_pad() ? MORE_PLACES : 0; }

// the address of a place of the list of toys: the ones after the game's own are the port's
u32 big_pad_toy(u32 at) { return big_pad() && at >= TOYS + 4 * GAME_PLACES ? BIG_PAD_TOYS + (at - TOYS - 4 * GAME_PLACES) : at; }

// the battle's toys were read: the big piles' are added
void big_pad_toys() {
    const auto* crates = pack_big_pad();
    if (!crates) return;
    for (u32 i = 0; i < MORE_PLACES; i++) mem_write32(BIG_PAD_TOYS + 4 * i, 0);
    for (u32 i = 0; i < NEW_PILES; i++) {
        const auto& pair = (*crates)[NEW_PILES + i];
        mem_write32(BIG_PAD_TOYS + 4 * i, mem_read32(TOY_RECORDS) + (u32)pair.first * TOY_BYTES);
        mem_write32(BIG_PAD_TOYS + 4 * (i + MEGA), mem_read32(TOY_RECORDS) + (u32)pair.second * TOY_BYTES);
    }
}

// ... and so are the vehicles on the map: the big piles' toys there is no room for are left out, the biggest pile's first
void big_pad_fit() {
    if (!big_pad()) return;
    for (u32 k = 2 * NEW_PILES; k-- > 0;) {
        const u32 at = BIG_PAD_TOYS + 4 * (k / 2 + (k & 1 ? MEGA : 0)), toy = mem_read32(at);
        if (!too_many(toy)) continue;
        plog("pad_size 3: no room for the %s toy of big pile %u: a battle has at most %u vehicles and turrets, %u of buddies and %u "
             "of weapons; the pile gives what 2 x 2 x 2 crates do\n", k & 1 ? "mega" : "normal", k / 2 + 1, MAX_VEHICLES, MAX_OTHERS, MAX_OTHERS);
        mem_write32(at, 0);
    }
}

// the place of the toy a pile builds (place: by the game's table; + 7 when it is blue)
u32 big_pad_item(u32 crate, u32 place) {
    if (!big_pad()) return place;
    const u32 s = mem_read16(crate + SHAPE), w = s & 3, h = s >> 2 & 3, d = s >> 4 & 3;
    if ((w != 3 && d != 3) || h < 1 || h > 2) return place;
    const u32 at = GAME_PLACES + 2 * ((w == 3 ? d : w) - 1) + h - 1;
    return toy_at(at + (mem_read32(crate + FLAGS) & BLUE ? MEGA : 0)) ? at : BIGGEST_OLD;
}

// a pad is set up, or destroyed: the ground's tiles under it (the game does the four of its own pad)
void big_pad_tiles(CPU* c, u32 pad, u32 on) {
    if (!big_pad()) return;
    const CPU keep = *c;
    for (int z = 0; z < 3; z++)
        for (int x = 0; x < 3; x++)
            call(c, ENG_MARK_TILE, (u32)(at16(pad + PAD_X) + x * (BIG / 2 - (x == 2))), (u32)(at16(pad + PAD_Z) + z * (BIG / 2 - (z == 2))), on);
    *c = keep;
}

// the tiles that take the team's colour: a pad's first column or row of them and the next; here the third counts as that
u32 big_pad_tile(u32 tile, u32 first) { return big_pad() && tile == first + 2 ? first + 1 : tile; }

// Where a unit would put the crate it holds (ENG 800ABA10): s1 = the unit, s0 = room for the place, a1 = how far ahead,
// t0 = the sines. On its own pad, the square ahead of it, a little closer than elsewhere as on the game's pads
bool big_pad_aim(CPU* c) {
    if (!big_pad()) return false;
    const u32 unit = c->r[17], at = c->r[16], pad = mem_read32(mem_read32(unit + TEAM) + TEAM_PAD);
    if (!pad) return true;
    const int px = at16(pad + PAD_X), pz = at16(pad + PAD_Z), x = at16(at), z = at16(at + 4);
    if (x <= px - HALF || x >= px + BIG + HALF || z <= pz - HALF || z >= pz + BIG + HALF) return true;
    const u32 sines = c->r[8] + 4 * (mem_read16(unit + FACING) & 0xFFF);
    const int ahead = (s32)c->r[5] - 64;
    const int nx = at16(unit + X) + (at16(sines) * ahead >> 12), nz = at16(unit + Z) + (at16(sines + 2) * ahead >> 12);
    mem_write16(at, (u16)std::min(std::max(nx, px), px + BIG - 1));
    mem_write16(at + 4, (u16)std::min(std::max(nz, pz), pz + BIG - 1));
    return true;
}

// a crate at the place at +8 or at itself (x, z at 0 and 4) comes to stand: its x, z as the game's code goes on with them
void big_pad_settle(u32 at, u32& rx, u32& rz) {
    if (!big_pad()) return;
    int x = at16(at), z = at16(at + 4);
    settle(x, z);
    rx = (u32)x;
    rz = (u32)z;
}

// how far from a pile's middle a crate falls onto it, on one axis (0 x, 1 z)
u32 big_pad_reach(u32 crate, u32 axis) { return (mem_read16(crate + SHAPE) >> 4 * axis & 3) == 3 ? (u32)(SQUARE + HALF) : (u32)SQUARE; }

// two piles that touch but are not in line: the game's table goes by their shapes alone, enough on a pad of 2 x 2
bool big_pad_apart(u32 a, u32 b, u32 side) {
    if (!big_pad()) return false;
    const Pile p = pile_at(a), q = pile_at(b);
    return (side < 0x10 && p.y != q.y) || ((side & 0x33) && p.z != q.z) || ((side & 0x3C) && p.x != q.x);
}

// The pile s2 joins no other one as it is (GAME 800E5EB4). When it is part of a bigger full box of whole piles (four
// that go round a crate in the middle, say), they all become one: true, the pile is no more or has changed
bool big_pad_join(CPU* c) {
    const u32 crate = c->r[18];
    if (!big_pad() || (mem_read32(crate + FLAGS) & GOES)) return false;
    const u32 pad = PADS + mem_read32(crate + ON_PAD) * PAD_BYTES;
    const Pile p = pile_at(crate);
    std::vector<u32> crates, all;
    Pile b{};
    int most = p.w * p.h * p.d;
    for (int h = 1; h <= 2; h++)
        for (int d = 1; d <= 3; d++)
            for (int w = 1; w <= 3; w++)
                for (int y = 0; y + h <= 2; y++)
                    for (int z = 0; z + d <= 3; z++)
                        for (int x = 0; x + w <= 3; x++) {
                            const Pile t{x, y, z, w, h, d};
                            if (w * h * d <= most || !whole(pad, t, crates) || std::find(crates.begin(), crates.end(), crate) == crates.end()) continue;
                            most = w * h * d;
                            b = t;
                            all = crates;
                        }
    if (all.empty()) return false;
    const CPU keep = *c;
    const u32 one = square(pad, b.x, b.y, b.z), at = c->r[29] - 48;
    c->r[29] -= 96;
    bool blue = false;
    for (u32 e : all) {
        const u32 flags = mem_read32(e + FLAGS);
        blue |= (flags & BLUE) != 0;
        if (e == one) continue;
        mem_write32(e + ON_PAD, NO_PAD);
        mem_write32(e + FLAGS, (flags | GOES) & ~(JUST_PUT | REFUSED));
    }
    mem_write16(one + SHAPE, (u16)(b.w | b.h << 2 | b.d << 4));
    mem_write16(one + X, (u16)(at16(pad + PAD_X) + b.x * SQUARE + b.w * HALF));
    mem_write16(one + Z, (u16)(at16(pad + PAD_Z) + b.z * SQUARE + b.d * HALF));
    call(c, GAME_FILL, pad, one, one);
    if (blue && !(mem_read32(one + FLAGS) & BLUE)) call(c, GAME_MAKE_BLUE, one, 0, 0);
    if (!(mem_read32(one + FLAGS) & STILL)) mem_write32(one + FLAGS, mem_read32(one + FLAGS) | JUST_PUT);
    mem_write32(one + BODY + BODY_KIND, BOX);
    const int side[3] = {b.w * SQUARE - 20, b.h * SQUARE - 20, b.d * SQUARE - 20};
    for (u32 i = 0; i < 4; i++) mem_write16(at + 2 * i, (u16)(i < 3 ? side[i] : 0));
    call(c, ENG_BODY_SIZE, one + BODY, at, 0);
    for (u32 i = 0; i < 4; i++) mem_write16(at + 2 * i, (u16)(i == 1 ? -side[1] / 2 : 0));
    call(c, ENG_BODY_OFFSET, one + BODY, at, 0);
    *c = keep;
    return true;
}
