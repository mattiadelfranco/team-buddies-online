// crates_open.cpp - the rewrite of the crates (crates.h), fifth part: a crate is put down, thrown, hit and opened.
//
// Who carries a crate lets it go at a place: on a pad it takes its square, on plain ground it falls. A crate that is hit
// slides away or is thrown, by how hard it was hit. A pile on its pad breaks up into single crates when a shot hits it.
// When a crate is opened a toy comes out: a pile gives the one its shape stands for, a black crate what the mission put
// inside, a loose crate one of the map's two hidden toys (four when it is blue).
//
// The port's changes to the game's own routines that are part of these: maps larger than the game's (map_size.inc), the
// extended limits' crates (battle_lists.inc), turrets that are packed in a crate or need free ground (turret_kit.cpp),
// and the long piles of a custom level's big pads (big_pad.cpp).
#include "crates.h"
#include "psx.h"
#include <algorithm>

using namespace crates;

namespace {
const u32 LIST = ra(0x8011603Cu);                 // of the crates in the battle (namespace game_list)
const u32 RULES = ra(0x8004D904u);                // of this battle, a bit each
const u32 SMALL_PILES_OF_THEIR_OWN = 0x00800000;  // one crate on a pad, and two on top of each other, give other toys
const u32 LAYER_PUT_AT = ra(0x8011A310u);         // u16: the layer of the crate put down last
const u32 BLACK_KINDS = ra(0x800B57F4u);          // u8: what a black crate gives, by crate::BLACK_GIVES
const u32 SINE_AND_COSINE = ra(0x80014E9Cu);      // for each angle two s16, 4096 standing for one
const u32 FULL_TURN = 4096;
const u32 BLUE_KINDS = 7;                         // a pile with a blue crate in it is of a kind this much further on
const u32 HIDDEN_TOY = (u32)-2;                   // for toy_of_pile: no pile

// Routines of the game that are called from here.
const u32 ENG_ANGLE_OF = ra(0x80022E5Cu);         // (along x, along z): the angle of that direction
const u32 ENG_AREA_AT = ra(0x80082B88u);          // (x, z in squares of 256, 0): the closed area of the map there, 0 none
const u32 ENG_AREA_MIDDLE = ra(0x800830C4u);      // (area, where to write its middle)
const u32 ENG_BODY_MEETS = ra(0x8006D21Cu);       // (kinds of things, body, two rooms to work in, 3): what is in its way, 0 none
const u32 ENG_EFFECT_AT = ra(0x80084868u);        // (which, place, box of three s16 or 0)
const u32 ENG_TOY_COMES_OUT = ra(0x800704B4u);    // (toy, for which unit, place): the thing it made, 0 when there was no room
const u32 ENG_HIDDEN_TOYS_OUT = ra(0x800731E8u);  // (for which unit, place, how many)
const u32 ENG_COUNT_FOR_TEAM = ra(0x8007AA5Cu);   // (team, what, how many)
const u32 ENG_SHOT_ENDS_ON = ra(0x8008591Cu);     // (kind of thing, shot): the sparks of a shot that hit one of that kind
const u32 GAME_MISSION_ORDER = ra(0x800E4FA8u);   // (): the shape of the pile whose toy a mission's black crate gives
const u32 GAME_CRATE_PLACE_TAKE = ra(0x800E2280u);   // (): a free place of the list, which is taken from now on
const u32 SYS_SOUND = ra(0x800402E0u);            // (sound, place, loudness)
const u32 FULL_LOUDNESS = 4095;
const u32 SOUND_PUT_DOWN = 5;
const u32 SOUND_OPENED = 6;

enum Counted : u32 {                              // for ENG_COUNT_FOR_TEAM
    PILES_OPENED = 2,
    LOOSE_CRATES_OPENED = 3
};
enum Effect : u32 {                               // for ENG_EFFECT_AT
    EFFECT_RED_PILE = 10,
    EFFECT_BLUE_PILE = 11,
    EFFECT_BLACK = 12,
    EFFECT_RED_LOOSE = 13,
    EFFECT_BLUE_LOOSE = 14
};

void sound_at(CPU* c, u32 sound, u32 crate) { call_game(c, SYS_SOUND, sound, crate + crate::POSITION, FULL_LOUDNESS); }

void copy_position(u32 to, u32 from) {
    mem_write32(to, mem_read32(from));
    mem_write32(to + 4, mem_read32(from + 4));
}

// ------------------------------------------------------------------ put down

u16 map_square(s32 along, s32 half_the_map) { return (u16)((along + half_the_map) / SQUARE); }

// Something is in the way, or the place is one where no crate may stay: the crate hops away. True when it did.
bool hop_away(CPU* c, u32 crate) {
    const u32 kinds_in_the_way = 72;
    const u32 how = 3;
    const u32 speed_down_from_a_thing = (u32)-60;
    const u32 speed_out_of_an_area = 60;
    const u32 speed_down_out_of_an_area = (u32)-80;
    const StackRoom stack(c, 304);
    const u32 middle = stack.at(280);

    const u32 square_x = map_square(crate::x(crate), (s32)MAP_HX);
    const u32 square_z = map_square(crate::z(crate), (s32)MAP_HZ);
    const u32 area = call_game(c, ENG_AREA_AT, square_x, square_z, 0);
    mem_write32(stack.at(16), how);
    if (call_game(c, ENG_BODY_MEETS, kinds_in_the_way, crate + crate::BODY, stack.at(152), stack.at(24))) {
        call_method(c, crate, METHOD_THROW, 0, 0, speed_down_from_a_thing);
        return true;
    }
    if (!area) return false;
    call_game(c, ENG_AREA_MIDDLE, area, middle);
    // the game means the direction away from the middle, but takes the way along z for both numbers
    const u32 along_z = (u32)(position::z(middle) - crate::z(crate));
    const u32 direction = call_game(c, ENG_ANGLE_OF, along_z, along_z) & 0xFFFF;
    call_method(c, crate, METHOD_THROW, direction, speed_out_of_an_area, speed_down_out_of_an_area);
    return true;
}

// ------------------------------------------------------------------ opened

struct Opening {
    u32 crate;
    u32 who;                                      // the unit that opened it, 0 none
    u32 place;                                    // where the toy comes out
    u32 box;                                      // the crate's sides in squares, three s16 for the effects
};

void count_for_team(CPU* c, const Opening& opening) {
    if (!opening.who) return;
    const bool pile = crate::on_pad(opening.crate) != crate::NO_PAD;
    call_game(c, ENG_COUNT_FOR_TEAM, unit::team(opening.who), pile ? PILES_OPENED : LOOSE_CRATES_OPENED, 1);
}

void open_loose(CPU* c, const Opening& opening, Effect effect, u32 toys) {
    call_game(c, ENG_EFFECT_AT, effect, opening.place, 0);
    call_game(c, ENG_HIDDEN_TOYS_OUT, opening.who, opening.place, toys);
}

// The toy comes out. A turret is packed again for its player to carry, or looks for free ground; the computer's that finds
// none is lost, and hidden toys come instead.
void let_out(CPU* c, Opening opening, u32 toy) {
    if (turret_kit_pack(c, opening.crate, toy, opening.who)) return;
    if (!turret_place(c, opening.crate, toy, opening.who, opening.place)) {
        open_loose(c, opening, EFFECT_RED_LOOSE, 1);
        return;
    }
    call_game(c, ENG_TOY_COMES_OUT, toy, opening.who, opening.place);
}

u32 kind_of_red_pile(u32 pile) {
    const u32 two_high = 1 | 2 << 2 | 1 << 4;
    const u32 kind_of_single = 12;
    const u32 kind_of_two_high = 13;
    const u32 sides = crate::sides(pile);
    if (mem_read32(RULES) & SMALL_PILES_OF_THEIR_OWN) {
        if (sides == crate::SINGLE) return kind_of_single;
        if (sides == two_high) return kind_of_two_high;
    }
    return big_pad_item(pile, pile_kind(sides));
}

// The team has built what it wanted: its pick is cleared, and what stood on the pile flies off.
void open_pile(CPU* c, const Opening& opening, u32 kind, Effect effect) {
    const u32 pile = opening.crate;
    const u32 team = unit::team(opening.who);
    team::unknown_8.set(team, 0);
    team::build_item.set(team, 0);
    const u32 toy = toy_of_pile(kind, false);
    pad_scatter_above(c, pad_record(crate::on_pad(pile)), pile);
    call_game(c, ENG_EFFECT_AT, effect, opening.place, opening.box);
    let_out(c, opening, toy);
}

void open_red(CPU* c, const Opening& opening) {
    const bool loose = crate::on_pad(opening.crate) == crate::NO_PAD;
    sound_at(c, SOUND_OPENED, opening.crate);
    if (loose) open_loose(c, opening, EFFECT_RED_LOOSE, 1);
    else open_pile(c, opening, kind_of_red_pile(opening.crate), EFFECT_RED_PILE);
}

void open_blue(CPU* c, const Opening& opening) {
    const u32 toys_when_loose = 4;
    const bool loose = crate::on_pad(opening.crate) == crate::NO_PAD;
    sound_at(c, SOUND_OPENED, opening.crate);
    if (loose) {
        open_loose(c, opening, EFFECT_BLUE_LOOSE, toys_when_loose);
        return;
    }
    const u32 red_kind = big_pad_item(opening.crate, pile_kind(crate::sides(opening.crate)));
    open_pile(c, opening, red_kind + BLUE_KINDS, EFFECT_BLUE_PILE);
}

// The mission's own choice is a bit among those of BLACK_GIVES, the lowest one that is set.
u32 kind_in_black(CPU* c, u32 crate) {
    u32 choices = (crate::flags(crate) & crate::BLACK_GIVES) >> crate::BLACK_GIVES_SHIFT;
    if (!choices) return pile_kind(call_game(c, GAME_MISSION_ORDER, 0));
    u32 choice = 0;
    while (!(choices & 1)) {
        choices >>= 1;
        choice++;
    }
    return mem_read8(BLACK_KINDS + choice);
}

void open_black(CPU* c, const Opening& opening) {
    const s16 side = 2;
    position::x.set(opening.box, side);
    position::y.set(opening.box, side);
    position::z.set(opening.box, side);
    sound_at(c, SOUND_OPENED, opening.crate);
    const u32 kind = turret_kit_item(opening.crate, kind_in_black(c, opening.crate));
    const u32 toy = toy_of_pile(kind, false);
    call_game(c, ENG_EFFECT_AT, EFFECT_BLACK, opening.place, opening.box);
    let_out(c, opening, toy);
}

// ------------------------------------------------------------------ hit

u32 kind_of(CPU* c, u32 thing) { return call_method(c, thing, METHOD_KIND); }

// Only this sort of shot does anything to a pile.
bool breaks_piles(CPU* c, u32 hitter) {
    const u32 second_blow = 2;                    // shots_life.cpp: SECOND_BLOW_ROUTINES
    return kind_of(c, hitter) == KIND_SHOT && call_method(c, hitter, METHOD_SHOT_SORT) == second_blow;
}

// When a unit of this one type breaks a pile up, no toys come out for the crates there is no room for.
bool lets_nothing_out(CPU* c, u32 shot) {
    const u32 type_of_unit = 37;
    const u32 owner = shot::owner(shot);
    return owner && kind_of(c, owner) == KIND_UNIT && unit_type::number(unit::type(owner)) == type_of_unit;
}

// How hard a crate was hit. For a crate that is not one of STAYS, and a vehicle that is not ramming, the
// game forgot to say: it goes on with the number that whoever called had in the register s2.
u32 force_of(CPU* c, u32 hitter, u32 left_in_s2) {
    const u32 most = 20;
    const u32 force_of_hard_ram = 40;
    const u32 kind = kind_of(c, hitter);
    u32 force = left_in_s2;
    if (kind == KIND_VEHICLE) {
        const u32 ramming = vehicle::ramming(hitter);
        if (ramming == vehicle::RAMS) force = vehicle_type::ram_force(vehicle::type(hitter));
        else if (ramming == vehicle::RAMS_HARD) force = force_of_hard_ram;
    } else if (kind == KIND_CRATE) {
        if (crate::flags(hitter) & crate::STAYS) force = most;
    } else {
        force = call_method(c, hitter, METHOD_FORCE);
    }
    return std::min(force, most);
}

// It slides a little. The game adds the part along z to the speed upwards: so does this.
void nudge(u32 crate, u32 direction, s32 force) {
    const s32 share = 64;
    const u32 sine_and_cosine = SINE_AND_COSINE + 4 * direction;
    const s32 sine = (s16)mem_read16(sine_and_cosine);
    const s32 cosine = (s16)mem_read16(sine_and_cosine + 2);
    crate::thrown_x.set(crate, (s16)(crate::thrown_x(crate) - sine * force / share));
    crate::thrown_y.set(crate, (s16)(crate::thrown_y(crate) - cosine * force / share));
}

void throw_by(CPU* c, u32 crate, u32 direction, u32 force) {
    const u32 speed = 3 * force;
    const u32 speed_down = (u32)-6 * force;
    call_method(c, crate, METHOD_THROW, direction, speed, speed_down);
    crate::flags.set(crate, crate::flags(crate) & ~crate::PUT_ON_PAD);
}

void push_away(CPU* c, u32 crate, u32 hitter, u32 left_in_s2) {
    const u32 hard = 11;
    const u32 force = force_of(c, hitter, left_in_s2);
    const u32 along_x = (u32)(crate::x(crate) - thing::x(hitter));
    const u32 along_z = (u32)(crate::z(crate) - thing::z(hitter));
    const u32 direction = call_game(c, ENG_ANGLE_OF, along_x, along_z) % FULL_TURN;
    const bool by_vehicle = kind_of(c, hitter) == KIND_VEHICLE;
    // a ray throws nothing; of a hitter that is no shot the game reads the same place, whatever it holds
    const bool may_throw = by_vehicle || shot_type::kind(shot::type(hitter)) != shot_type::RAY;
    if (force >= hard && may_throw) throw_by(c, crate, direction, force);
    else nudge(crate, direction, (s32)force);
}

// ------------------------------------------------------------------ a pile breaks up

void hidden_toy_out(CPU* c, u32 place) {
    const s16 push = 40;
    const s16 speed_down = -4800;
    const bool second = random_number(c) & 1;
    const u32 toy = call_game(c, ENG_TOY_COMES_OUT, toy_of_pile(HIDDEN_TOY, second), 0, place);
    if (!toy) return;
    thing::heading.set(toy, (u16)(random_number(c) % FULL_TURN));
    crate::push.set(toy, push);
    position::y.set(toy + crate::SPEED, speed_down);
}

u32 one_more_crate(CPU* c) {
    if (game_list::used(LIST) >= crates_dropped_most()) return 0;
    return begin(c, call_game(c, GAME_CRATE_PLACE_TAKE, 0), true);
}

// A crate of the pile, or what comes in its place when the battle has too many crates.
void piece_out(CPU* c, u32 pile, u32 piece, u32 place) {
    const u32 speed = 30;
    const u32 speed_down = (u32)-60;
    if (piece) {
        copy_position(piece + crate::POSITION, place);
        const u32 direction = random_number(c) % FULL_TURN;
        call_method(c, piece, METHOD_THROW, direction, speed, speed_down);
        crate::state.set(piece, crate::state(pile));
    } else if (!(crate::flags(pile) & crate::GIVES_NOTHING)) {
        hidden_toy_out(c, place);
    }
}

void break_up(CPU* c, u32 pile) {
    const Box box = box_of(crate::sides(pile));
    const u32 middle = pile + crate::BODY + body::POSITION;
    const s32 half_square = SQUARE / 2;
    const s32 first_x = position::x(middle) - (s32)box.wide * half_square;
    const s32 first_y = position::y(middle) - (s32)box.high * half_square;
    const s32 first_z = position::z(middle) - (s32)box.deep * half_square;
    const StackRoom stack(c, 80);
    const u32 place = stack.at(32);
    pad_leave(pile);
    body::shape.set(pile + crate::BODY, body::BALL);
    crate::sides.set(pile, crate::SINGLE);
    for (u32 x = 0; x < box.wide; x++)
        for (u32 y = 0; y < box.high; y++)
            for (u32 z = 0; z < box.deep; z++) {
                position::x.set(place, (s16)(first_x + (s32)x * SQUARE));
                position::y.set(place, (s16)(first_y + (s32)y * SQUARE));
                position::z.set(place, (s16)(first_z + (s32)z * SQUARE));
                const bool first = !x && !y && !z;
                piece_out(c, pile, first ? pile : one_more_crate(c), place);
            }
}
} // namespace

