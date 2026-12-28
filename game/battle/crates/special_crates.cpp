// special_crates.cpp - the rewrite's rules family: the crates that are out of the ordinary. The ball of a Bomb Ball battle
// is one, and a mission's script brings such crates too. Each is a crate with a fuse: once lit it burns down, and the crate
// bursts. When one comes, and what a goal is worth, is in battle_ball.cpp.
#include "game/battle/physics/physics.h"
#include "game/battle/weapons/shots.h"
#include "game/battle/teams/teams.h"

namespace {

const u32 CRATE_ROUTINES = ra(0x800C64C8u);          // the table of the routines of a special crate (thing::routines)
const u32 BALLS = ra(0x80119590u);                   // the special crates
const u32 BALL_LIST = ra(0x80119574u);               // those in the battle
const u32 BALL_PLACES = ra(0x8011958Cu);             // u16: how many the battle may have
const u32 LAST_TAKEN = ra(0x8011A370u);              // the place that was taken last
const u32 WAIT = ra(0x8011A374u);                    // s32: steps until the next one may come
constexpr u32 MAP_WITH_SPECIAL_CRATES = 4;           // the mission's

// of a crate, any crate (crates_*.cpp)
const u32 ROUTINE_BEGIN_RECORD = ra(0x800E66C0u);    // (it)
const u32 ROUTINE_BEGIN_CRATE = ra(0x800E6708u);     // (it, 1: it is in the battle)
const u32 ROUTINE_END_CRATE = ra(0x800E67A0u);       // (it, 1: its place too)
const u32 ROUTINE_SET_HOLDER = ra(0x800E68A0u);      // (it, who carries it or 0)
const u32 ROUTINE_THROW = ra(0x800E8694u);           // (it, the angle, how fast, how fast upwards)
const u32 ROUTINE_MOVE_CRATE = ra(0x800E7A4Cu);      // (it): its step
const u32 ROUTINE_MOVE_BODY = ra(0x80080EF4u);       // (a body, where its middle comes)

const u32 ROUTINE_LAY_OUT_LIST = ra(0x8007490Cu);    // (a list, how many places)
const u32 ROUTINE_TAKE_PLACE = ra(0x800749C4u);      // (a list) -> the place taken
const u32 ROUTINE_FREE_PLACE = ra(0x80074A34u);      // (a list, the place)

const u32 ROUTINE_NEW_DRAWN = ra(0x800ADA68u);       // () -> the record of what is drawn for a thing (figure)
const u32 ROUTINE_MAKE_DRAWN = ra(0x800ADAD8u);      // (that record, which kind of models, which of them)
const u32 ROUTINE_FREE_FIGURE = ra(0x800AE058u);     // (an animated figure)
const u32 ROUTINE_FREE_DRAWN = ra(0x800ADAB0u);      // (what was drawn for a thing)

const u32 ROUTINE_RANDOM = ra(0x800209DCu);
const u32 ROUTINE_GROUND_HEIGHT = ra(0x800AB6B0u);   // (-> a place)
const u32 ROUTINE_FIRST_UNIT = ra(0x800E38E8u), ROUTINE_NEXT_UNIT = ra(0x800E3D7Cu);   // of all; after the last the first again
const u32 ROUTINE_MIND_SEES = ra(0x800CD3D4u);       // (a mind, a crate)
const u32 ROUTINE_ZONES_AT = ra(0x800EC824u);        // (-> a place, where to list them): how many sensors' zones it is in
const u32 ROUTINE_BALL_IN_GOAL = ra(0x800ECD10u);    // (a goal's sensor, the ball)

const u32 ROUTINE_START_SOUND = ra(0x800401ECu);     // (which, -> where, how loud)
const u32 ROUTINE_SOUND = ra(0x800402E0u);           // the same
const u32 ROUTINE_NEW_SPARK = ra(0x800843E4u);       // () -> room for a small effect, 0 when there is none
const u32 ROUTINE_BLAST_MARK = ra(0x80087178u);      // (that room, -> a place, its size, how much higher)
const u32 ROUTINE_SHOW_EDGE_GLOW = ra(0x80087264u);  // (that room, x, y, z, its size)
const u32 ROUTINE_MAKE_CRATER = ra(0x800AC1F0u);     // (-> a place, how wide, how deep, how much it hurts)
const u32 ROUTINE_FIND_TOUCHED = ra(0x8006CA58u);    // (kinds of thing, a body, where to list them): how many it touches
const u32 ROUTINE_NEW_EFFECT = ra(0x80084314u);      // () -> the record of a new effect, 0 when there are too many
const u32 ROUTINE_SHOW_CLOUD = ra(0x80086228u);      // (an effect, -> where, 0, which look, size, 3, colour, colour at its end)

using shots::Vector;

u32 ball_at(u32 place) { return BALLS + place * special_crate::SIZE; }
u32 place_of(u32 ball) { return ball + crate::POSITION; }

u32 first_ball() {
    const u32 place = game_list::first(BALL_LIST);
    return place == game_list::END ? 0 : ball_at(place);
}

bool is_lit(u32 ball) { return crate::flags(ball) & crate::LIT; }
void light(u32 ball) { crate::flags.set(ball, crate::flags(ball) | crate::LIT); }

// It comes down here, or stands here
void land_at_its_place(u32 ball) {
    crate::landing_x.set(ball, crate::x(ball));
    crate::landing_z.set(ball, crate::z(ball));
}

void set_ball_body(u32 ball, u32 radius) {
    const u32 its_body = ball + crate::BODY;
    body::shape.set(its_body, body::BALL);
    body::radius.set(its_body, (u16)radius);
    body::radius_squared.set(its_body, radius * radius);
}

// ---------------------------------------------------------------- how it moves
// As it hits the ground it comes back up with a quarter of its speed, its way turned a little by chance
void bounce(CPU* c, u32 ball) {
    constexpr u32 LANDS = 24, LOUDNESS = 3000;
    constexpr u32 MOST_TURN = 64;                    // to each side
    const u32 place = place_of(ball);
    crate::speed_y.set(ball, (s16)(-(crate::speed_y(ball) * 1024) >> 12));
    crate::y.set(ball, (s16)call_game(c, ROUTINE_GROUND_HEIGHT, place));
    const u32 chance = call_game(c, ROUTINE_RANDOM);
    const Flat turn = direction_at((chance & (2 * MOST_TURN - 1)) - MOST_TURN);
    const s32 speed_z = crate::speed_z(ball);
    const s16 speed_x = (s16)((product(turn.z, crate::speed_x(ball)) - product(turn.x, speed_z)) >> 12);
    crate::speed_x.set(ball, speed_x);
    crate::speed_z.set(ball, (s16)(product(speed_x + speed_z, turn.x) >> 12));   // as the game has it: no true turn
    c->r[6] = LOUDNESS;
    call_game(c, ROUTINE_SOUND, LANDS, place);
}

// The part of the map that is played on: the tutorial and some missions leave the rest out
const u32 LEAST_X = ra(0x800C04FCu), LEAST_Z = ra(0x800C0504u), MOST_X = ra(0x800C0510u), MOST_Z = ra(0x800C0518u);
s16 edge(u32 address) { return (s16)mem_read16(address); }

// Along one way it stops at the edge, just inside
void stop_at_edge(u32 ball, const Field<s16>& place, const Field<s16>& speed, s32 comes_to) {
    // the game has the edges of x for z too
    const s32 least = edge(LEAST_X), most = edge(MOST_X);
    if (comes_to > least && comes_to < most) return;
    speed.set(ball, 0);
    place.set(ball, (s16)(comes_to <= least ? least + 1 : most - 1));
}

void stay_on_map(CPU* c, u32 ball) {
    constexpr u32 GLOW = 500, FIFTH_ARGUMENT = 16;
    const s16 x = (s16)(crate::x(ball) + (crate::speed_x(ball) >> 6));
    const s16 y = (s16)(crate::y(ball) + (crate::speed_y(ball) >> 6));
    const s16 z = (s16)(crate::z(ball) + (crate::speed_z(ball) >> 6));
    if (x > edge(LEAST_X) && z > edge(LEAST_Z) && x < edge(MOST_X) && z < edge(MOST_Z)) return;
    const u32 glow = call_game(c, ROUTINE_NEW_SPARK);
    c->r[6] = (u32)(s32)y;
    c->r[7] = (u32)(s32)z;
    mem_write32(c->r[29] - STACK_FOR_CALL + FIFTH_ARGUMENT, GLOW);
    call_game(c, ROUTINE_SHOW_EDGE_GLOW, glow, (u32)(s32)x);
    stop_at_edge(ball, crate::x, crate::speed_x, x);
    stop_at_edge(ball, crate::z, crate::speed_z, z);
}

void fall_or_lie(CPU* c, u32 ball) {
    constexpr s32 HARD = 4096;                       // it comes down faster than that
    const s32 speed = crate::speed_y(ball);
    if (speed > HARD) {
        const s32 comes_to = crate::y(ball) + (speed >> 6);
        if ((s32)call_game(c, ROUTINE_GROUND_HEIGHT, place_of(ball)) < comes_to) bounce(c, ball);
    } else if (speed == 0 && setup::map(MATCH_SETUP) == MAP_WITH_SPECIAL_CRATES) {
        if (!(crate::state(ball) & crate::LOOSE)) light(ball);
    }
}

// ---------------------------------------------------------------- the goals
// A goal counts when it comes in, not for as long as it lies there; but once more as it bursts
void look_for_goals(CPU* c, u32 ball) {
    constexpr u32 ROOM = 8;                          // for two; the others have a place of their own (zone_here_place)
    if (crate::state(ball) & crate::CARRIED) return;
    const StackRoom room(c, ROOM);
    const u32 zones = room.address();
    for (u32 left = call_game(c, ROUTINE_ZONES_AT, place_of(ball), zones); left; left--) {
        const u32 goal = mem_read32(zone_here_place(zones, (left - 1) * 4));
        if (sensor::mode(goal) != sensor::GOAL || !special_crate::team(ball)) continue;
        const bool is_new = goal != special_crate::last_goal(ball);
        if (is_new || (s32)special_crate::steps_left(ball) <= 0) call_game(c, ROUTINE_BALL_IN_GOAL, goal, ball);
        special_crate::last_goal.set(ball, goal);
    }
}

// ---------------------------------------------------------------- its fuse
void burst(CPU* c, u32 ball) {
    constexpr u32 BANG = 20, LOUDNESS = 4096;
    constexpr u32 MARK = 2560, CRATER = 1280, DEPTH = 2000;
    constexpr u32 REACH = 2560;
    constexpr u32 REACHED = 1u << KIND_UNIT | 1u << KIND_CRATE | 1u << KIND_TOY | 1u << KIND_VEHICLE | 1u << KIND_SCENERY;
    const u32 place = place_of(ball);
    c->r[6] = LOUDNESS;
    call_game(c, ROUTINE_START_SOUND, BANG, place);
    const u32 mark = call_game(c, ROUTINE_NEW_SPARK);
    c->r[6] = MARK;
    c->r[7] = 0;
    call_game(c, ROUTINE_BLAST_MARK, mark, place);
    c->r[6] = DEPTH;
    c->r[7] = 0;
    call_game(c, ROUTINE_MAKE_CRATER, place, CRATER);
    set_ball_body(ball, REACH);      // it hits all that is within reach
    const StackRoom room(c, TOUCHES_MOST * 4);
    const u32 touched = room.address();
    c->r[6] = touched;
    const u32 count = call_game(c, ROUTINE_FIND_TOUCHED, REACHED, ball + crate::BODY);
    for (u32 i = 0; i < count; i++) call_own(c, mem_read32(touched + i * 4), own_routine::HIT, ball);
}

// The end of the fuse, lower and lower as it burns down
Vector end_of_fuse(u32 ball) {
    constexpr u32 FUSE = 1;                          // that part of its model
    const u32 its_mesh = model::mesh(figure::model(thing::skeleton(ball)));
    Vector end = shots::get(mesh_part::middle, mesh::parts(its_mesh) + FUSE * mesh_part::SIZE);
    end.y = (s16)(end.y - special_crate::steps_left(ball) * 4);
    return shots::turned(crate::turn, ball, end, shots::vector_at(place_of(ball)));
}

// The fuse sparks in the colour of the team it counts for, else in yellow
void show_fuse(CPU* c, u32 ball) {
    constexpr u32 LOOK = 3, SIZE = 160;
    constexpr u32 COLOUR = 0xFFFFFF;                 // a colour without its fourth byte
    constexpr u32 YELLOW = 0x205070, FADES = 0x101;
    const u32 TEAM_COLOURS = ra(0x800BCAA8u);        // a word for each colour
    if (!is_lit(ball)) return;
    const StackRoom room(c, position::SIZE);
    const u32 at = room.address();
    shots::write_vector(at, end_of_fuse(ball));
    position::half_6.set(at, 0);                     // no one reads it; the game copied along what lay there
    const u32 its_team = special_crate::team(ball);
    if (its_team && setup::has(MATCH_SETUP, battle_trait::BALL)) {
        const u32 colour = mem_read32(TEAM_COLOURS + team::colour(its_team) * 4) & COLOUR;
        const u32 effect = call_game(c, ROUTINE_NEW_EFFECT);
        const u32 spark = shots::call_game(c, ROUTINE_SHOW_CLOUD, {effect, at, 0, LOOK, SIZE, 3, colour, 0});
        if (!spark) return;
        seen_effect::blend.set(spark, seen_effect::HALF_OF_EACH);
        cloud_effect::lifetime.set(spark, 12);
    } else {
        const u32 effect = call_game(c, ROUTINE_NEW_EFFECT);
        const u32 spark = shots::call_game(c, ROUTINE_SHOW_CLOUD, {effect, at, 0, LOOK, SIZE, 4, YELLOW, FADES});
        if (!spark) return;
        cloud_effect::lifetime.set(spark, 6);
        seen_effect::speed.set(spark, 1, (s16)(seen_effect::speed(spark, 1) / 4));
    }
}

void burn(CPU* c, u32 ball) {
    if (is_lit(ball)) {
        special_crate::steps_left.set(ball, special_crate::steps_left(ball) - 1);
    } else if (!call_game(c, ROUTINE_FIRST_UNIT)) {  // no one is left to light it
        special_crate::steps_left.set(ball, 1);
        light(ball);
    }
}

}  // namespace

