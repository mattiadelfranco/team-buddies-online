// crates_pads.cpp - the rewrite of the crates (crates.h), fourth part: crates on a team's pad, and how they become piles.
//
// A crate that comes down over a pad takes the lowest free place of the square it is over, two crates high at most. At
// its next step it looks at what stands against its six sides. Two piles become one when together they are a full box the
// game knows (the table JOINS says which): one of the two grows, the other one is removed. That goes on, a step at a
// time, until nothing fits any more: then the pile shows what it will give, and makes a sound.
//
// The port's changes to the game's own routines that are part of these: turrets in crates join nothing (turret_kit.cpp),
// and on a custom level's pads of 3 x 3 squares only piles in line join, more than two can become one at a time, and the
// long piles give toys of their own (big_pad.cpp).
#include "crates.h"
#include "psx.h"

using namespace crates;

namespace {
const u32 PADS = ra(0x801166A0u);
const u32 PAD_COUNT = ra(0x8011669Cu);
const u32 CLOCK = ra(0x800BDF9Cu);                // the battle's, for when something happened
const u32 PLAYER_TEAMS = ra(0x800BDFBCu);         // so many teams, the first ones, have a person playing
const u32 RULES = ra(0x8004D904u);                // of this battle, a bit each
const u32 ALL_CRATES_BLUE = 0x08000000;           // on a pad every crate counts as a blue one
const u32 PILE_KINDS = ra(0x80118A84u);           // s16: the kind of pile for each crate::sides, from SINGLE on; -1 none
const u32 JOINS = ra(0x80119C2Cu);                // a byte for each two shapes: the sides (Side) on which they join
const u32 JOINS_ROW = 42;                         // shapes in a row of it, from SINGLE on

const u32 LAYERS = 2;                             // how high crates are stacked by hand
const u32 BLUE_KINDS = 7;                         // a pile with a blue crate in it is of a kind this much further on

// Routines of the game that are called from here.
const u32 ENG_GROUND_HEIGHT = ra(0x800A91BCu);    // (a place): the ground's height there
const u32 ENG_COUNT_FOR_TEAM = ra(0x8007AA5Cu);   // (team, what, how many): for the numbers at the battle's end
const u32 CRATES_PUT = 1;
const u32 ENG_SET_FREE_BUILD = ra(0x8007772Cu);   // (team, does it build freely)
const u32 ENG_BODY_SIZE = ra(0x8007EBD0u);        // (body, three sides): of a box
const u32 ENG_BODY_OFFSET = ra(0x8007E978u);      // (body, vector): body::OFFSET
const u32 ENG_MARK_TILE = ra(0x800A5500u);        // (x, z, on): the ground's tile there is a pad's
const u32 ENG_SMALL_EFFECT = ra(0x800843E4u);     // (): room for one, 0 when there is none
const u32 ENG_BLAST_MARK = ra(0x80087178u);       // (small effect, place, size, how much higher)
const u32 ENG_CRATER = ra(0x800AC1F0u);           // (place, reach, how dark, how deep): the ground is burnt and dug out
const u32 ENG_EFFECT = ra(0x80084314u);           // (): room for one, 0 when there is none
const u32 ENG_SHOW_ICON  = ra(0x80086228u);       // (effect, place, 0, kind, size, icon, colour, 0)
const u32 SYS_SOUND = ra(0x800402E0u);            // (sound, place, loudness)
const u32 SOUND_PILE = 7;
const u32 SOUND_BLUE_PILE = 8;
const u32 FULL_LOUDNESS = 4095;

// The side of a crate on which another one stands against it, as the bits of JOINS.
enum Side : u32 {
    SIDE_LESS_X = 1,
    SIDE_MORE_X = 2,
    SIDE_LESS_Z = 4,
    SIDE_MORE_Z = 8,
    SIDE_ABOVE = 16,
    SIDE_BELOW = 32
};

struct Vector {
    s16 x, y, z;
};

void write_vector(u32 at, Vector vector) {
    position::x.set(at, vector.x);
    position::y.set(at, vector.y);
    position::z.set(at, vector.z);
}

u32 sides_of(Box box) { return box.wide | box.high << 2 | box.deep << 4; }

bool pad_holds(u32 pad, s32 x, s32 z) {
    const s32 from_x = pad::x(pad);
    const s32 from_z = pad::z(pad);
    if (pad::off(pad)) return false;
    const bool along_x = x >= from_x && x < from_x + (u16)pad::width(pad);
    const bool along_z = z >= from_z && z < from_z + (u16)pad::depth(pad);
    return along_x && along_z;
}

// The number of the pad under a place, NO_PAD when there is none.
u32 pad_under(s32 x, s32 z) {
    const u32 count = mem_read32(PAD_COUNT);
    for (u32 number = 0; number < count; number++)
        if (pad_holds(pad_record(number), x, z)) return number;
    return crate::NO_PAD;
}

// At its next step the crate looks for piles to join.
void look_for_piles(u32 crate) {
    const u32 flags = crate::flags(crate);
    if (!(flags & crate::STAYS)) crate::flags.set(crate, flags | crate::PUT_ON_PAD);
}

} // namespace