// GAME 800E69D0: who has a crate lets it go. Takes the crate and the place. Gives how high it came to be: 256 on the
// ground or a pad, 512 on another crate or when it hopped away, 1024 above that. Nobody asks.
void crate_put_down(CPU* c) {
    const u32 crate = c->r[4];
    const u32 place = c->r[5];
    const u32 heights[] = {256, 512, 1024};
    call_method(c, crate, METHOD_SET_HOLDER, 0);
    copy_position(crate + crate::POSITION, place);
    if (hop_away(c, crate)) {
        c->r[2] = heights[1];
        return;
    }
    u32 layer = 0;
    if (put_on_pad(c, crate, layer)) {
        mem_write16(LAYER_PUT_AT, (u16)layer);
        sound_at(c, SOUND_PUT_DOWN, crate);
        crate::state.set(crate, crate::state(crate) & ~crate::CARRIED);
        c->r[2] = heights[std::min(layer, 2u)];
        return;
    }
    position::y.set(crate + crate::SPEED, 0);
    crate::state.set(crate, (crate::state(crate) | crate::LOOSE) & ~crate::CARRIED);
    c->r[2] = heights[0];
}

// GAME 800E6CB4: a crate is opened: what is inside comes out. Takes the crate, and the unit that opened it or 0. The crate
// itself is removed by whoever calls.
void crate_open(CPU* c) {
    const StackRoom stack(c, 48);
    Opening opening;
    opening.crate = c->r[4];
    opening.who = c->r[5];
    opening.place = opening.crate + crate::POSITION;
    opening.box = stack.at(16);
    const Box box = box_of(crate::sides(opening.crate));
    position::x.set(opening.box, (s16)box.wide);
    position::y.set(opening.box, (s16)box.high);
    position::z.set(opening.box, (s16)box.deep);
    count_for_team(c, opening);
    const u32 colour = turret_kit_open(opening.crate, crate::flags(opening.crate)) & crate::COLOURS;
    if (colour == crate::BLUE) open_blue(c, opening);
    else if (colour) open_black(c, opening);
    else open_red(c, opening);
}