// ---------------------------------------------------------------- the list of them
// GAME 800EA678 (a place of the list) -> it, made ready before any battle
void special_crate_record(CPU* c) {
    const u32 ball = c->r[4];
    call_game(c, ROUTINE_BEGIN_RECORD, ball);
    thing::routines.set(ball, CRATE_ROUTINES);
    c->r[2] = ball;
}

// GAME 800EA830 (): as a battle begins
void special_crates_begin(CPU* c) {
    const bool scripted = setup::map(MATCH_SETUP) == MAP_WITH_SPECIAL_CRATES;
    mem_write16(BALL_PLACES, scripted ? 2 : setup::has(MATCH_SETUP, battle_trait::BALL) ? 1 : 0);
    call_game(c, ROUTINE_LAY_OUT_LIST, BALL_LIST, mem_read16(BALL_PLACES));
}

// GAME 800EA898 ()
void special_crates_wait(CPU*) {
    constexpr u32 FIVE_SECONDS = 125;
    mem_write32(WAIT, FIVE_SECONDS);
}

// GAME 800EA8A8 () -> the first in the battle, 0 none
void special_crate_first(CPU* c) { c->r[2] = first_ball(); }

// GAME 800EB270 () -> how many steps that one has left, 0 when there is none
void special_crate_time(CPU* c) {
    const u32 ball = first_ball();
    c->r[2] = ball ? special_crate::steps_left(ball) : 0;
}

