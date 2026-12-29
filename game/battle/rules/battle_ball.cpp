// battle_ball.cpp - the rewrite's battle family: the ball of a Bomb Ball battle. It comes down from the sky, whoever
// brings it into another team's goal gets points, and some seconds after its fuse has burnt down the next one comes. In the
// game's memory it is one of the special crates; one of the missions has such crates too, from its script.
#include "rules.h"
#include "game/battle/maths/random_numbers.h"
#include "game/battle/teams/teams.h"
#include "game/battle/buddies/units.h"

namespace {

const u32 ROUTINE_TAKE_PLACE = ra(0x800EA940u);      // () -> the record of a special crate that was free
const u32 ROUTINE_BEGIN_BALL = ra(0x800EA6ACu);      // (that record, 1: it is one of the list) -> it, high over the middle
const u32 ROUTINE_STEP_BALL = ra(0x800EAEA8u);       // (it) -> 0: it is over
const u32 ROUTINE_TELL_MINDS = ra(0x800EB754u);      // (it): the mind of every unit takes notice of it
const u32 ROUTINE_GROUND_HEIGHT = ra(0x800AB6B0u);   // (-> a place)
const u32 ROUTINE_EFFECT_AT = ra(0x80084868u);       // (which, -> a place, -> a box or 0)
const u32 ROUTINE_ADD_POINTS = ra(0x80078B84u);      // (a team, points, 1: a rule of the level gives them)

const u32 BALLS = ra(0x80119590u);                   // the special crates
const u32 BALL_LIST = ra(0x80119574u);               // those in the battle
const u32 BALL_PLACES = ra(0x8011958Cu);             // u16: how many the battle may have, 0 where there are none
const u32 WAIT = ra(0x8011A374u);                    // s32, above 0: steps until the next ball; below: steps since teams were filled
constexpr s32 FIVE_SECONDS = 125;
constexpr u32 MAP_WITH_SPECIAL_CRATES = 4;           // the mission's: its script brings them, no step does
constexpr u32 TEAM_FOR_BALL = 3;                     // with fewer Buddies a team gets new ones

u32 ball_at(u32 place) { return BALLS + place * special_crate::SIZE; }
s32 wait() { return (s32)mem_read32(WAIT); }
void set_wait(s32 steps) { mem_write32(WAIT, (u32)steps); }
bool scripted() { return setup::map(MATCH_SETUP) == MAP_WITH_SPECIAL_CRATES; }

// A step for each of them. -> the last one, 0: it is over or there was none
u32 step_balls(CPU* c) {
    u32 ball = 0;
    u32 place = game_list::first(BALL_LIST);
    while (place != game_list::END) {
        ball = ball_at(place);
        place = game_list::next(BALL_LIST, place);   // before it leaves the list
        if (call_game(c, ROUTINE_STEP_BALL, ball)) continue;
        call_own(c, ball, own_routine::END, FREE_ITS_PLACE);
        if (!scripted()) set_wait(FIVE_SECONDS);
        ball = 0;
    }
    return ball;
}

// Somewhere round the middle of the map, two squares over the ground
void place_ball(CPU* c, u32 ball) {
    constexpr u32 NEAREST = 1024;                    // * 3 / 8: from 384 to 1919 away
    constexpr s16 HEIGHT = 1024;
    const u32 place = ball + crate::POSITION;
    const Flat direction = direction_at(maths::random_number());
    const s32 distance = (s32)(((maths::random_number() & ANGLE_MASK) + NEAREST) * 3 / 8);
    crate::x.set(ball, (s16)(crate::x(ball) + (product(direction.x, distance) >> 12)));
    crate::z.set(ball, (s16)(crate::z(ball) + (product(direction.z, distance) >> 12)));
    crate::y.set(ball, (s16)(call_game(c, ROUTINE_GROUND_HEIGHT, place) - HEIGHT));
}

u32 new_ball(CPU* c) {
    constexpr u32 RED_CRATE_OPENS = 13, BLUE_CRATE_OPENS = 14;   // two of the ready-made effects
    const u32 ball = call_game(c, ROUTINE_BEGIN_BALL, call_game(c, ROUTINE_TAKE_PLACE), 1);
    place_ball(c, ball);
    for (const u32 effect : {RED_CRATE_OPENS, BLUE_CRATE_OPENS}) {
        call_game(c, ROUTINE_EFFECT_AT, effect, ball + crate::POSITION);
    }
    crate::flags.set(ball, crate::flags(ball) & ~crate::PARACHUTE);
    crate::state.set(ball, crate::state(ball) | crate::LOOSE);
    return ball;
}

// Every team gets back the Buddies it lost; only one that lost them all needs one to be steered and seen
void fill_teams(CPU* c) {
    for (u32 i = 0; (s32)i < (s32)mem_read32(PLAYING_TEAMS); i++) {
        const u32 a_team = team_at(i);
        const bool beaten = !team::alive(a_team);
        fill_team(c, a_team, TEAM_FOR_BALL, beaten && i < setup::players(MATCH_SETUP), beaten);
    }
}

}  // namespace

namespace rules {

// With a ball in play the teams are filled every five seconds
void step_ball(CPU* c) {
    if (!setup::has(MATCH_SETUP, battle_trait::BALL) && !scripted()) return;
    if (!mem_read16(BALL_PLACES)) return;
    u32 ball = step_balls(c);
    if (scripted()) {
        if (wait()) set_wait(wait() - 1);
        return;
    }
    if (wait() > 0 || (wait() < 0 && wait() >= -FIVE_SECONDS)) {
        set_wait(wait() - 1);
        return;
    }
    if (wait() == 0) ball = new_ball(c);
    set_wait(-1);
    fill_teams(c);
    if (ball) call_game(c, ROUTINE_TELL_MINDS, ball);
}

// It counts for the team that brought it, when the goal is not its own
void ball_in_goal(CPU* c, u32 goal, u32 ball) {
    constexpr u32 POINTS = 1, POINTS_AS_IT_BURSTS = 5;
    const u32 a_team = special_crate::team(ball);
    if (!a_team || team::number(a_team) == (u32)sensor::owner(goal)) return;
    // the game looks at the fuse of the first ball in the list, whichever came in
    const u32 first = game_list::first(BALL_LIST);
    const bool burning = first != game_list::END && (s32)special_crate::steps_left(ball_at(first)) > 0;
    call_game(c, ROUTINE_ADD_POINTS, a_team, burning ? POINTS : POINTS_AS_IT_BURSTS, 1);
}

}  // namespace rules

// ---------------------------------------------------------------- still called by their addresses (recomp/battle_steps.inc)
void battle_ball_step(CPU* c) { rules::step_ball(c); }                                        // GAME 800EAA9C
void battle_ball_in_goal(CPU* c) { rules::ball_in_goal(c, c->r[4], c->r[5]); }                // GAME 800ECD10
