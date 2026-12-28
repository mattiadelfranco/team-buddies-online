// crates_setup.cpp - the rewrite of the crates (crates.h), seventh part: what is made ready before a battle's first step.
//
// First the records themselves, when the game's program is loaded. Then what the level says of them: its drop zones, the
// squares a mission's black crate falls on, its teams' stacking pads, and the toys the piles give in this battle.
#include "crates.h"
#include "psx.h"

using namespace crates;

namespace {
const u32 LIST = ra(0x8011603Cu);                 // of the crates in the battle (namespace game_list)
const u32 FIRST_RECORDS = LIST + game_list::SIZE; // the game's own room for the crates, right behind their list
const u32 PADS = ra(0x801166A0u);
const u32 PAD_COUNT = ra(0x8011669Cu);
const u32 PADS_AT_MOST = 8;
const u32 ZONE_COUNT = ra(0x80117790u);           // u16
const u32 ZONE_LIST = ra(0x80117794u);            // the address of the first zone
const u32 BLUE_CRATES = ra(0x80119C10u);          // how many blue crates there are, for the computer's teams
const u32 BLACK_DUE = ra(0x80119C08u);            // of a mission's black crate: crates_step.cpp says what these are
const u32 BLACK_WAIT = ra(0x80119C0Cu);
const u32 BLACK_SQUARE_COUNT = ra(0x80119C18u);
const u32 BLACK_SQUARES = ra(0x80119C1Cu);
const u32 PARACHUTE = ra(0x80119C14u);            // -> the one figure drawn over every crate that has a parachute
const u32 PILE_TOYS = ra(0x80117E94u);            // the toy of each kind of pile in this battle
const u32 GAME_PILE_KINDS = 18;
const u32 HIDDEN_TOYS = ra(0x8011A320u);          // the two toys a map hides, which no pile gives
const u32 SCENERY_LIST = ra(0x800BB40Cu);         // the address of the level's first one
const u32 SCENERY_COUNT = ra(0x800BE000u);        // u16
const u32 TEAMS = ra(0x800BAC58u);
const u32 MATCH_SETUP = ra(0x8004B394u);          // how the match was set up in the menus (namespace setup)

const u32 JOINS = ra(0x80119C2Cu);                // a byte for each two shapes: the axes along which they become one pile
const u32 SHAPES = 42;                            // in a row of it, from crate::SINGLE on

// The tables of the routines a thing's kind has of its own.
const u32 THING_ROUTINES = ra(0x800535F0u);       // of a thing of no kind yet
const u32 CRATE_ROUTINES = ra(0x800C63D0u);
const u32 PAD_ROUTINES = ra(0x800C6440u);
const u32 ZONE_ROUTINES = ra(0x800C64A0u);

// Where each part of a level begins: these are the parts' numbers, for ENG_LEVEL_PART.
const u32 LEVEL_PADS = 0;
const u32 LEVEL_ZONES = 12;
const u32 LEVEL_BLACK_SQUARES = 52;

// Routines of the game that are called from here.
const u32 ENG_LEVEL_PART = ra(0x800ABD04u);       // (part): the address of what the level says there
const u32 SYS_MEMORY = ra(0x8003D44Cu);           // (bytes, 0, 0): memory for this battle
const u32 ENG_LIST_BEGIN = ra(0x8007490Cu);       // (list, how many places)
const u32 ENG_LINKED_BEGIN = ra(0x80074AB0u);     // (thing): what all have that can be linked to others, linked to none
const u32 ENG_LINKED_NUMBER = ra(0x80074B0Cu);    // (thing): gives it its number among them
const u32 ENG_LINKED_END = ra(0x80074AD0u);       // (thing, free its memory too)
const u32 ENG_THING_BEGIN = ra(0x800757DCu);      // (thing, is it in the battle): what all things have, at rest
const u32 ENG_THING_END = ra(0x800758DCu);        // (thing, free its memory too)
const u32 ENG_ON_SQUARE = ra(0x80075994u);        // (thing, leave): which things are on a square of ground: this one is
const u32 ENG_BODY_BEGIN = ra(0x8007CBACu);       // (body)
const u32 ENG_BODY_MOVE = ra(0x80080EF4u);        // (body, position): its middle is there now
const u32 ENG_BODY_SIZE = ra(0x8007EBD0u);        // (body, three sides): of a box
const u32 ENG_GROUND_HEIGHT = ra(0x800A91BCu);    // (a place): the ground's height there
const u32 ENG_MARK_TILE = ra(0x800A5500u);        // (x, z, on): the ground's tile there is a pad's
const u32 ENG_MODELS_ROOM = ra(0x800AD8B8u);      // (group, how many): room for the numbers of so many models
const u32 ENG_MODEL_FIND = ra(0x800AD934u);       // (group, place in it, its name)
const u32 ENG_FIGURE_TAKE = ra(0x800ADA68u);      // (): a free place among the figures
const u32 ENG_FIGURE_MODEL = ra(0x800ADAD8u);     // (figure, group, place in it): it draws that model
const u32 ENG_TOY = ra(0x8007409Cu);              // (number): the record of the toy, of all the game has
const u32 PARACHUTE_NAME = ra(0x800C6320u);

u32 level_part(CPU* c, u32 part) { return call_game(c, ENG_LEVEL_PART, part); }
u32 toy_record(CPU* c, u32 number) { return call_game(c, ENG_TOY, number); }

// --------------------------------------------------------------- the records, when the program is loaded or left

void make_crate_record(CPU* c, u32 crate) {
    call_game(c, ENG_LINKED_BEGIN, crate);
    thing::routines.set(crate, THING_ROUTINES);
    call_game(c, ENG_BODY_BEGIN, crate + crate::BODY);
    thing::routines.set(crate, CRATE_ROUTINES);
}

// Each record from the last to the first is asked to end, by the routine of its own kind.
void records_end(CPU* c, u32 first, u32 count, u32 size) {
    const u32 not_its_memory = 0;
    for (u32 i = count; i-- > 0;) call_method(c, first + i * size, METHOD_END, not_its_memory);
}

void crates_prepare(CPU* c) {
    game_list::next_row.set(LIST, 0);
    game_list::previous_row.set(LIST, 0);
    game_list::free_row.set(LIST, 0);
    for (u32 i = 0; i < crate::PLACES; i++) make_crate_record(c, FIRST_RECORDS + i * crate::SIZE);
}

// --------------------------------------------------------------- the pads

// Lays the pad out over its squares, empty. The things that show its base are 0 where the pad has none.
void lay_out_pad(CPU* c, u32 pad, u32 base_thing, u32 base_sign) {
    const s16 height = 512;
    const s16 over_ground = 256;
    const u32 body = pad + thing::BODY;
    const u32 place = pad + pad::POSITION;
    const u16 width = (u16)pad::width(pad);
    const u16 depth = (u16)pad::depth(pad);
    pad::half_304.set(pad, 0);
    pad::last_put.set(pad, 0);
    pad::off.set(pad, 0);
    pad::base_thing.set(pad, base_thing);
    pad::event_at.set(pad, 0);
    pad::base_sign.set(pad, base_sign);

    position::x.set(place, (s16)(pad::x(pad) + width / 2));
    position::z.set(place, (s16)(pad::z(pad) + depth / 2));
    position::y.set(place, (s16)(call_game(c, ENG_GROUND_HEIGHT, place) - over_ground));
    body::shape.set(body, body::BOX);
    call_game(c, ENG_BODY_MOVE, body, place);

    const StackRoom room(c, 24);                  // 16 bytes for the routine, then the three sides
    const u32 sides = room.at(16);
    position::x.set(sides, (s16)width);
    position::y.set(sides, height);
    position::z.set(sides, (s16)depth);
    call_game(c, ENG_BODY_SIZE, body, sides);
    thing::sector.set(pad, 0);
}

struct Ground16 {
    u16 x, z;
};

Ground16 place_of(u32 scenery) { return {(u16)scenery::x(scenery), (u16)scenery::z(scenery)}; }

// The game keeps each difference in 16 bits.
u32 distance_squared(u32 along_x, u32 along_z) {
    const s32 x = (s16)along_x;
    const s32 z = (s16)along_z;
    return (u32)(x * x) + (u32)(z * z);
}

// The nearest scenery with this flag that is no base's yet, 0 when there is none.
// map_sub16: on a map larger than the game's a difference may not fit in 16 bits. The port has it for the sign only, and
// any_map says so.
u32 nearest_scenery(u32 flag, Ground16 from, bool any_map) {
    const u32 first = mem_read32(SCENERY_LIST);
    const u32 count = (u32)(s32)(s16)mem_read16(SCENERY_COUNT);
    u32 nearest = 0;
    u32 nearest_distance = 0xFFFFFFFF;
    for (u32 i = 0; i < count; i++) {
        const u32 scenery = first + i * scenery::SIZE;
        if (!(scenery::flags(scenery) & flag) || scenery::base(scenery)) continue;
        const Ground16 there = place_of(scenery);
        const u32 along_x = any_map ? map_sub16(there.x, from.x) : (u32)there.x - from.x;
        const u32 along_z = any_map ? map_sub16(there.z, from.z) : (u32)there.z - from.z;
        const u32 distance = distance_squared(along_x, along_z);
        if (distance < nearest_distance) {
            nearest_distance = distance;
            nearest = scenery;
        }
    }
    return nearest;
}

struct BaseThings {
    u32 base, sign;                               // 0: the pad has none
};

// Five and six teams, and other battles laid out by the port, have bases of their own (six.cpp). It takes the base's number
// and the two things from the registers the game's routine has them in, and changes them there.
BaseThings with_port_bases(CPU* c, u32 number, BaseThings found) {
    if (!g_six && !six_hill()) return found;
    const CPU before = *c;
    c->r[19] = number;
    c->r[20] = found.base;
    c->r[22] = found.sign;
    six_house(c);
    const BaseThings chosen = {c->r[20], c->r[22]};
    *c = before;
    return chosen;
}

BaseThings things_of_base(CPU* c, u32 number, u32 pad) {
    BaseThings found = {0, 0};
    found.base = nearest_scenery(scenery::BASE, {(u16)pad::x(pad), (u16)pad::z(pad)}, false);
    if (found.base) found.sign = nearest_scenery(scenery::BASE_SIGN, place_of(found.base), true);
    return with_port_bases(c, number, found);
}

void show_team_colour(u32 scenery, u32 colour) {
    scenery::shown_colour.set(scenery, (s16)colour);
    scenery::own_colour.set(scenery, (s16)colour);
}

// Two tiles each way, for a tile is 256 wide here.
void mark_tiles(CPU* c, u32 pad) {
    const s32 tile = 256;
    for (s32 z = 0; z < 2; z++)
        for (s32 x = 0; x < 2; x++) {
            const u32 at_x = (u32)(s32)(s16)(pad::x(pad) + x * tile);
            const u32 at_z = (u32)(s32)(s16)(pad::z(pad) + z * tile);
            call_game(c, ENG_MARK_TILE, at_x, at_z, 1);
        }
    big_pad_tiles(c, pad, 1);
}

// In the level a pad is its first corner and its two sides; the game reads the sides, and makes every pad two squares wide
// and deep all the same.
void pad_begin(CPU* c, u32 number, u32 in_level, bool with_bases) {
    const u16 side = (u16)big_pad_width(2 * SQUARE);
    const u32 pad = PADS + number * pad::SIZE;
    pad::x.set(pad, (s16)mem_read16(in_level));
    pad::z.set(pad, (s16)mem_read16(in_level + 2));
    mark_tiles(c, pad);
    pad::width.set(pad, (s16)side);
    pad::depth.set(pad, (s16)side);
    for (u32 i = 0; i < pad::SQUARES; i++) pad::places.set(pad, i, 0);

    BaseThings things = things_of_base(c, number, pad);
    if (!with_bases) things = {0, 0};
    lay_out_pad(c, pad, things.base, things.sign);
    const u32 colour = team::colour(TEAMS + number * team::SIZE);
    if (things.base) {
        call_game(c, ENG_ON_SQUARE, pad, 0);
        const bool has_no_colour = scenery::flags(things.base) & scenery::NO_TEAM_COLOUR;
        scenery::base.set(things.base, pad);
        show_team_colour(things.base, has_no_colour ? 0 : colour);
    }
    if (things.sign) {
        scenery::base.set(things.sign, pad);
        show_team_colour(things.sign, colour);
    }
}

// The level's pads: how many, then 8 bytes for each. The port's own bases are written elsewhere in the same form.
u32 pads_of_level(CPU* c) {
    const u32 in_level = level_part(c, LEVEL_PADS);
    if (!g_six && !six_hill()) return in_level;
    const CPU before = *c;
    c->r[21] = in_level;                          // where the game's routine has it, and six_bases changes it
    six_bases(c);
    const u32 chosen = c->r[21];
    *c = before;
    return chosen;
}

// --------------------------------------------------------------- which piles become one

// Along one axis: how long the two are together. They join when both are as big as each other across it, and together are
// no longer than a pad.
bool fit_along(u32 one_length, u32 other_length, bool same_across) {
    return same_across && one_length + other_length <= pad::SIDE;
}

bool is_shape(Box box) { return box.wide && box.high && box.deep; }

// The bits are two for each axis, one for each way along it (Side in crates_pads.cpp).
u8 joins_of(Box one, Box other) {
    const u8 along_x = 1 | 2;
    const u8 along_z = 4 | 8;
    const u8 upwards = 16 | 32;
    if (!is_shape(one) || !is_shape(other)) return 0;
    const bool same_width = one.wide == other.wide;
    const bool same_height = one.high == other.high;
    const bool same_depth = one.deep == other.deep;
    u8 joins = 0;
    if (fit_along(one.wide, other.wide, same_height && same_depth)) joins |= along_x;
    if (fit_along(one.high, other.high, same_width && same_depth)) joins |= upwards;
    if (fit_along(one.deep, other.deep, same_width && same_height)) joins |= along_z;
    return joins;
}

// The game has each of these numbers written out; they all follow from the rule above.
void joins_begin() {
    for (u32 row = 0; row < SHAPES; row++)
        for (u32 column = 0; column < SHAPES; column++) {
            const Box one = box_of(crate::SINGLE + row);
            const Box other = box_of(crate::SINGLE + column);
            mem_write8(JOINS + row * SHAPES + column, joins_of(one, other));
        }
}

// --------------------------------------------------------------- the drop zones and the black crate

void zone_record_begin(CPU* c, u32 zone) {
    const s16 supply = 40;
    const u16 pause = 60;
    const s32 whole_battle = -1;
    call_game(c, ENG_LINKED_BEGIN, zone);
    thing::routines.set(zone, ZONE_ROUTINES);
    call_game(c, ENG_LINKED_NUMBER, zone);
    for (u32 colour = 0; colour < zone::COLOURS; colour++) {
        zone::dropping.set(zone, colour, 1);
        zone::supply.set(zone, colour, supply);
        zone::fallen.set(zone, colour, 0);
        zone::pause.set(zone, colour, pause);
        zone::steps_left.set(zone, colour, 0);
        zone::from.set(zone, colour, whole_battle);
        zone::to.set(zone, colour, whole_battle);
    }
    zone::closed.set(zone, 0);
}

// Memory for the zones, with their number before them. Gives where the first one is.
u32 zone_records(CPU* c, u32 count) {
    const u32 before_them = 8;
    const u32 memory = call_game(c, SYS_MEMORY, count * zone::SIZE + before_them, 0, 0);
    const u32 first = memory + before_them;
    mem_write32(memory, count);
    for (u32 i = 0; i < count; i++) zone_record_begin(c, first + i * zone::SIZE);
    return first;
}

// In the level: how many zones, then for each how many squares and their numbers, u16, an even count of them.
void zones_begin(CPU* c) {
    u32 in_level = level_part(c, LEVEL_ZONES);
    if (g_six) in_level = six_zones(in_level);
    const u32 count = mem_read16(in_level);
    mem_write16(ZONE_COUNT, (u16)count);
    mem_write32(ZONE_LIST, count ? zone_records(c, count) : 0);

    u32 at = in_level + 4;
    for (u32 i = 0; i < count; i++) {
        const u32 squares = mem_read32(at);
        const u32 squares_and_filler = squares + (squares & 1);
        zone_begin(mem_read32(ZONE_LIST) + i * zone::SIZE, at + 4, squares & 0xFFFF);
        at += 4 + 2 * squares_and_filler;
    }
}

void parachute_begin(CPU* c) {
    const u32 group = 1;
    const u32 models = 7;
    const u32 parachute = 0;
    call_game(c, ENG_MODELS_ROOM, group, models);
    call_game(c, ENG_MODEL_FIND, group, parachute, PARACHUTE_NAME);
    const u32 figure = call_game(c, ENG_FIGURE_TAKE, 0);
    figure::model.set(figure, 0);
    figure::bones.set(figure, 0);
    call_game(c, ENG_FIGURE_MODEL, figure, group, parachute);
    mem_write32(PARACHUTE, figure);
}

void black_crate_begin(CPU* c) {
    const u16 steps_to_the_first = 250;
    const u32 in_level = level_part(c, LEVEL_BLACK_SQUARES);
    const u32 squares = mem_read16(in_level);
    mem_write16(BLACK_SQUARE_COUNT, (u16)squares);
    mem_write32(BLACK_SQUARES, in_level + 4);
    mem_write16(BLACK_WAIT, steps_to_the_first);
    mem_write32(BLACK_DUE, squares != 0);
}
} // namespace