// GAME 800EB2AC (it) -> the team it counts for, 0 none
void special_crate_team(CPU* c) {
    const u32 ball = c->r[4];
    c->r[2] = special_crate::team(ball);
}

// GAME 800EA940 () -> a free place of the list, taken
void special_crate_take(CPU* c) {
    const u32 place = call_game(c, ROUTINE_TAKE_PLACE, BALL_LIST);
    mem_write32(LAST_TAKEN, place);
    c->r[2] = ball_at(place);
}

// GAME 800EA980 (it): its place is free again
void special_crate_free(CPU* c) {
    const u32 ball = c->r[4];
    call_game(c, ROUTINE_FREE_PLACE, BALL_LIST, (u32)(s32)crate::place(ball));
}

// ---------------------------------------------------------------- one of them
// GAME 800EA6AC (its place, 1: it is one of the list) -> it, high over the middle of the map under its parachute
void special_crate_begin(CPU* c) {
    constexpr s16 HIGH_UP = -4000, COMES_DOWN_AT = 1920;
    constexpr u32 BURNS_FOR = 75;                    // steps
    constexpr u32 RADIUS = 192, MODELS = 1, BALL_MODEL = 6;
    const u32 ball = c->r[4], in_list = c->r[5];
    call_game(c, ROUTINE_BEGIN_CRATE, ball, in_list);
    thing::routines.set(ball, CRATE_ROUTINES);
    crate::x.set(ball, 0);
    crate::y.set(ball, HIGH_UP);
    crate::z.set(ball, 0);
    crate::speed_y.set(ball, COMES_DOWN_AT);
    special_crate::steps_left.set(ball, BURNS_FOR);
    call_game(c, ROUTINE_MOVE_BODY, ball + crate::BODY, place_of(ball));
    set_ball_body(ball, RADIUS);
    special_crate::team.set(ball, 0);
    special_crate::last_goal.set(ball, 0);
    land_at_its_place(ball);
    crate::flags.set(ball, crate::flags(ball) | crate::PARACHUTE | crate::BALL);
    const u32 its_figure = call_game(c, ROUTINE_NEW_DRAWN);
    figure::model.set(its_figure, 0);
    figure::bones.set(its_figure, 0);
    c->r[6] = BALL_MODEL;
    call_game(c, ROUTINE_MAKE_DRAWN, its_figure, MODELS);
    thing::skeleton.set(ball, its_figure);
    if (in_list) crate::place.set(ball, (s16)mem_read32(LAST_TAKEN));
    c->r[2] = ball;
}