namespace crates {
// It stands on a full place: it falls again, and moves off to the side.
void slide_off_pad(u32 crate) {
    const s16 push = 30;
    const s16 speed_down = 128;
    crate::push.set(crate, push);
    position::y.set(crate + crate::SPEED, speed_down);
    crate::flags.set(crate, crate::flags(crate) | crate::REFUSED);
}

// The pile's shape for collisions: a box, a little smaller than its crates, its middle half its height up.
void shape_as_box(CPU* c, u32 pile) {
    const s32 gap = 20;
    const u32 body = pile + crate::BODY;
    const Box box = box_of(crate::sides(pile));
    Vector size;
    size.x = (s16)(box.wide * SQUARE - gap);
    size.y = (s16)(box.high * SQUARE - gap);
    size.z = (s16)(box.deep * SQUARE - gap);

    const StackRoom stack(c, 32);
    const u32 vector = stack.at(16);
    body::shape.set(body, body::BOX);
    write_vector(vector, size);
    call_game(c, ENG_BODY_SIZE, body, vector);
    mem_write32(vector + 4, 0);                      // the game copies the two unused bytes too
    write_vector(vector, {0, (s16)(-size.y / 2), 0});
    call_game(c, ENG_BODY_OFFSET, body, vector);
}

// The height of the highest point of a body. The game leaves a body without a shape at height 0.
s16 top_of(u32 body) {
    const u32 middle = position::y(body + body::POSITION);
    switch (body::shape(body)) {
        case body::BALL: return (s16)(middle - body::radius(body));
        case body::PILLAR: return (s16)(middle - body::pillar_height(body) / 2);
        case body::BOX: return (s16)(middle - body::box_height(body) / 2);
        default: return 0;
    }
}
} // namespace crates