// GAME 800E449C: the crates' list is made ready for a battle, empty. Takes nothing.
// Port change inside: up to 200 crates with the extended limits (crate_places).
void crate_list_begin(CPU* c) { call_game(c, ENG_LIST_BEGIN, LIST, crate_places()); }

// GAME 800E44C4: what falls from the sky is made ready for a battle: the level's drop zones, a mission's black crate and the
// parachute. Takes nothing.
// Port change inside: battles of five and six teams have more zones than the level (six_zones).
void crate_sky_begin(CPU* c) {
    zones_begin(c);
    parachute_begin(c);
    black_crate_begin(c);
    mem_write32(BLUE_CRATES, 0);
}

// GAME 800E53F0: the stacking pads are made ready for a battle, each with the things of its base that stand nearest, and the
// table of the piles that can become one. Takes nothing.
// Port changes inside: bases of its own (six_bases, six_house); pads of 3 x 3 squares (big_pad_width, big_pad_tiles); maps
// larger than the game's (map_sub16).
void crate_pads_begin(CPU* c) {
    const bool with_bases = !setup::tutorial(MATCH_SETUP);
    const u32 in_level = pads_of_level(c);
    const u32 pads = with_bases ? mem_read32(in_level) : 2;
    const u32 bytes_each = 8;
    mem_write32(PAD_COUNT, pads);
    for (u32 i = 0; i < pads; i++) pad_begin(c, i, in_level + 4 + i * bytes_each, with_bases);
    joins_begin();
}