// GAME 800EA7A0 (it, 1: its place too)
void special_crate_end(CPU* c) {
    const u32 ball = c->r[4];
    const bool place_too = c->r[5] & 1;
    thing::routines.set(ball, CRATE_ROUTINES);
    if (const u32 its_figure = thing::skeleton(ball)) {
        figure::model.set(its_figure, 0);
        if (const u32 bones = figure::bones(its_figure)) {
            call_game(c, ROUTINE_FREE_FIGURE, bones);
            figure::bones.set(its_figure, 0);
        }
        call_game(c, ROUTINE_FREE_DRAWN, its_figure);
    }
    thing::skeleton.set(ball, 0);
    call_game(c, ROUTINE_END_CRATE, ball, 0);
    if (place_too) call_game(c, ROUTINE_FREE_PLACE, BALL_LIST, (u32)(s32)crate::place(ball));
}

// GAME 800EA9A8 (-> a place, how many steps its fuse burns): a level's script puts one there
void special_crate_put(CPU* c) {
    constexpr u32 COMES = 19, LOUDNESS = 4096, UNTIL_NEXT = 10;
    const u32 at = c->r[4], burns_for = c->r[5];
    if (game_list::places(BALL_LIST) == game_list::used(BALL_LIST) || mem_read32(WAIT)) return;
    const u32 new_place = call_game(c, ra(0x800EA940u));
    const u32 ball = call_game(c, ra(0x800EA6ACu), new_place, 1);
    if (!ball) return;
    const u32 place = place_of(ball);
    special_crate::steps_left.set(ball, burns_for);
    shots::copy_place(place, at);
    call_game(c, ROUTINE_MOVE_BODY, ball + crate::BODY, place);
    land_at_its_place(ball);
    clear_vector(ball + crate::SPEED);
    crate::flags.set(ball, crate::flags(ball) & ~crate::PARACHUTE);
    crate::state.set(ball, crate::state(ball) | crate::LOOSE);
    mem_write32(WAIT, UNTIL_NEXT);
    c->r[6] = LOUDNESS;
    call_game(c, ROUTINE_START_SOUND, COMES, place);
}