namespace {
// ------------------------------------------------------------------ two piles become one

bool may_join(u32 first, u32 second, Side side) {
    if (turret_kit(first) || turret_kit(second)) return false;
    if (big_pad_apart(first, second, side)) return false;
    const u32 row = crate::sides(first) - crate::SINGLE;
    const u32 column = crate::sides(second) - crate::SINGLE;
    return mem_read8(JOINS + row * JOINS_ROW + column) & side;
}

// The pile that stays is the one nearer to the pad's first corner: its first square is the new pile's too. It grows by
// the other's size, and its middle moves by half of that; its height in the world is that of its underside.
void grow(u32 pile, u32 other, Side side) {
    const s32 half_square = SQUARE / 2;
    Box box = box_of(crate::sides(pile));
    const Box more = box_of(crate::sides(other));
    if (side == SIDE_LESS_X || side == SIDE_MORE_X) {
        box.wide += more.wide;
        crate::x.set(pile, (s16)(crate::x(pile) + (s32)more.wide * half_square));
    } else if (side == SIDE_LESS_Z || side == SIDE_MORE_Z) {
        box.deep += more.deep;
        crate::z.set(pile, (s16)(crate::z(pile) + (s32)more.deep * half_square));
    } else {
        box.high += more.high;
    }
    crate::sides.set(pile, (u16)sides_of(box));
}

// The other pile stands against the first one on this side. Do they become one?
bool join(CPU* c, u32 pad, u32 first, u32 other, Side side) {
    if (!may_join(first, other, side)) return false;
    const bool other_stays = side == SIDE_LESS_X || side == SIDE_LESS_Z || side == SIDE_BELOW;
    const u32 stays = other_stays ? other : first;
    const u32 goes = other_stays ? first : other;
    grow(stays, goes, side);
    crate::on_pad.set(goes, crate::NO_PAD);
    crate::flags.set(goes, (crate::flags(goes) | crate::OVER) & ~(crate::PUT_ON_PAD | crate::REFUSED));
    pad_fill(pad, stays, stays);
    // a pile that is blue already is counted a second time among the battle's blue crates: so does the game
    if (crate::flags(goes) & crate::BLUE) make_blue(c, stays);
    look_for_piles(stays);
    shape_as_box(c, stays);
    return true;
}

// Tries the six sides in the game's order: the first pile that fits is the one it joins.
bool join_a_neighbour(CPU* c, u32 pad, u32 crate) {
    const Box box = box_of(crate::sides(crate));
    const u32 x = crate::pad_x(crate);
    const u32 y = crate::pad_y(crate);
    const u32 z = crate::pad_z(crate);
    const struct {
        Side side;
        bool on_the_pad;                             // is there a square on that side?
        u32 square;
    } neighbours[] = {
        {SIDE_ABOVE, y + box.high < LAYERS, square_number(x, y + box.high, z)},
        {SIDE_BELOW, y >= 1 && y <= LAYERS, square_number(x, y - 1, z)},
        {SIDE_MORE_X, x + box.wide < pad::SIDE, square_number(x + box.wide, y, z)},
        {SIDE_LESS_X, x >= 1 && x <= pad::SIDE, square_number(x - 1, y, z)},
        {SIDE_LESS_Z, z >= 1 && z <= pad::SIDE, square_number(x, y, z - 1)},
        {SIDE_MORE_Z, z + box.deep < pad::SIDE, square_number(x, y, z + box.deep)},
    };
    for (const auto& neighbour : neighbours) {
        if (!neighbour.on_the_pad) continue;
        const u32 other = pad::places(pad, neighbour.square);
        if (other && join(c, pad, crate, other, neighbour.side)) return true;
    }
    return big_pad_join(c, crate);
}

// ------------------------------------------------------------------ a finished pile

u32 toy_inside(u32 pile) {
    const u32 red_kind = big_pad_item(pile, pile_kind(crate::sides(pile)));
    const u32 kind = crate::flags(pile) & crate::BLUE ? red_kind + BLUE_KINDS : red_kind;
    return toy_of_pile(kind, false);
}

// The toy's picture is seen over the pile.
void show_icon(CPU* c, u32 pile, u32 toy) {
    const u32 kind = 11;
    const u32 size = 512;
    const u32 plain_colour = 0x808080;
    const u32 body = pile + crate::BODY;
    const StackRoom stack(c, 48);
    const u32 place = stack.at(32);
    const u32 effect = call_game(c, ENG_EFFECT, 0);
    mem_write32(place, mem_read32(body + body::POSITION));
    mem_write32(place + 4, mem_read32(body + body::POSITION + 4));
    position::y.set(place, top_of(body));
    mem_write32(stack.at(16), size);
    mem_write32(stack.at(20), toy::icon(toy));
    mem_write32(stack.at(24), plain_colour);
    mem_write32(stack.at(28), 0);
    call_game(c, ENG_SHOW_ICON, effect, place, 0, kind);
}

// The picture is only for the teams someone plays, the sound for everyone.
void show_what_it_gives(CPU* c, u32 pad, u32 pile) {
    const u32 toy = toy_inside(pile);
    if (team::number(pad::team(pad)) < mem_read32(PLAYER_TEAMS)) show_icon(c, pile, toy);
    const bool blue = (crate::flags(pile) & crate::COLOURS) == crate::BLUE;
    call_game(c, SYS_SOUND, blue ? SOUND_BLUE_PILE : SOUND_PILE, pile + crate::POSITION, FULL_LOUDNESS);
}

// ------------------------------------------------------------------ crates fly off

// A single crate is thrown up in any direction; a pile goes with a bang.
void scatter(CPU* c, u32 crate) {
    const u32 any_direction = 4096;
    const u32 speed = 60;
    const u32 speed_down = (u32)-150;
    if (!crate) return;
    if (crate::sides(crate) == crate::SINGLE) {
        const u32 direction = random_number(c) % any_direction;
        call_method(c, crate, METHOD_THROW, direction, speed, speed_down);
    } else {
        crate::flags.set(crate, crate::flags(crate) | crate::OVER | crate::WITH_A_BANG);
    }
}

// The squares are read one after the other: a crate that was thrown has already left its own.
void scatter_box(CPU* c, u32 pad, Square first, Box box) {
    for (u32 y = first.y; y < first.y + box.high; y++)
        for (u32 z = first.z; z < first.z + box.deep; z++)
            for (u32 x = first.x; x < first.x + box.wide; x++)
                scatter(c, pad::places(pad, square_number(x, y, z)));
}

void unmark_tiles(CPU* c, u32 pad) {
    const u32 tile_apart = 256;
    const u32 x = (u32)(s32)pad::x(pad);
    const u32 z = (u32)(s32)pad::z(pad);
    call_game(c, ENG_MARK_TILE, x, z, 0);
    call_game(c, ENG_MARK_TILE, x + tile_apart, z, 0);
    call_game(c, ENG_MARK_TILE, x, z + tile_apart, 0);
    call_game(c, ENG_MARK_TILE, x + tile_apart, z + tile_apart, 0);
    big_pad_tiles(c, pad, 0);
}

void blow_up(CPU* c, u32 pad) {
    const u32 width_of_the_games = 512;
    const s32 to_middle = (s32)big_pad_width(width_of_the_games) / 2;
    const u32 mark_size = 1200;
    const u32 reach = 1524;
    const u32 how_dark = 4000;
    const u32 how_deep = (u32)-400;                  // negative: at random, so much at most
    const StackRoom stack(c, 32);
    const u32 middle = stack.at(16);
    position::x.set(middle, (s16)(pad::x(pad) + to_middle));
    position::z.set(middle, (s16)(pad::z(pad) + to_middle));
    position::y.set(middle, (s16)call_game(c, ENG_GROUND_HEIGHT, middle));
    const u32 mark = call_game(c, ENG_SMALL_EFFECT, 0);
    call_game(c, ENG_BLAST_MARK, mark, middle, mark_size, 0);
    call_game(c, ENG_CRATER, middle, reach, how_dark, how_deep);
}
} // namespace

