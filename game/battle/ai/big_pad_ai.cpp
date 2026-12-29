// big_pad_ai.cpp - the computer's teams build on a custom level's pads of 3 x 3 squares (big_pad.cpp), European disc.
// A computer's buddies follow a table of states read from the disc. It decides what the team lacks (weapons, buddies, a
// vehicle) and gives the team one order at a time (+4 of the team), the number of a pile: 1 to 11, + 7 when it is blue.
// All that stays the game's. On a big pad an order can then become one of the six piles three crates long that give the
// same kind of toy, when the crates around and the buddies who carry them are enough and no enemy is near: orders 19 to
// 24 (+ 7 blue), a toy's place in the battle's list plus 1 as the game's own. The table knows only the game's orders, so
// it reads a new one as an old one of the same kind. The game fills an order's squares from the pad's corner; here a pile
// may stand anywhere on the pad, where most of it is there already, and its middle square is filled first, by a buddy
// who steps on the pad. An order that can't be finished (no crates, an enemy at the pad, squares out of reach) becomes the
// best pile that is already there. Teams with a player in them, and the game's own pads, are left as they are.
// What a team waits for is kept in the port's RAM, after the toys of the big piles.
#include "game/battle/crates/big_pad_routines.h"
#include "game/battle/memory/pad_table.h"
#include "game/console/psx.h"
#include "game/battle/maths/random_numbers.h"
#include "game/recompiled/rec.h"
#include "game/recompiled/region.h"
#include "game/battle/vehicles/turret_kit.h"
#include "ai_routines.h"

