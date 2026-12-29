// crates_life.cpp - the rewrite of the crates (crates.h), second part: how a crate comes into the battle, gets its colour,
// passes from hand to hand and goes.
//
// One place of the list of crates is made into a crate, red at first. Then it falls, lies about, stands on a pad, is
// carried by a unit or taken along by a vehicle; each of these ties it to something, which has to be undone when it
// changes hands. At its end its place is free for the next one.
#include "crates.h"
#include "game/battle/buddies/units.h"
#include "game/battle/map/ground_load.h"
#include "game/battle/maths/calculations.h"
#include "game/console/psx.h"
#include "game/battle/memory/lists.h"
#include "game/battle/models/figures.h"
#include "game/battle/models/models.h"
#include "game/battle/physics/physics.h"
#include "game/recompiled/game_call.h"
#include <iterator>

using namespace crates;

namespace {
const u32 BLUE_CRATES = ra(0x80119C10u);          // how many blue crates the battle has, for the computer's teams

// The looks of a crate: the same picture in other colours.
const u32 LOOK_RED = 0;
const u32 LOOK_BLUE = 1;
const u32 LOOK_BLACK = 2;

const u32 LOOKS = ra(0x800C00C8u);                // where the pictures of the three colours are (picture_place)
u32 look_at(u32 look) { return LOOKS + look * picture_place::SIZE; }

void set_colour(u32 crate, u32 colour, u32 look) {
    crate::flags.set(crate, (crate::flags(crate) & ~crate::COLOURS) | colour);
    crate::look.set(crate, look_at(look));
}

void count_blue(s32 more) { mem_write32(BLUE_CRATES, mem_read32(BLUE_CRATES) + (u32)more); }

void end_figure(u32 thing) {
    const u32 figure = thing::skeleton(thing);
    if (!figure) return;
    const u32 bones = figure::bones(figure);
    figure::model.set(figure, 0);
    if (bones) {
        figures::give_back_bones(bones);
        figure::bones.set(figure, 0);
    }
    figures::give_back_figure(figure);
    thing::skeleton.set(thing, 0);
}

void leave_pad(u32 crate) {
    if (crate::on_pad(crate) != crate::NO_PAD) pad_leave(crate);
}
} // namespace