namespace crates {
u32 pile_kind(u32 sides) { return (u32)(s32)(s16)mem_read16(PILE_KINDS + 2 * (sides - crate::SINGLE)); }

bool put_on_pad(CPU* c, u32 crate, u32& layer) {
    const s32 x = crate::x(crate);
    const s32 z = crate::z(crate);
    const u32 number = pad_under(x, z);
    if (number == crate::NO_PAD) return false;
    const u32 pad = pad_record(number);
    const u32 square_x = (u32)(x - pad::x(pad)) / SQUARE;
    const u32 square_z = (u32)(z - pad::z(pad)) / SQUARE;
    layer = 0;
    while (layer < LAYERS && pad::places(pad, square_number(square_x, layer, square_z))) layer++;
    if (layer == LAYERS) {
        slide_off_pad(crate);
        return false;
    }
    pad::places.set(pad, square_number(square_x, layer, square_z), crate);
    const u32 ground = call_game(c, ENG_GROUND_HEIGHT, crate + crate::POSITION);
    crate::y.set(crate, (s16)(ground - layer * SQUARE));
    pad::last_put.set(pad, mem_read32(CLOCK));
    const bool red = !(crate::flags(crate) & crate::COLOURS);
    if (red && mem_read32(RULES) & ALL_CRATES_BLUE) make_blue(c, crate);
    crate::on_pad.set(crate, number);
    crate::pad_square.set(crate, square_x | layer << 8 | square_z << 16);
    look_for_piles(crate);
    crate::sides.set(crate, crate::SINGLE);
    call_game(c, ENG_COUNT_FOR_TEAM, pad::team(pad), CRATES_PUT, 1);
    return true;
}

void pad_scatter_above(CPU* c, u32 pad, u32 pile) {
    Box above = box_of(crate::sides(pile));
    Square first;
    first.x = crate::pad_x(pile);
    first.y = crate::pad_y(pile) + above.high;
    first.z = crate::pad_z(pile);
    if (above.high >= pad::SIDE || first.y >= pad::SIDE) return;
    above.high = pad::SIDE - first.y;
    scatter_box(c, pad, first, above);
}

bool join_neighbours(CPU* c, u32 crate) {
    const u32 pad = pad_record(crate::on_pad(crate));
    if (pad && join_a_neighbour(c, pad, crate)) return true;
    if (pad && !(crate::flags(crate) & crate::OVER)) show_what_it_gives(c, pad, crate);
    crate::flags.set(crate, crate::flags(crate) & ~crate::PUT_ON_PAD);
    return false;
}
} // namespace crates