// GAME 800E52E8: the crates' records are made, when the program is loaded (1), or ended when it is left (0). Takes which,
// and a number that says it is the program itself that asks.
void crate_records(CPU* c) {
    const bool begin_them = c->r[4] != 0;
    const u32 who_asks = c->r[5];
    const u32 the_program = 0xFFFF;
    if (who_asks != the_program) return;
    if (begin_them) crates_prepare(c);
    else records_end(c, FIRST_RECORDS, crate::PLACES, crate::SIZE);
}

// GAME 800E65D8: the same for the pads' records.
void crate_pad_records(CPU* c) {
    const bool begin_them = c->r[4] != 0;
    const u32 who_asks = c->r[5];
    const u32 the_program = 0xFFFF;
    if (who_asks != the_program) return;
    if (!begin_them) {
        records_end(c, PADS, PADS_AT_MOST, pad::SIZE);
        return;
    }
    for (u32 i = 0; i < PADS_AT_MOST; i++) {
        c->r[4] = PADS + i * pad::SIZE;
        crate_pad_record_begin(c);
    }
}

// GAME 800E66C0: makes a crate's record, for a crate that is in no battle yet. Takes the crate, and gives it.
void crate_record_begin(CPU* c) {
    const u32 crate = c->r[4];
    make_crate_record(c, crate);
    c->r[2] = crate;
}