namespace crates {
// The picture has a row of colours for each look, and then the same three again for the last maps
void find_looks(CPU* c, bool others) {
    const u32 ROUTINE_FIND_PICTURE = ra(0x8004126Cu), NAME = ra(0x80053ED8u);    // (its name, 1: it may be lacking) -> it, 0 none
    constexpr u32 NEXT_ROW = 64;                  // in picture_place::palette
    constexpr struct { u32 look, row; } LOOKS_IN_PICTURE[] = {{LOOK_RED, 0}, {LOOK_BLACK, 1}, {LOOK_BLUE, 2}};
    const u32 picture = call_game(c, ROUTINE_FIND_PICTURE, NAME, 0);
    if (!picture) return;
    const u32 first_row = others ? (u32)std::size(LOOKS_IN_PICTURE) : 0;
    for (const auto& one : LOOKS_IN_PICTURE) {
        const u32 place = look_at(one.look);
        models::set_picture_place(place, picture, terrain::palette_of(c, picture));
        picture_place::palette.set(place, (u16)(picture_place::palette(place) + (first_row + one.row) * NEXT_ROW));
    }
}

Direction direction_at(u32 angle) { return {maths::sine((s32)angle), maths::cosine((s32)angle)}; }

void zone_forget(u32 crate) {
    const u32 zone = crate::zone(crate);
    if (!zone) return;
    const u32 colour = crate::flags(crate) & crate::BLUE ? 1 : 0;
    lists::watch_once_less(zone, crate);
    zone::waiting.set(zone, colour, (u16)(zone::waiting(zone, colour) - 1));
    crate::zone.set(crate, 0);
}

// A crate, red and at the origin, in a place of the list. Whoever calls gives it its position.
u32 begin(CPU* c, u32 place, bool in_battle) {
    const u32 crate = place;
    const u16 swing_at_first = 128;
    const s16 one = 4096;
    lists::begin_thing(c, crate, in_battle != 0);
    thing::routines.set(crate, CRATE.mark);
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

// A mission's crate, which is kicked open where it lies.
void make_black(u32 crate) { set_colour(crate, crate::BLACK, LOOK_BLACK); }

// It stops where it is and falls.
void out_of_vehicle(u32 crate) {
    const u32 vehicle = crate::vehicle(crate);
    clear_vector(crate + crate::SPEED);
    if (vehicle) lists::watch_once_less(crate, vehicle);
    crate::vehicle.set(crate, 0);
    body::shape.set(crate + crate::BODY, body::PILLAR);
    crate::state.set(crate, (crate::state(crate) & ~crate::IN_VEHICLE) | crate::LOOSE);
}

// One that is blue already is counted again: the game's own mistake.
void make_blue(u32 crate) {
    set_colour(crate, crate::BLUE, LOOK_BLUE);
    count_blue(1);
}

// In the air a crate is a ball, a little wider than the crate itself.
void fall_from_sky(u32 crate) {
    const s16 speed_down = 1920;
    const u32 radius = 192;
    const u32 body = crate + crate::BODY;
    position::y.set(crate + crate::SPEED, speed_down);
    physics::put_middle_at(body, crate + crate::POSITION);
    body::shape.set(body, body::BALL);
    body::radius.set(body, radius);
    body::radius_squared.set(body, radius * radius);
    crate::landing_x.set(crate, crate::x(crate));
    crate::landing_z.set(crate, crate::z(crate));
}

// Undoes everything that ties the crate to the rest of the battle.
void leave_all(CPU* c, u32 crate) {
    leave_pad(crate);
    if (crate::flags(crate) & crate::BLUE) count_blue(-1);
    lists::take_out_of_battle(c, crate);
}

void end(CPU* c, u32 crate, bool place_too) {
    thing::routines.set(crate, CRATE.mark);
    end_figure(crate);
    leave_all(c, crate);
    lists::end_thing(c, crate);
    if (place_too) give_back_place(crate);
}

void set_holder(u32 crate, u32 holder) {
    const u32 before = crate::holder(crate);
    if (before) lists::watch_once_less(crate, before);
    if (holder) lists::start_to_watch(crate, holder);
    crate::holder.set(crate, holder);
}

void picked_up(CPU* c, u32 crate, u32 unit) {
    physics::leave_sector(c, crate);
    type_of_crate(crate).set_holder(c, crate, unit);
    zone_forget(crate);
    leave_pad(crate);
    crate::state.set(crate, (crate::state(crate) & ~crate::LOOSE) | crate::CARRIED);
}

// A crate that is about to be removed stays as it is.
void into_vehicle(CPU* c, u32 crate, u32 vehicle) {
    if (crate::flags(crate) & crate::OVER) return;
    physics::leave_sector(c, crate);
    const u32 before = crate::vehicle(crate);
    if (before) lists::watch_once_less(crate, before);
    if (vehicle) lists::start_to_watch(crate, vehicle);
    crate::vehicle.set(crate, vehicle);
    zone_forget(crate);
    leave_pad(crate);
    body::shape.set(crate + crate::BODY, body::NONE);
    crate::state.set(crate, (crate::state(crate) & ~crate::LOOSE) | crate::IN_VEHICLE);
}
} // namespace crates

// ---------------------------------------------------------------- still called by their addresses (recomp/crates.inc)
u32 crate_begin(CPU* c) { return begin(c, c->r[4], c->r[5] != 0); }    // GAME 800E6708
void crate_end(CPU* c) { end(c, c->r[4], c->r[5] & 1); }               // GAME 800E67A0
void crate_leave_all(CPU* c) { leave_all(c, c->r[4]); }                // GAME 800E6838
void crate_set_holder(CPU* c) { set_holder(c->r[4], c->r[5]); }        // GAME 800E68A0
void crate_picked_up(CPU* c) { picked_up(c, c->r[4], c->r[5]); }       // GAME 800E6904
void crate_into_vehicle(CPU* c) { into_vehicle(c, c->r[4], c->r[5]); } // GAME 800E6B64
void crate_out_of_vehicle(CPU* c) { out_of_vehicle(c->r[4]); }         // GAME 800E6C58
void crate_make_black(CPU* c) { make_black(c->r[4]); }                 // GAME 800E9120
void crate_make_blue(CPU* c) { make_blue(c->r[4]); }                   // GAME 800E9160
