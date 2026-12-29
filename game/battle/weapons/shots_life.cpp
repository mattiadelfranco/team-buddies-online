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
#include "shots.h"
#include "game/recompiled/region.h"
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
const u32 ROUTINE_TAKE_PLACE = ra(0x800749C4u);  // (a list): the number of the place, which is then in use
const u32 ROUTINE_FREE_PLACE = ra(0x80074A34u);  // (a list, the number of a place)
const u32 ROUTINE_MAKE_THING = ra(0x800757DCu);  // (a record, whether the battle is to know of it)
const u32 ROUTINE_MAKE_BARE = ra(0x80074AB0u);   // (a record): one the battle does not know of
const u32 ROUTINE_MAKE_SPHERE = ra(0x8007CBACu); // (the part of a record that says what it hits with)
const u32 ROUTINE_END_THING = ra(0x800758DCu);   // (a record, flags)
const u32 ROUTINE_THING_LEAVES = ra(0x80075964u); // (a record): off the ground's square, and no one points at it any more
const u32 ROUTINE_FORGET_THING = ra(0x80076954u); // (a record, a thing that ends)
const u32 ROUTINE_POINTS_AT = ra(0x800725A4u);   // (a record, a thing): the record is to hear when the thing ends
const u32 ROUTINE_FREE_FIGURE = ra(0x800AE058u); // (an animated figure)
const u32 ROUTINE_FREE_DRAWN = ra(0x800ADAB0u);  // (what was drawn for a thing)
const u32 ROUTINE_LAUNCH = ra(0x80107988u);      // (a shot, its type, who fires it): `launch` below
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