// GAME 800E9288: makes a pad's record and lays the pad out over its squares. Takes the pad, and gives it.
void crate_pad_record_begin(CPU* c) {
    const u32 pad = c->r[4];
    call_game(c, ENG_THING_BEGIN, pad, 0);
    thing::routines.set(pad, PAD_ROUTINES);
    lay_out_pad(c, pad, 0, 0);
    c->r[2] = pad;
}

// GAME 800E9374: a pad ends. Takes the pad, and whether to free its memory too.
void crate_pad_end(CPU* c) {
    const u32 pad = c->r[4];
    const u32 its_memory_too = c->r[5];
    thing::routines.set(pad, PAD_ROUTINES);
    call_game(c, ENG_THING_END, pad, its_memory_too);
}

// GAME 800E9D30: a drop zone ends. Takes the zone, and whether to free its memory too.
void crate_zone_end(CPU* c) {
    const u32 zone = c->r[4];
    const u32 its_memory_too = c->r[5];
    thing::routines.set(zone, ZONE_ROUTINES);
    call_game(c, ENG_LINKED_END, zone, its_memory_too);
}

// GAME 800EA2DC: which toy each kind of pile gives in this battle. Takes the set of toys: its name in 4 bytes, then two
// numbers of 16 bits for each of six shapes, what the red pile gives and what the blue one does, -1 for none.
// The game also compares the name with "DEBUG" here, and then makes no use of it: that is left out.
void crate_toys_begin(CPU* c) {
    const u32 shapes[] = {0, 1, 2, 5, 6, 10};     // the kinds of the red piles that give one; a blue one's is 7 further on
    const u32 blue_kinds = 7;
    const u32 no_toy = 0xFFFF;
    const u32 first_hidden = 62;                  // the numbers of the two hidden toys
    const u32 numbers = c->r[4] + 4;
    for (u32 kind = 0; kind < GAME_PILE_KINDS; kind++) mem_write32(PILE_TOYS + 4 * kind, 0);
    for (u32 i = 0; i < std::size(shapes); i++) {
        const u32 red = mem_read16(numbers + 4 * i);
        const u32 blue = mem_read16(numbers + 4 * i + 2);
        mem_write32(PILE_TOYS + 4 * shapes[i], toy_record(c, red));
        if (blue != no_toy) mem_write32(PILE_TOYS + 4 * (shapes[i] + blue_kinds), toy_record(c, blue));
    }
    for (u32 i = 0; i < 2; i++) mem_write32(HIDDEN_TOYS + 4 * i, toy_record(c, first_hidden + i));
}

// GAME 800EA584: one of the battle's toys of a kind at random, each pile's as likely as the others'. Takes the kind
// (toy::kind). Gives the toy's record, 0 when no pile gives one.
void crate_any_toy(CPU* c) {
    const u32 kind = c->r[4];
    u32 toys[GAME_PILE_KINDS];
    u32 count = 0;
    for (u32 i = 0; i < GAME_PILE_KINDS; i++) {
        const u32 toy = mem_read32(PILE_TOYS + 4 * i);
        if (toy && toy::kind(toy) == kind) toys[count++] = toy;
    }
    c->r[2] = count ? toys[random_number(c) % count] : 0;
}
