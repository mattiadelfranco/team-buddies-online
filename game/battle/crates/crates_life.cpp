// crates_life.cpp - the rewrite of the crates (crates.h), second part: how a crate comes into the battle, gets its colour,
// passes from hand to hand and goes.
//
// One place of the list of crates is made into a crate, red at first. Then it falls, lies about, stands on a pad, is
// carried by a unit or taken along by a vehicle; each of these ties it to something, which has to be undone when it
// changes hands. At its end its place is free for the next one.
#include "crates.h"
#include "game/console/psx.h"

using namespace crates;

namespace {
const u32 CRATE_ROUTINES = ra(0x800C63D0u);       // the table of a crate's own routines (Method)
const u32 BLUE_CRATES = ra(0x80119C10u);          // how many blue crates the battle has, for the computer's teams

// The looks of a crate, for the routine that tells where one is kept.
const u32 LOOK_RED = 0;
const u32 LOOK_BLUE = 1;
const u32 LOOK_BLACK = 2;

// Routines of the game that are called from here.
const u32 ENG_THING_BEGIN = ra(0x800757DCu);      // (thing, is it in the battle): what all things have, at rest
const u32 ENG_THING_END = ra(0x800758DCu);        // (thing, free its memory too)
const u32 ENG_THING_LEAVE = ra(0x80075964u);      // (thing): out of the links and of the ground's squares
const u32 ENG_ON_SQUARE = ra(0x80075994u);        // (thing, leave): which things are on a square of ground: this one no longer
const u32 ENG_BODY_MOVE = ra(0x80080EF4u);        // (body, position): its middle is there now
const u32 ENG_BONES_END = ra(0x800AE058u);        // (bones): their place can be taken again
const u32 ENG_FIGURE_END = ra(0x800ADAB0u);       // (figure): the same
const u32 EXE_RANDOM = ra(0x80020984u);
const u32 RETURN_ADDRESS = ra(0x800E4B20u);       // any address of the game's code: the routines called come back to C++

// The game writes these as two words: the unused two bytes after the third number are cleared as well.
void clear_vector(u32 at) {
    mem_write32(at, 0);
    mem_write32(at + 4, 0);
}

const u32 LOOKS = ra(0x800C00C8u);                // where the pictures of the three colours are (picture_place)
u32 look_at(u32 look) { return LOOKS + look * picture_place::SIZE; }

void set_colour(u32 crate, u32 colour, u32 look) {
    crate::flags.set(crate, (crate::flags(crate) & ~crate::COLOURS) | colour);
    crate::look.set(crate, look_at(look));
}

void count_blue(s32 more) { mem_write32(BLUE_CRATES, mem_read32(BLUE_CRATES) + (u32)more); }

void end_figure(CPU* c, u32 thing) {
    const u32 figure = thing::skeleton(thing);
    if (!figure) return;
    const u32 bones = figure::bones(figure);
    figure::model.set(figure, 0);
    if (bones) {
        call_game(c, ENG_BONES_END, bones);
        figure::bones.set(figure, 0);
    }
    call_game(c, ENG_FIGURE_END, figure);
    thing::skeleton.set(thing, 0);
}

void leave_pad(u32 crate) {
    if (crate::on_pad(crate) != crate::NO_PAD) pad_leave(crate);
}
} // namespace

namespace crates {
u32 call_game(CPU* c, u32 routine, u32 first, u32 second, u32 third, u32 fourth) {
    c->r[4] = first;
    c->r[5] = second;
    c->r[6] = third;
    c->r[7] = fourth;
    c->r[31] = RETURN_ADDRESS;
    rec_lookup(routine)(c);
    return c->r[2];
}

Direction direction_at(u32 angle) {
    const u32 sines_and_cosines = ra(0x80014E9Cu);   // for each angle two s16
    const u32 full_turn = 4096;
    const u32 at = sines_and_cosines + 4 * (angle % full_turn);
    return {(s16)mem_read16(at), (s16)mem_read16(at + 2)};
}

u32 random_number(CPU* c) { return call_game(c, EXE_RANDOM, 0); }

// An entry of the table is two words: how far into the record the routine expects its thing, then the routine.
u32 call_method(CPU* c, u32 thing, Method method, u32 first, u32 second, u32 third) {
    const u32 entry = thing::routines(thing) + method;
    const u32 inside = (u32)(s32)(s16)mem_read16(entry);
    const u32 routine = mem_read32(entry + 4);
    if (!routine) return 0;   // the thing is gone and its record empty: the original's call does nothing either
    return call_game(c, routine, thing + inside, first, second, third);
}

void zone_forget(CPU* c, u32 crate) {
    const u32 zone = crate::zone(crate);
    if (!zone) return;
    const u32 colour = crate::flags(crate) & crate::BLUE ? 1 : 0;
    call_game(c, ENG_UNLINK, zone, crate);
    zone::waiting.set(zone, colour, (u16)(zone::waiting(zone, colour) - 1));
    crate::zone.set(crate, 0);
}

u32 begin(CPU* c, u32 place, bool in_battle) {
    const u32 crate = place;
    const u16 swing_at_first = 128;
    const s16 one = 4096;
    call_game(c, ENG_THING_BEGIN, crate, in_battle);
    thing::routines.set(crate, CRATE_ROUTINES);
    thing::skeleton.set(crate, 0);
    body::shape.set(crate + crate::BODY, body::NONE);
    crate::flags.set(crate, 0);
    crate::zone.set(crate, 0);
    crate::sides.set(crate, crate::SINGLE);
    crate::on_pad.set(crate, crate::NO_PAD);
    crate::swing_angle.set(crate, 0);
    crate::swing.set(crate, swing_at_first);
    crate::lean.set(crate, 0, 0);
    crate::lean.set(crate, 1, one);
    crate::lean.set(crate, 2, 0);
    for (u32 way = 0; way < 3; way++) crate::lean_speed.set(crate, way, 0);
    crate::holder.set(crate, 0);
    crate::vehicle.set(crate, 0);
    crate::look.set(crate, look_at(LOOK_RED));
    return crate;
}

void make_black(CPU* c, u32 crate) { set_colour(crate, crate::BLACK, LOOK_BLACK); }

void out_of_vehicle(CPU* c, u32 crate) {
    const u32 vehicle = crate::vehicle(crate);
    clear_vector(crate + crate::SPEED);
    if (vehicle) call_game(c, ENG_UNLINK, crate, vehicle);
    crate::vehicle.set(crate, 0);
    body::shape.set(crate + crate::BODY, body::PILLAR);
    crate::state.set(crate, (crate::state(crate) & ~crate::IN_VEHICLE) | crate::LOOSE);
}

void make_blue(CPU* c, u32 crate) {
    set_colour(crate, crate::BLUE, LOOK_BLUE);
    count_blue(1);
}

// In the air a crate is a ball, a little wider than the crate itself.
void fall_from_sky(CPU* c, u32 crate) {
    const s16 speed_down = 1920;
    const u32 radius = 192;
    const u32 body = crate + crate::BODY;
    position::y.set(crate + crate::SPEED, speed_down);
    call_game(c, ENG_BODY_MOVE, body, crate + crate::POSITION);
    body::shape.set(body, body::BALL);
    body::radius.set(body, radius);
    body::radius_squared.set(body, radius * radius);
    crate::landing_x.set(crate, crate::x(crate));
    crate::landing_z.set(crate, crate::z(crate));
}

void leave_all(CPU* c, u32 crate) {
    leave_pad(crate);
    if (crate::flags(crate) & crate::BLUE) count_blue(-1);
    call_game(c, ENG_THING_LEAVE, crate);
}
} // namespace crates