// GAME 800E5AD4: a crate comes down: if it is over a pad, it is put there. Takes the crate, and where to write the layer
// it stands on (s16), or 0. Gives 1 when it was put on a pad; 0 when it is over none, or its square there is full.
void crate_put_on_pad(CPU* c) {
    const u32 crate = c->r[4];
    const u32 layer_at = c->r[5];
    u32 layer = 0;
    const bool put = put_on_pad(c, crate, layer);
    if (put && layer_at) mem_write16(layer_at, (u16)layer);
    c->r[2] = put;
}

// GAME 800E5EB4: a crate that was just put down, or a pile that just grew, joins what stands against it. If nothing does,
// it is finished for now, and shows what it gives. Takes the crate. Gives 1 when two became one: it is to be asked again.
void crate_join_neighbours(CPU* c) {
    const u32 crate = c->r[4];
    c->r[2] = join_neighbours(c, crate);
}

// GAME 800E62F4: makes two piles that stand against each other into one, if they fit. Takes the pad, the first pile, the
// other one, and the side of the first on which the other stands (Side). Gives 1 when they did.
void crate_join_two(CPU* c) {
    const u32 pad = c->r[4];
    const u32 first = c->r[5];
    const u32 other = c->r[6];
    const Side side = (Side)(c->r[7] & 0xFF);
    c->r[2] = join(c, pad, first, other, side);
}

// GAME 800E96E4: a pile was opened: what stands on top of it flies off. Takes the pad and the pile.
void crate_scatter_above(CPU* c) {
    const u32 pad = c->r[4];
    const u32 pile = c->r[5];
    pad_scatter_above(c, pad, pile);
}

// GAME 800E98AC: a team's base is lost: its pad blows up, and all that stands on it flies off. Takes the pad.
void crate_pad_destroyed(CPU* c) {
    const u32 pad = c->r[4];
    unmark_tiles(c, pad);
    blow_up(c, pad);
    pad::off.set(pad, 1);
    pad::base_thing.set(pad, 0);
    scatter_box(c, pad, {0, 0, 0}, {pad::SIDE, pad::SIDE, pad::SIDE});
    const u32 team = pad::team(pad);
    call_game(c, ENG_SET_FREE_BUILD, team, 0);
    team::captain.set(team, 0);
    team::build_item.set(team, 0);
}