namespace {
const u32 ORDER = 4, ASKED = 8, CELL = 12, NUMBER = 52, MEMBERS = 56, LIST = 80, COUNT = 84, PAD = 216;   // of a team
const u32 X = 8, Z = 12, HELD = 572, CONTROL = 768, BY_PLAYER = 1, TEAM = 792, LAST = 0xFFFF;              // of a unit
const u32 AGENT_FACE = 20, AGENT_FILLS = 24, AGENT_STAND = 236;   // of a buddy's mind: two squares of the pad, a place
const u32 PAD_X = 184, PAD_Z = 186, GRID = 192, PAD_OFF = 308, PAD_TEAM = 324;
const u32 CRATE_BYTES = 240;
const u32 STATE = 80, NOT_FREE = 0x100C, FLAGS = 184, BLUE = 0x40, NOT_PLAIN = 0x88, SHAPE = 192, ONE_CRATE = 21;
const u32 ON_PAD = 196, PLACE = 200, NO_PAD = 0xFACEFACEu;
const u32 TOYS = ra(0x80117E94u), CLASS = 4, VEHICLE = 1, WEAPON = 2;   // the battle's toys; a toy's class, 3: a buddy
const u32 CLOCK = ra(0x800BDF9Cu);             // milliseconds
const u32 ENG_GROUND = ra(0x800A91BCu);        // a0 = a place: the ground's height there

const u32 WAITS = BIG_PAD_TOYS + 0x40, WAIT_BYTES = 12;   // per team: since when its pad has had as many crates, how many, the order
const u32 PATIENCE = 25000, NO_CRATES = 8000, TO_JOIN = 1500;  // so long without a new crate, with none left to bring, for full squares to be one pile
const int SQUARE = 256, HALF = 128, NEAR = 6 * SQUARE;    // an enemy this near to the pad's edge
const int CARRY = 6, COMING = 4;               // crates a buddy may have to bring for a new pile, and that fall meanwhile
const u32 FIRST_NEW = 19, NEW_PILES = 6, MEGA = 7;

struct Pile { u32 order; int w, h, d; };       // red; w at least d
const Pile PILES[] = {{1, 1, 1, 1}, {3, 1, 2, 1}, {2, 2, 1, 1}, {7, 2, 2, 1}, {6, 2, 1, 2}, {11, 2, 2, 2},
                      {19, 3, 1, 1}, {20, 3, 2, 1}, {21, 3, 1, 2}, {22, 3, 2, 2}, {23, 3, 1, 3}, {24, 3, 2, 3}};   // the bigger the later

struct Box { int x, z, w, h, d, there; };      // squares of a pad, and how many of its crates are there; w 0: none

int at16(u32 a) { return (s16)mem_read16(a); }
int far(int a, int b) { return a < b ? b - a : a - b; }
bool is_new(u32 order) { return order >= FIRST_NEW; }

const Pile* pile_of(u32 order) {
    for (const Pile& p : PILES)
        if (order == p.order || order == p.order + MEGA) return &p;
    return nullptr;
}

const Pile* pile_of_crate(u32 crate) {
    const u32 s = mem_read16(crate + SHAPE);
    const int w = s & 3, h = s >> 2 & 3, d = s >> 4 & 3;
    for (const Pile& p : PILES)
        if (p.h == h && ((p.w == w && p.d == d) || (p.w == d && p.d == w))) return &p;
    return nullptr;
}

u32 crate_at(u32 pad, int x, int y, int z) { return mem_read32(pad + GRID + 4 * (u32)(x + 3 * z + 9 * y)); }
int height(u32 pad, int x, int z) { return crate_at(pad, x, 1, z) ? 2 : crate_at(pad, x, 0, z) ? 1 : 0; }
int crates_on(u32 pad) {
    int n = 0;
    for (int i = 0; i < 9; i++) n += height(pad, i % 3, i / 3);
    return n;
}

template <class F> void each_member(u32 team, F f) {
    for (u32 i = mem_read32(team + LIST + 8); i != LAST; i = mem_read16(mem_read32(team + LIST + 12) + 2 * i)) f(mem_read32(team + MEMBERS + 4 * i));
}

// the team's pad when it is a big one and only the computer moves the team's buddies, else 0
u32 ai_pad(u32 team) {
    const u32 pad = big_pad() ? mem_read32(team + PAD) : 0;
    bool player = false;
    if (pad) each_member(team, [&](u32 u) { player |= mem_read32(u + CONTROL) == BY_PLAYER; });
    return player ? 0 : pad;
}

// a buddy of another team is close to the pad
bool attacked(u32 team, u32 pad) {
    const int x = at16(pad + PAD_X) + 3 * HALF, z = at16(pad + PAD_Z) + 3 * HALF;
    bool near = false;
    for (u32 i = 0, n = pads_in_battle(); i < n; i++) {
        const u32 other = mem_read32(pad_at(i) + PAD_TEAM);
        if (other && other != team)
            each_member(other, [&](u32 u) { near |= far(at16(u + X), x) < NEAR + 3 * HALF && far(at16(u + Z), z) < NEAR + 3 * HALF; });
    }
    return near;
}

// single crates the team can count on: the free ones, those as near to other pads shared with them, and the ones in its hands
int crates_around(u32 team, u32 pad) {
    int all = 0, own = 0, pads = 0, held = 0;
    const u32 n = pads_in_battle();
    for (u32 i = 0; i < n; i++) pads += !mem_read32(pad_at(i) + PAD_OFF);
    const u32 crates = crates_at(), places = crates_most();
    for (u32 i = 0; i < places; i++) {
        const u32 e = crates + i * CRATE_BYTES;
        if (mem_read16(e + SHAPE) != ONE_CRATE || (mem_read32(e + STATE) & NOT_FREE) || mem_read32(e + ON_PAD) != NO_PAD ||
            (mem_read32(e + FLAGS) & NOT_PLAIN)) continue;
        const int x = at16(e + X), z = at16(e + Z);
        const auto way = [&](u32 p) { return far(at16(p + PAD_X), x) + far(at16(p + PAD_Z), z); };
        bool mine = true;
        for (u32 k = 0; k < n; k++) {
            const u32 p = pad_at(k);
            if (p != pad && !mem_read32(p + PAD_OFF) && way(p) < 2 * way(pad)) mine = false;
        }
        (mine ? own : all)++;
    }
    each_member(team, [&](u32 u) { held += mem_read32(u + HELD) != 0; });
    return own + all / (pads ? pads : 1) + held;
}

bool way_in(u32 pad) { return !height(pad, 1, 0) || !height(pad, 0, 1) || !height(pad, 2, 1) || !height(pad, 1, 2); }

// where on the pad to build the pile: where most of its crates are. w 0: nowhere, its middle square is walled in
Box best_box(u32 pad, const Pile& p) {
    Box best{0, 0, 0, 0, 0, -1};
    for (int turned = 0; turned < (p.w == p.d ? 1 : 2); turned++) {
        Box b{0, 0, turned ? p.d : p.w, p.h, turned ? p.w : p.d, 0};
        for (b.z = 0; b.z + b.d <= 3; b.z++)
            for (b.x = 0; b.x + b.w <= 3; b.x++) {
                b.there = 0;
                bool middle = false, fits = true;
                for (int z = b.z; z < b.z + b.d; z++)
                    for (int x = b.x; x < b.x + b.w; x++) {
                        const int h = height(pad, x, z);
                        fits &= h <= b.h;              // no lower pile under a crate that is there
                        b.there += h;
                        middle |= x == 1 && z == 1 && h < b.h;
                    }
                if (fits && (!middle || way_in(pad)) && b.there > best.there) best = b;
            }
    }
    return best;
}

// the first square of the pile on the pad to break for this order (0: the biggest one), -1: there is none
int pile_there(u32 pad, u32 order) {
    const Pile *want = order ? pile_of(order) : nullptr, *best = nullptr;
    int at = -1;
    for (int i = 0; i < 9; i++) {
        const u32 e = crate_at(pad, i % 3, 0, i / 3);
        const Pile* p = e ? pile_of_crate(e) : nullptr;
        if (!p || (want ? p != want : best && p <= best)) continue;
        best = p;
        at = i;
        if (want) break;
    }
    return at;
}

u32 wait_of(u32 team) { return WAITS + WAIT_BYTES * (mem_read16(team + NUMBER) & 7); }

// the order can't be finished: it becomes the best pile there is, or none, and the buddies choose again
void settle_for_less(u32 team, u32 pad) {
    const int at = pile_there(pad, 0);
    const u32 e = at < 0 ? 0 : crate_at(pad, at % 3, 0, at / 3);
    mem_write32(team + ORDER, e ? pile_of_crate(e)->order + (mem_read32(e + FLAGS) & BLUE ? MEGA : 0) : 0);
    if (!e) mem_write32(team + ASKED, 0);
}

// milliseconds since the order was given or the crates on the pad changed
u32 waited(u32 team, u32 pad) {
    const u32 w = wait_of(team), now = mem_read32(CLOCK), order = mem_read32(team + ORDER), there = (u32)crates_on(pad);
    if (mem_read32(w + 8) != order || mem_read32(w + 4) != there) {
        mem_write32(w, now);
        mem_write32(w + 4, there);
        mem_write32(w + 8, order);
    }
    return now - mem_read32(w);
}
} // namespace