// ---- making
u32 place_for_new(CPU* c) {
    if (list_is_full()) return 0;
    const s32 number = (s16)call_game(c, ROUTINE_TAKE_PLACE, LIST);
    const u32 the_shot = record_of((u32)number);
    shot::number.set(the_shot, (s16)number);
    return the_shot;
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

// The game makes one even without a place for it, and then writes its table's address where no record is.
void make_shot(CPU* c, u32 the_shot, u32 battle_knows) {
    call_game(c, ROUTINE_MAKE_THING, the_shot, battle_knows);
    shot::routines.set(the_shot, SHOT_ROUTINES);
    if (!the_shot) return;
    clear_shot(the_shot);
    shot::age.set(the_shot, 0);
    shot::spares.set(the_shot, 0);
}

void make_any_blow(CPU* c, u32 blow, u32 battle_knows, u32 routines) {
    make_shot(c, blow, battle_knows);
    if (blow) shot::model.set(blow, 0);
    shot::routines.set(blow, routines);
}

void make_any_blast(CPU* c, u32 blast, u32 battle_knows, u32 routines) {
    make_shot(c, blast, battle_knows);
    shot::routines.set(blast, routines);
    if (!blast) return;
    shot::model.set(blast, 0);
    shot::shape.set(blast, shot::SPHERE);
}

// ---- ending
void give_back(CPU* c, u32 the_shot) {
    call_game(c, ROUTINE_FREE_PLACE, LIST, (u32)(s32)shot::number(the_shot));
}

void stop_drawing(CPU* c, u32 the_shot) {
    const u32 model = shot::model(the_shot);
    if (model) {
        const u32 figure = drawn_thing::figure(model);
        drawn_thing::mesh.set(model, 0);
        if (figure) {
            call_game(c, ROUTINE_FREE_FIGURE, figure);
            drawn_thing::figure.set(model, 0);
        }
        call_game(c, ROUTINE_FREE_DRAWN, model);
        shot::model.set(the_shot, 0);
    }
    const u32 trail = shot::trail(the_shot);
    if (trail) {
        call_method(c, seen_effect::routines(trail), END, trail, END_FOR_GOOD);
        shot::trail.set(the_shot, 0);
    }
}

// The end of any kind: while it ends, a record is a plain shot, whatever it was.
void end_any(CPU* c, u32 the_shot, u32 flags) {
    shot::routines.set(the_shot, SHOT_ROUTINES);
    stop_drawing(c, the_shot);
    call_game(c, ROUTINE_THING_LEAVES, the_shot);
    call_game(c, ROUTINE_END_THING, the_shot, 0);
    if (flags & FREE_ITS_PLACE) give_back(c, the_shot);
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

// GAME 80106E34: a place in the list for a new shot. What is there is not made yet.
// out: the record of the place, 0 when all are in use
u32 take_place(CPU* c) {
    return place_for_new(c);
}

// GAME 80106EA0: a weapon's new shot, made and launched.
// in: its type, who fires it. out: the shot; 0 without a type or a place.
// (A shot that could not be launched is ended at once, and yet given back. A launch never fails, so no one sees it.)
u32 make_and_launch(CPU* c) {
    const u32 type = c->r[4];
    const u32 shooter = c->r[5];
    if (!type) return 0;
    const u32 the_shot = place_for_new(c);
    if (!the_shot) return 0;
    make_shot(c, the_shot, 1);
    const bool launched = call_method(c, shot::routines(the_shot), LAUNCH, the_shot, type, shooter);
    if (!launched) call_method(c, shot::routines(the_shot), END, the_shot, END_FOR_GOOD);
    return the_shot;
}

// GAME 80106F58: the round of all the shots, once for every step of the rules. One whose step says that it is over is
// ended and its place is free.
void step_all(CPU* c) {
    u32 number = game_list::first(LIST);
    while (number != game_list::END) {
        const u32 the_shot = record_of(number);
        number = game_list::next(LIST, number);   // before the step, which may free the place
        const bool goes_on = call_method(c, shot::routines(the_shot), STEP, the_shot);
        if (!goes_on) call_method(c, shot::routines(the_shot), END, the_shot, END_FOR_GOOD);
    }
}

// GAME 80107024: a shot's place is free again.
// in: the shot
void give_place_back(CPU* c) {
    give_back(c, c->r[4]);
}

// GAME 8010779C: makes a shot in its place.
// in: the record, 1 for one the battle is to know of. out: the record
u32 make(CPU* c) {
    const u32 the_shot = c->r[4];
    make_shot(c, the_shot, c->r[5]);
    return the_shot;
}

// GAME 801077FC: puts in order a place that no shot has used yet, as the battle is loaded (80106DAC, for each place).
// in: the record. out: the record
u32 make_unused(CPU* c) {
    const u32 the_shot = c->r[4];
    call_game(c, ROUTINE_MAKE_BARE, the_shot);
    call_game(c, ROUTINE_MAKE_SPHERE, the_shot + HIT_PART);
    shot::routines.set(the_shot, SHOT_ROUTINES);
    if (the_shot) clear_shot(the_shot);
    return the_shot;
}

// GAME 80107868: the end of a shot: nothing is drawn for it any more, the battle no longer knows of it.
// in: the shot, FREE_ITS_PLACE or 0
void end(CPU* c) {
    end_any(c, c->r[4], c->r[5]);
}

// What the others ask of anything they meet (thing::Routine), answered for a shot
// GAME 80107930. out: what sort of record it is
u32 tell_kind(CPU*) { return KIND_SHOT; }

// GAME 80107938. out: what the computer takes it for, asked about a shot that a weapon may aim at (weapon_type::SHOTS)
u32 tell_sort(CPU*) { return thing::SHOT; }

// GAME 8010C114 (IS_BLOW). out: 0, it flies
u32 is_no_blow(CPU*) { return 0; }

// GAME 80107988: a shot is launched: it takes what its type says. Its place and its direction are given to it later.
// in: the shot, its type, who fires it or 0. out: 1, always
u32 launch(CPU* c) {
    const u32 the_shot = c->r[4];
    const u32 type = c->r[5];
    const u32 shooter = c->r[6];

    shot::angles.set(the_shot, 0, 0);
    shot::angles.set(the_shot, 1, 0);
    shot::spin.set(the_shot, 0);
    shot::unknown_198.set(the_shot, 0);
    shot::state.set(the_shot, shot::GOING);
    shot::weapon.set(the_shot, 0);
    shot::owner.set(the_shot, shooter);
    shot::shooter.set(the_shot, shooter);
    if (shooter) call_game(c, ROUTINE_POINTS_AT, the_shot, shooter);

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
    return 1;
}

// GAME 80109C40: something a shot points at has ended. Without its owner a shot falls.
// in: the shot, what ended
void forget(CPU* c) {
    const u32 the_shot = c->r[4];
    const u32 ended = c->r[5];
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

// GAME 8010A030: a shot leaves the ground it is over, and all that point at it hear of it.
// in: the shot
void leave_battle(CPU* c) {
    call_game(c, ROUTINE_THING_LEAVES, c->r[4]);
}

// GAME 8010D284, 8010DCE4, 8010DD74: make a blow, of each of the three sorts.
// in: the record, 1 for one the battle is to know of. out: the record
u32 make_blow(CPU* c) {
    const u32 blow = c->r[4];
    make_any_blow(c, blow, c->r[5], BLOW_ROUTINES);
    return blow;
}
u32 make_second_blow(CPU* c) {
    const u32 blow = c->r[4];
    make_any_blow(c, blow, c->r[5], SECOND_BLOW_ROUTINES);
    return blow;
}
u32 make_third_blow(CPU* c) {
    const u32 blow = c->r[4];
    make_any_blow(c, blow, c->r[5], THIRD_BLOW_ROUTINES);
    return blow;
}

// GAME 8010D230, 8010DC90, 8010DD20: end a blow, of each of the three sorts.
// in: the blow, FREE_ITS_PLACE or 0
void end_blow(CPU* c) {
    end_any(c, c->r[4], c->r[5]);
}
void end_second_blow(CPU* c) {
    end_any(c, c->r[4], c->r[5]);
}
void end_third_blow(CPU* c) {
    end_any(c, c->r[4], c->r[5]);
}

// GAME 8010DF64: makes an explosion.
// in: the record, 1 for one the battle is to know of. out: the record
u32 make_blast(CPU* c) {
    const u32 blast = c->r[4];
    make_any_blast(c, blast, c->r[5], BLAST_ROUTINES);
    return blast;
}

// GAME 8010DF10: the end of an explosion.
// in: the explosion, FREE_ITS_PLACE or 0
void end_blast(CPU* c) {
    end_any(c, c->r[4], c->r[5]);
}

// GAME 8010DFE0: an explosion begins. Its place and its size are given to it by who makes it.
// in: the explosion, the type of the shot that exploded, who fired it or 0. out: 1, always
u32 launch_blast(CPU* c) {
    const u32 blast = c->r[4];
    const u32 shooter = c->r[6];
    shot::type.set(blast, c->r[5]);
    shot::owner.set(blast, shooter);
    if (shooter) call_game(c, ROUTINE_POINTS_AT, blast, shooter);
    return 1;
}

// GAME 8010DBCC: something a blow points at has ended. Without who strikes there is no blow.
// in: the blow, what ended
void forget_striker(CPU* c) {
    const u32 blow = c->r[4];
    const u32 ended = c->r[5];
    if (shot::owner(blow) == ended) {
        shot::owner.set(blow, 0);
        clear_flag(shot::state, blow, shot::GOING);
    }
    call_game(c, ROUTINE_FORGET_THING, blow, ended);
}

// GAME 8010E1A0: makes a puddle.
// in: the record, 1 for one the battle is to know of. out: the record
u32 make_puddle(CPU* c) {
    const u32 puddle = c->r[4];
    make_any_blast(c, puddle, c->r[5], PUDDLE_ROUTINES);
    return puddle;
}

// GAME 8010E1E0: a puddle is launched, like any shot, with a glow that stays with it.
// in: the puddle, its type, who fires it or 0. out: 1, always
u32 launch_puddle(CPU* c) {
    const u32 puddle = c->r[4];
    const u32 launched = call_game(c, ROUTINE_LAUNCH, puddle, c->r[5], c->r[6]);
    const bool burns = shot_type::temperature(shot::type(puddle)) > 0;
    const u32 colour = burns ? BURNING_GLOW : FREEZING_GLOW;
    const u32 effect = call_game(c, ROUTINE_NEW_EFFECT);
    constexpr u32 LOOK = 24, SIZE = 180, UNKNOWN_1 = 1, UNKNOWN_2 = (u32)-1, UNKNOWN_3 = 31, UNKNOWN_4 = 1;
    const u32 glow = call_game(c, ROUTINE_MAKE_GLOW,
                               {effect, puddle, LOOK, colour, SIZE, UNKNOWN_1, UNKNOWN_2, UNKNOWN_3, UNKNOWN_4, 0, 0});
    shot::trail.set(puddle, glow);
    return launched;
}

// GAME 8010E104: the end of a puddle.
// in: the puddle, FREE_ITS_PLACE or 0
void end_puddle(CPU* c) {
    end_any(c, c->r[4], c->r[5]);
}

}