// GAME 800E6708: makes a crate, red and at the origin, in a place of the list. Whoever calls gives it its position.
// Takes the place, and whether the crate is part of the battle from now on. Gives the crate.
void crate_begin(CPU* c) {
    const u32 place = c->r[4];
    const u32 in_battle = c->r[5];
    c->r[2] = begin(c, place, in_battle);
}

// GAME 800E67A0: the end of a crate. Takes the crate, and what else to do: 1 gives its place in the list back.
void crate_end(CPU* c) {
    const u32 crate = c->r[4];
    const bool place_too = c->r[5] & 1;
    thing::routines.set(crate, CRATE_ROUTINES);
    end_figure(c, crate);
    leave_all(c, crate);
    call_game(c, ENG_THING_END, crate, 0);
    if (place_too) give_back_place(c, crate);
}

// GAME 800E6838: undoes everything that ties a crate to the rest of the battle. Takes the crate.
void crate_leave_all(CPU* c) {
    const u32 crate = c->r[4];
    leave_all(c, crate);
}

// GAME 800E68A0: notes who holds a crate. Takes the crate, and the holder or 0. METHOD_SET_HOLDER of a crate.
void crate_set_holder(CPU* c) {
    const u32 crate = c->r[4];
    const u32 holder = c->r[5];
    const u32 before = crate::holder(crate);
    if (before) call_game(c, ENG_UNLINK, crate, before);
    if (holder) call_game(c, ENG_LINK, crate, holder);
    crate::holder.set(crate, holder);
}

// GAME 800E6904: a unit takes a crate in its hands. Takes the crate and the unit.
void crate_picked_up(CPU* c) {
    const u32 crate = c->r[4];
    const u32 unit = c->r[5];
    call_game(c, ENG_ON_SQUARE, crate, 1);
    call_method(c, crate, METHOD_SET_HOLDER, unit);
    zone_forget(c, crate);
    leave_pad(crate);
    crate::state.set(crate, (crate::state(crate) & ~crate::LOOSE) | crate::CARRIED);
}

// GAME 800E6B64: a vehicle takes a crate along. Takes the crate and the vehicle. A crate that is about to be removed stays
// as it is.
void crate_into_vehicle(CPU* c) {
    const u32 crate = c->r[4];
    const u32 vehicle = c->r[5];
    if (crate::flags(crate) & crate::OVER) return;
    call_game(c, ENG_ON_SQUARE, crate, 1);
    const u32 before = crate::vehicle(crate);
    if (before) call_game(c, ENG_UNLINK, crate, before);
    if (vehicle) call_game(c, ENG_LINK, crate, vehicle);
    crate::vehicle.set(crate, vehicle);
    zone_forget(c, crate);
    leave_pad(crate);
    body::shape.set(crate + crate::BODY, body::NONE);
    crate::state.set(crate, (crate::state(crate) & ~crate::LOOSE) | crate::IN_VEHICLE);
}

// GAME 800E6C58: a vehicle lets a crate go: it stops where it is and falls. Takes the crate.
void crate_out_of_vehicle(CPU* c) {
    const u32 crate = c->r[4];
    out_of_vehicle(c, crate);
}

// GAME 800E9120: makes a crate black: one a mission drops, which is kicked open where it lies. Takes the crate.
void crate_make_black(CPU* c) {
    const u32 crate = c->r[4];
    make_black(c, crate);
}

// GAME 800E9160: makes a crate blue. Takes the crate. One that is blue already is counted again: the game's own mistake.
void crate_make_blue(CPU* c) {
    const u32 crate = c->r[4];
    make_blue(c, crate);
}