// The table of states gives the unit's team an order: the pile it is to build. A big pile of the same kind of toy may take
// its place, by chance as the game's own choices
u32 big_pad_order(u32 team, u32 order) {
    const u32 pad = ai_pad(team);
    const Pile* old = pile_of(order);
    if (!pad || !old || order != old->order || is_new(order) || attacked(team, pad)) return order;
    // a bigger pile left on the pad is there for the taking
    const int left = pile_there(pad, 0);
    const Pile* ready = left < 0 ? nullptr : pile_of_crate(crate_at(pad, left % 3, 0, left / 3));
    if (ready && ready->w * ready->h * ready->d > old->w * old->h * old->d) return ready->order;
    const bool buddy = order == 3 || order == 7, vehicle = order == 11;
    const int around = crates_around(team, pad), hands = CARRY * (int)mem_read32(team + COUNT);
    u32 can[1 + NEW_PILES] = {order}, n = 1;
    for (u32 o = FIRST_NEW; o < FIRST_NEW + NEW_PILES; o++) {
        const u32 toy = mem_read32(big_pad_toy(TOYS + 4 * (o - 1)));
        if (!toy) continue;
        // a turret arms the team: the game's own piles that give one are its weapons' too
        const u32 kind = mem_read32(toy + CLASS);
        const bool turret = turret_kits::is_turret(toy);
        if (turret ? buddy || vehicle || !turret_kits::has_room(team) : buddy ? kind <= WEAPON : kind != (vehicle ? VEHICLE : WEAPON)) continue;
        const Pile& p = *pile_of(o);
        const Box b = best_box(pad, p);
        const int more = p.w * p.h * p.d - b.there;
        if (b.w && more <= around + COMING && more <= hands) can[n++] = o;
    }
    if (n == 1) return order;
    return can[maths::random_number() % n];
}

// an order as the table of states knows it: a new one's kind, by the toy it builds
u32 big_pad_known(u32 order) {
    if (!big_pad() || !is_new(order)) return order;
    const Pile* p = pile_of(order);
    const u32 mega = p && order != p->order ? MEGA : 0, toy = p ? mem_read32(big_pad_toy(TOYS + 4 * (order - 1))) : 0;
    const u32 kind = toy ? mem_read32(toy + CLASS) : VEHICLE;
    return mega + (kind == WEAPON || turret_kits::is_turret(toy) ? 6 : kind == VEHICLE ? 11 : 7);
}

// The weapon a buddy has, as the table of states knows it. Its builder with a weapon goes on to an order by the few that
// the game's own levels give their toys with; any other left it there for good, and the big piles give those too
u32 big_pad_weapon(u32 weapon) {
    return big_pad() && (weapon == 5 || weapon == 7 || (weapon >= 10 && weapon != 13)) ? 9 : weapon;
}

