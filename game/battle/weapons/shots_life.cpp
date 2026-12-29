// shots_life.cpp - the rewrite, family OURS_SHOTS: how a shot begins and ends. The list of the shots of a battle, taking
// a place in it and giving it back, the launch, and the round that gives each shot its step.
//
// The game keeps every shot in one list with a fixed number of places. Four kinds of record share it:
//   a shot    what flies: a bullet, a rocket, a grenade
//   a blow    a hit from close by, without anything that flies: a punch, a kick. There are three sorts of them, and the
//             third is what a unit does to a stunned one, to grab it
//   a blast   an explosion, for the one step it lasts
//   a puddle  what burns or freezes on the ground for a while where a shot came down
// A kind is known by its table of routines (shot::routines). A record is made by its kind's own routine, then launched
// through the table, stepped once for every step of the rules, and ended through the table.
//
// Each routine here stands for one of the game's (recomp/shots.inc) and leaves the same memory.
#include "game/battle/memory/lists.h"
#include "game/battle/models/figures.h"
#include "game/recompiled/region.h"
#include "shots.h"
#include <algorithm>

namespace shots {
namespace {

// ---- the list, and the kinds' tables
const u32 LIST = ra(0x801198F8u);
const u32 RECORDS_AT = ra(0x8011A690u);          // -> the record of the first place
const u32 SHOT_ROUTINES = ra(0x800C7F44u);
const u32 BLOW_ROUTINES = ra(0x800C81E4u);
const u32 SECOND_BLOW_ROUTINES = ra(0x800C8134u); // the one of ENG 80065890
const u32 THIRD_BLOW_ROUTINES = ra(0x800C8084u);  // the one of ENG 800627E0
const u32 BLAST_ROUTINES = ra(0x800C833Cu);
const u32 PUDDLE_ROUTINES = ra(0x800C8294u);

// ---- the game's routines used here, with what they take
const u32 ROUTINE_MAKE_SPHERE = ra(0x8007CBACu); // (the part of a record that says what it hits with)
const u32 ROUTINE_FORGET_THING = ra(0x80076954u); // (a record, a thing that ends)
const u32 ROUTINE_NEW_EFFECT = ra(0x80084314u);  // (): the record of a new effect, 0 when there are too many
const u32 ROUTINE_MAKE_GLOW = ra(0x8008E3D8u);   // (an effect, the thing it stays with, ...): the effect

constexpr u32 HIT_PART = 104;                    // where in a record the part begins that says what it hits with
constexpr s32 ONE = 4096;                        // one, for a share
constexpr s32 WIDEST_IN_FLIGHT = 256;            // the sphere of a shot that flies is no wider, whatever its explosion

constexpr u32 BURNING_GLOW = 0x506080, FREEZING_GLOW = 0xFF5000;   // blue, green, red

u32 record_of(u32 number) {
    return mem_read32(RECORDS_AT) + number * shot::SIZE;
}

bool list_is_full() {
    return game_list::used(LIST) >= shots_most();
}

void clear_shot(u32 the_shot) {
    shot::type.set(the_shot, 0);
    shot::state.set(the_shot, 0);
    shot::fuse_left.set(the_shot, -1);
    shot::range_left.set(the_shot, 0);
    shot::prey.set(the_shot, 0);
    shot::owner.set(the_shot, 0);
    shot::trail.set(the_shot, 0);
}

u32 routines_of(BlowSort sort) {
    switch (sort) {
    case BlowSort::SECOND: return SECOND_BLOW_ROUTINES;
    case BlowSort::THIRD: return THIRD_BLOW_ROUTINES;
    default: return BLOW_ROUTINES;
    }
}

// what an explosion and a puddle have in common
u32 make_round(CPU* c, u32 one, bool battle_knows, u32 routines) {
    make(c, one, battle_knows);
    shot::routines.set(one, routines);
    if (!one) return 0;
    shot::model.set(one, 0);
    shot::shape.set(one, shot::SPHERE);
    return one;
}

// ---- ending
void stop_drawing(CPU* c, u32 the_shot) {
    const u32 model = shot::model(the_shot);
    if (model) {
        const u32 figure = drawn_thing::figure(model);
        drawn_thing::mesh.set(model, 0);
        if (figure) {
            figures::give_back_bones(figure);
            drawn_thing::figure.set(model, 0);
        }
        figures::give_back_figure(model);
        shot::model.set(the_shot, 0);
    }
    const u32 trail = shot::trail(the_shot);
    if (trail) {
        call_method(c, seen_effect::routines(trail), END, trail, END_FOR_GOOD);
        shot::trail.set(the_shot, 0);
    }
}

// ---- launching
void light_fuse(u32 the_shot, u32 type) {
    // one that bursts into others does so where its flight ends, and has no use for a fuse
    if (!shot_type::has_fuse(type) || shot_type::children(type) > 0) return;
    shot::fuse_left.set(the_shot, (s16)shot_type::fuse(type));
    // a grenade's fuse burns only from the first time it touches the ground
    const bool waits_for_ground = shot_type::kind(type) == shot_type::FUSED;
    set_flag(shot::state, the_shot, waits_for_ground ? shot::HAS_FUSE : shot::HAS_FUSE | shot::FUSE_BURNS);
}

// For one that gains speed, the faster it may go the less the air slows it; the others have the drag of their type.
// (The game stops with an error for one that gains speed and has no top speed: no weapon has such a shot.)
s32 drag_of(u32 type) {
    const s32 top_speed = shot_type::top_speed(type);
    if (shot_type::speed_gain(type) && top_speed) return ONE / top_speed;
    return std::min<s32>(shot_type::drag(type), ONE);
}

}

u32 take_place() {
    if (list_is_full()) return 0;
    const s32 number = (s16)lists::take(LIST);
    const u32 the_shot = record_of((u32)number);
    shot::number.set(the_shot, (s16)number);
    return the_shot;
}

void give_back_place(u32 the_shot) { lists::give_back(LIST, (u32)(s32)shot::number(the_shot)); }

// (A shot that could not be launched is ended at once, and yet given back. A launch never fails, so no one sees it.)
u32 make_and_launch(CPU* c, u32 type, u32 shooter) {
    if (!type) return 0;
    const u32 the_shot = take_place();
    if (!the_shot) return 0;
    make(c, the_shot, true);
    const bool launched = call_own(c, the_shot, LAUNCH, type, shooter);
    if (!launched) call_own(c, the_shot, END, END_FOR_GOOD);
    return the_shot;
}

void step_every_shot(CPU* c) {
    u32 number = game_list::first(LIST);
    while (number != game_list::END) {
        const u32 the_shot = record_of(number);
        number = game_list::next(LIST, number);   // before the step, which may free the place
        const bool goes_on = call_own(c, the_shot, STEP);
        if (!goes_on) call_own(c, the_shot, END, END_FOR_GOOD);
    }
}

// The game makes one even without a place for it, and then writes its table's address where no record is.
u32 make(CPU* c, u32 the_shot, bool battle_knows) {
    lists::begin_thing(c, the_shot, battle_knows);
    shot::routines.set(the_shot, SHOT_ROUTINES);
    if (!the_shot) return 0;
    clear_shot(the_shot);
    shot::age.set(the_shot, 0);
    shot::spares.set(the_shot, 0);
    return the_shot;
}

u32 make_unused(CPU* c, u32 the_shot) {
    lists::make_bare(the_shot);
    call_game(c, ROUTINE_MAKE_SPHERE, the_shot + HIT_PART);
    shot::routines.set(the_shot, SHOT_ROUTINES);
    if (the_shot) clear_shot(the_shot);
    return the_shot;
}

u32 make_blow(CPU* c, u32 blow, bool battle_knows, BlowSort sort) {
    make(c, blow, battle_knows);
    if (blow) shot::model.set(blow, 0);
    shot::routines.set(blow, routines_of(sort));
    return blow;
}

u32 make_blast(CPU* c, u32 blast, bool battle_knows) { return make_round(c, blast, battle_knows, BLAST_ROUTINES); }

u32 make_puddle(CPU* c, u32 puddle, bool battle_knows) { return make_round(c, puddle, battle_knows, PUDDLE_ROUTINES); }

// While it ends, a record is a plain shot, whatever it was.
void end(CPU* c, u32 the_shot, bool free_its_place) {
    shot::routines.set(the_shot, SHOT_ROUTINES);
    stop_drawing(c, the_shot);
    lists::take_out_of_battle(c, the_shot);
    lists::end_thing(c, the_shot, false);
    if (free_its_place) give_back_place(the_shot);
}

void launch(u32 the_shot, u32 type, u32 shooter) {
    shot::angles.set(the_shot, 0, 0);
    shot::angles.set(the_shot, 1, 0);
    shot::spin.set(the_shot, 0);
    shot::unknown_198.set(the_shot, 0);
    shot::state.set(the_shot, shot::GOING);
    shot::weapon.set(the_shot, 0);
    shot::owner.set(the_shot, shooter);
    shot::shooter.set(the_shot, shooter);
    if (shooter) lists::start_to_watch(the_shot, shooter);

    shot::type.set(the_shot, type);
    shot::range_left.set(the_shot, shot_type::range(type));
    if (shot_type::range(type)) set_flag(shot::state, the_shot, shot::HAS_RANGE);
    light_fuse(the_shot, type);

    if (!shot_type::speed_gain(type)) set_flag(shot::body_flags, the_shot, shot::FALLS);
    shot::thrust.set(the_shot, shot_type::top_speed(type));
    shot::drag.set(the_shot, drag_of(type));

    const s32 reach = std::min<s32>(shot_type::reach(type), WIDEST_IN_FLIGHT);
    shot::shape.set(the_shot, shot::SPHERE);
    shot::reach.set(the_shot, (u16)reach);
    shot::reach_squared.set(the_shot, (u32)(reach * reach));
}

void launch_blast(u32 blast, u32 type, u32 shooter) {
    shot::type.set(blast, type);
    shot::owner.set(blast, shooter);
    if (shooter) lists::start_to_watch(blast, shooter);
}

void launch_puddle(CPU* c, u32 puddle, u32 type, u32 shooter) {
    launch(puddle, type, shooter);
    const bool burns = shot_type::temperature(shot::type(puddle)) > 0;
    const u32 colour = burns ? BURNING_GLOW : FREEZING_GLOW;
    const u32 effect = call_game(c, ROUTINE_NEW_EFFECT);
    constexpr u32 LOOK = 24, SIZE = 180, UNKNOWN_1 = 1, UNKNOWN_2 = (u32)-1, UNKNOWN_3 = 31, UNKNOWN_4 = 1;
    const u32 glow = call_game(c, ROUTINE_MAKE_GLOW,
                               {effect, puddle, LOOK, colour, SIZE, UNKNOWN_1, UNKNOWN_2, UNKNOWN_3, UNKNOWN_4, 0, 0});
    shot::trail.set(puddle, glow);
}

// Without its owner a shot falls.
void forget(CPU* c, u32 the_shot, u32 ended) {
    if (shot::prey(the_shot) == ended) shot::prey.set(the_shot, 0);
    if (shot::shooter(the_shot) == ended) shot::shooter.set(the_shot, 0);
    if (shot::owner(the_shot) == ended) {
        shot::owner.set(the_shot, 0);
        shot::range_left.set(the_shot, 0);
        set_flag(shot::body_flags, the_shot, shot::FALLS);
    }
    if (shot::spares(the_shot) == ended) shot::spares.set(the_shot, 0);
    call_game(c, ROUTINE_FORGET_THING, the_shot, ended);
}

// Without who strikes there is no blow.
void forget_striker(CPU* c, u32 blow, u32 ended) {
    if (shot::owner(blow) == ended) {
        shot::owner.set(blow, 0);
        clear_flag(shot::state, blow, shot::GOING);
    }
    call_game(c, ROUTINE_FORGET_THING, blow, ended);
}

// ---------------------------------------------------------------- still called by their addresses (recomp/shots.inc)
u32 take_place(CPU*) { return take_place(); }                                                   // GAME 80106E34
u32 make_and_launch(CPU* c) { return make_and_launch(c, c->r[4], c->r[5]); }                    // GAME 80106EA0
void step_all(CPU* c) { step_every_shot(c); }                                                   // GAME 80106F58
void give_place_back(CPU* c) { give_back_place(c->r[4]); }                                      // GAME 80107024
u32 make(CPU* c) { return make(c, c->r[4], c->r[5] != 0); }                                     // GAME 8010779C
u32 make_unused(CPU* c) { return make_unused(c, c->r[4]); }                                     // GAME 801077FC
void end(CPU* c) { end(c, c->r[4], frees_place(c->r[5])); }                                     // GAME 80107868
u32 tell_kind(CPU*) { return KIND_SHOT; }                                                       // GAME 80107930
u32 tell_sort(CPU*) { return thing::SHOT; }                                                     // GAME 80107938
u32 launch(CPU* c) { launch(c->r[4], c->r[5], c->r[6]); return 1; }                             // GAME 80107988
void forget(CPU* c) { forget(c, c->r[4], c->r[5]); }                                            // GAME 80109C40
void leave_battle(CPU* c) { lists::take_out_of_battle(c, c->r[4]); }                            // GAME 8010A030
u32 is_no_blow(CPU*) { return 0; }                                                              // GAME 8010C114
void end_blow(CPU* c) { end(c, c->r[4], frees_place(c->r[5])); }                                // GAME 8010D230
u32 make_blow(CPU* c) { return make_blow(c, c->r[4], c->r[5] != 0, BlowSort::FIRST); }          // GAME 8010D284
void forget_striker(CPU* c) { forget_striker(c, c->r[4], c->r[5]); }                            // GAME 8010DBCC
void end_second_blow(CPU* c) { end(c, c->r[4], frees_place(c->r[5])); }                         // GAME 8010DC90
u32 make_second_blow(CPU* c) { return make_blow(c, c->r[4], c->r[5] != 0, BlowSort::SECOND); }  // GAME 8010DCE4
void end_third_blow(CPU* c) { end(c, c->r[4], frees_place(c->r[5])); }                          // GAME 8010DD20
u32 make_third_blow(CPU* c) { return make_blow(c, c->r[4], c->r[5] != 0, BlowSort::THIRD); }    // GAME 8010DD74
void end_blast(CPU* c) { end(c, c->r[4], frees_place(c->r[5])); }                               // GAME 8010DF10
u32 make_blast(CPU* c) { return make_blast(c, c->r[4], c->r[5] != 0); }                         // GAME 8010DF64
u32 launch_blast(CPU* c) { launch_blast(c->r[4], c->r[5], c->r[6]); return 1; }                 // GAME 8010DFE0
void end_puddle(CPU* c) { end(c, c->r[4], frees_place(c->r[5])); }                              // GAME 8010E104
u32 make_puddle(CPU* c) { return make_puddle(c, c->r[4], c->r[5] != 0); }                       // GAME 8010E1A0
u32 launch_puddle(CPU* c) { launch_puddle(c, c->r[4], c->r[5], c->r[6]); return 1; }            // GAME 8010E1E0

}