// GAME 800E8694: a crate flies off, tumbling. Takes the crate, the direction, how fast it goes that way, and how fast down
// (s16, negative upwards). One that a vehicle has stays there. METHOD_THROW of a crate.
void crate_throw(CPU* c) {
    const u32 crate = c->r[4];
    const u16 direction = (u16)c->r[5];
    const s16 push = (s16)c->r[6];
    const s32 speed_down = (s16)c->r[7];
    const s32 steps_of_speed = 64;
    const u32 radius = 128;
    const u32 body = crate + crate::BODY;
    if (crate::state(crate) & crate::IN_VEHICLE) return;
    body::shape.set(body, body::BALL);
    body::radius.set(body, radius);
    body::radius_squared.set(body, radius * radius);
    crate::flags.set(crate, crate::flags(crate) | crate::TUMBLES);
    crate::state.set(crate, crate::state(crate) | crate::LOOSE);
    call_method(c, crate, METHOD_SET_HOLDER, 0);
    crate::state.set(crate, (crate::state(crate) | crate::THROWN) & ~crate::CARRIED);
    if (crate::on_pad(crate) != crate::NO_PAD) pad_leave(crate);
    position::y.set(crate + crate::SPEED, (s16)(speed_down * steps_of_speed));
    thing::heading.set(crate, direction);
    crate::push.set(crate, push);
}