// ... its sides. false: a game's order
bool big_pad_sides(u32 order, u32& wide, u32& high, u32& deep) {
    const Pile* const pile = big_pad() && is_new(order) ? pile_of(order) : nullptr;
    if (!pile) return false;
    wide = (u32)pile->w;
    high = (u32)pile->h;
    deep = (u32)pile->d;
    return true;
}
// ... for GAME 800E4C50: a0 = the order, a1, a2, a3 = room for them
bool big_pad_shape(CPU* c) {
    u32 wide, high, deep;
    if (!big_pad_sides(c->r[4] & 0xFFFF, wide, high, deep)) return false;
    mem_write16(c->r[5], (u16)wide);
    mem_write16(c->r[6], (u16)high);
    mem_write16(c->r[7], (u16)deep);
    return true;
}

// ... true: a red one, that can become blue
bool big_pad_red(u32 order) { return big_pad() && is_new(order) && pile_of(order) && order == pile_of(order)->order; }

// Is the order's pile complete (ENG 80079260: a0 = the team; v0 = the square to fill next, -1 when it is). false: the game's
// own answer is good
bool big_pad_done(CPU* c) {
    const u32 team = c->r[4], pad = ai_pad(team), order = mem_read32(team + ORDER);
    const Pile* p = pile_of(order);
    if (!pad || !p) return false;
    u32 next = LAST;
    if (pile_there(pad, order) < 0) {
        const Box b = best_box(pad, *p);
        const u32 wait = waited(team, pad);
        if (!b.w || (b.there == p->w * p->h * p->d && wait > TO_JOIN) ||
            (is_new(order) && (wait > PATIENCE || (wait > NO_CRATES && !crates_around(team, pad)) || (b.there && attacked(team, pad)))))
            settle_for_less(team, pad);
        if (mem_read32(team + ORDER) == order || !mem_read32(team + ORDER)) next = 0;
    }
    c->r[2] = next == LAST ? ~0u : next;
    mem_write32(team + CELL, c->r[2]);
    return true;
}

// ... the pile the unit goes to break; crate: the game's choice, the one in the pad's corner
u32 big_pad_break(u32 unit, u32 crate) {
    const u32 team = mem_read32(unit + TEAM), pad = ai_pad(team);
    const int at = pad ? pile_there(pad, mem_read32(team + ORDER)) : -1;
    return at < 0 ? crate : crate_at(pad, at % 3, 0, at / 3);
}

// Where a buddy puts the crate it holds (ENG 80079370: a0 = its team, a1 = the buddy, a2 = its mind): the square it is to
// face and the one that is filled then, and where to stand for it: beside the pad, or on a free square at its edge for the
// middle one. false: the game's own answer is good
bool big_pad_put(CPU* c) {
    const u32 team = c->r[4], unit = c->r[5], agent = c->r[6], pad = ai_pad(team);
    const Pile* p = pile_of(mem_read32(team + ORDER));
    if (!pad || !p) return false;
    static const int SIDES[4][2] = {{0, -1}, {-1, 0}, {1, 0}, {0, 1}};
    const Box b = best_box(pad, *p);
    const int px = at16(pad + PAD_X) + HALF, pz = at16(pad + PAD_Z) + HALF;
    int best = 0x7FFFFFFF, cell = -1, sx = 0, sz = 0;
    for (int z = b.z; z < b.z + b.d; z++)
        for (int x = b.x; x < b.x + b.w; x++) {
            const int h = height(pad, x, z);
            if (h >= b.h) continue;
            const bool middle = x == 1 && z == 1;
            for (const int* s : SIDES) {
                const int tx = x + s[0], tz = z + s[1];
                const bool on = tx >= 0 && tx < 3 && tz >= 0 && tz < 3;
                if (on && (!middle || height(pad, tx, tz))) continue;
                const int mx = px + tx * SQUARE, mz = pz + tz * SQUARE;
                const int way = far(mx, at16(unit + X)) + far(mz, at16(unit + Z)) - (middle ? 0x100000 : 0);
                if (way >= best) continue;
                best = way;
                cell = x + 3 * z + 9 * h;
                sx = mx;
                sz = mz;
            }
        }
    mem_write32(agent + AGENT_FACE, (u32)cell);
    if (cell < 0) return true;
    mem_write32(agent + AGENT_FILLS, (u32)cell);
    const CPU keep = *c;
    const u32 at = agent + AGENT_STAND;
    mem_write16(at, (u16)sx);
    mem_write16(at + 4, (u16)sz);
    c->r[4] = at;
    c->r[31] = ra(0x800E4B20u);
    c->r[29] -= 32;
    rec_lookup(ENG_GROUND)(c);
    mem_write16(at + 2, (u16)c->r[2]);
    *c = keep;
    return true;
}