// GAME 800EB2B8 (it, the angle, how fast, how fast upwards): it is thrown as any crate
void special_crate_throw(CPU* c) {
    const u32 ball = c->r[4];
    const u16 angle = (u16)c->r[5], speed = (u16)c->r[6];
    const s16 upwards = (s16)c->r[7];
    c->r[6] = speed;
    c->r[7] = (u32)(s32)upwards;
    call_game(c, ROUTINE_THROW, ball, angle);
}

// GAME 800EB2E4 (it, who carries it or 0): from now on it counts for that one's team, or for the team of a vehicle's gunner
void special_crate_set_holder(CPU* c) {
    const u32 ball = c->r[4], holder = c->r[5];
    call_game(c, ROUTINE_SET_HOLDER, ball, holder);
    if (!holder) return;
    const ThingKind kind = kind_of(c, holder);
    const u32 who = kind == KIND_UNIT ? holder : kind == KIND_VEHICLE ? vehicle::driver(holder) : 0;
    const u32 its_team = who ? unit::team(who) : 0;
    if (its_team) special_crate::team.set(ball, its_team);
}

// GAME 800EAEA8 (it) -> 0: it has burst
void special_crate_step(CPU* c) {
    const u32 ball = c->r[4];
    fall_or_lie(c, ball);
    stay_on_map(c, ball);
    call_game(c, ROUTINE_MOVE_CRATE, ball);
    burn(c, ball);
    look_for_goals(c, ball);
    const bool goes_on = (s32)special_crate::steps_left(ball) > 0;
    if (goes_on) show_fuse(c, ball);
    else burst(c, ball);
    c->r[2] = goes_on;
}

// GAME 800EB754 (it): the mind of every unit takes notice of it
void special_crate_tell_minds(CPU* c) {
    const u32 ball = c->r[4];
    const u32 first = call_game(c, ROUTINE_FIRST_UNIT);
    u32 one = first;
    while (one) {
        call_game(c, ROUTINE_MIND_SEES, one + unit::MIND, ball);
        one = call_game(c, ROUTINE_NEXT_UNIT, one);
        if (one == first) break;
    }
}