// GAME 800E8798: something hits a crate: a shot, a vehicle, another crate. Takes the crate and what hits it.
void crate_hit(CPU* c) {
    const u32 crate = c->r[4];
    const u32 hitter = c->r[5];
    const u32 left_in_s2 = c->r[18];
    if (crate::sides(crate) != crate::SINGLE && !breaks_piles(c, hitter)) return;
    crate::flags.set(crate, crate::flags(crate) & ~crate::UNKNOWN_400);
    if (crate::state(crate) & crate::CARRIED) return;
    zone_forget(c, crate);
    const bool by_shot = kind_of(c, hitter) == KIND_SHOT;
    if (by_shot && crate::on_pad(crate) != crate::NO_PAD) {
        if (lets_nothing_out(c, hitter)) crate::flags.set(crate, crate::flags(crate) | crate::GIVES_NOTHING);
        break_up(c, crate);
        return;
    }
    push_away(c, crate, hitter, left_in_s2);
    if (by_shot) call_game(c, ENG_SHOT_ENDS_ON, kind_of(c, crate), hitter);
}

// GAME 800E8C24: a pile on a pad breaks up into its crates, which fly off. For those the battle has no room for, hidden
// toys come out. Takes the pile, which becomes the first of the crates.
void crate_break_up(CPU* c) {
    const u32 pile = c->r[4];
    break_up(c, pile);
}
