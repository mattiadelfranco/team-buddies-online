// ai_plane.cpp - the goals with which a mind fights from a plane or a saucer (sort 47, ai.h), by the number of the order.
//
// One order, FIGHT_FROM_THE_AIR, only makes smaller ones by the plane it sits in: get away from the enemy, turn to it, dive at
// it. The others carry those out, with the ways to fly of ai_fly.cpp; the plane with bombs drops them as it passes over.
#include "ai.h"
#include "game/battle/map/map_size_routines.h"
#include "game/battle/maths/calculations.h"
#include <initializer_list>

namespace ai {
namespace {

namespace routine {
// the game's routines these call: what each takes, and what it answers
constexpr u32 DROP_BLACK_CRATE = ra(0x800EA9A8u);   // place, steps until it goes: only when the last was a while ago
}

constexpr u32 LOWEST_TO_SHOOT = ra(0x800C0514u);    // s16, a height, up is negative: a plane does not shoot from lower down
constexpr u32 BATTLE_CLOCK = ra(0x800C048Cu);       // in steps
constexpr u32 WAIT_FOR_CRATE = ra(0x8011A374u);     // s32: steps until the next black crate can fall

enum PlaneOrder : u32 {
    GET_AWAY = 520, TURN_TO_ENEMY = 521, STRAFE = 522, LET_SHOTS_FALL = 523, FIGHT_FROM_THE_AIR = 536, BOMB = 646,
    TURN_ON_THE_SPOT = 659, COME_NEARER = 660, BOMB_ROUTE = 668, BOMB_ROUTE_AGAIN = 672, TO_THE_MIDDLE = 673
};

u32 its_plane(const Job& job) { return unit::vehicle(job.buddy); }
u32 its_type(const Job& job) { return vehicle_type::number(vehicle::type(its_plane(job))); }
bool has_bombs(const Job& job) { return its_type(job) == vehicle_type::BOMBER; }
void hold_down(const Job& job) { unit::pad_z.set(job.buddy, FULL); }

// ------------------------------------------------------------------ what it makes of the order to fight
bool enemy_is_the_boss(const Job& job) {
    return kind_of(job.c, job.enemy) == KIND_UNIT && unit_type::number(unit::type(job.enemy)) == unit_type::BOSS;
}

// The numbers of the flying vehicles that fight in a way of their own, and a saucer's orders: it drives rather than flies
enum Flying : u32 { SAUCER = 7, SAUCER_TOO = 25, HELICOPTER_A = 76, HELICOPTER_B = 77, HELICOPTER_C = 78 };
enum SaucerOrder : u32 { ATTACK = 194, DRIVE_TO_ENEMY = 220, TURN_ROUND_TO_ENEMY = 433 };
constexpr u32 FIRST_WHOSE_SHOTS_FALL = 9, SECOND_WHOSE_SHOTS_FALL = 10, THIRD_WHOSE_SHOTS_FALL = 75;

// The last is carried out first
std::initializer_list<u32> orders_to_fight(const Job& job) {
    static const std::initializer_list<u32> OF_SAUCER = {ATTACK, TURN_ROUND_TO_ENEMY, DRIVE_TO_ENEMY};
    static const std::initializer_list<u32> WITH_SHOTS_THAT_FALL = {LET_SHOTS_FALL, TURN_TO_ENEMY, GET_AWAY};
    static const std::initializer_list<u32> AT_THE_BOSS = {BOMB_ROUTE, BOMB_ROUTE_AGAIN}, WITH_BOMBS = {BOMB, TURN_TO_ENEMY, GET_AWAY};
    static const std::initializer_list<u32> OF_HELICOPTER = {TURN_ON_THE_SPOT, COME_NEARER}, OTHERS = {STRAFE, TURN_TO_ENEMY, GET_AWAY};
    switch (its_type(job)) {
    case SAUCER: case SAUCER_TOO: return OF_SAUCER;
    case FIRST_WHOSE_SHOTS_FALL: case SECOND_WHOSE_SHOTS_FALL: case THIRD_WHOSE_SHOTS_FALL: return WITH_SHOTS_THAT_FALL;
    case vehicle_type::BOMBER: return enemy_is_the_boss(job) ? AT_THE_BOSS : WITH_BOMBS;
    case HELICOPTER_A: case HELICOPTER_B: case HELICOPTER_C: return OF_HELICOPTER;
    default: return OTHERS;
    }
}

// ------------------------------------------------------------------ where to
// GAME 800E1734: a place on the map so far from another, along x or z. There always is one: it is less than half a map away
void write_place_away_from(const Job& job, u32 to, u32 from) {
    const s32 FAR = 25 * 512, distance = has_bombs(job) ? FAR / 2 : FAR;
    const Flat ways[] = {{distance, 0}, {0, distance}, {-distance, 0}, {0, -distance}};
    const StackRoom room(job.c, position::SIZE);
    const u32 place = room.address();
    for (const Flat& way : ways) {
        copy_place(place, from);
        position::x.set(place, (s16)(position::x(from) + way.x));
        position::z.set(place, (s16)(position::z(from) + way.z));
        if (on_the_map(job.c, place)) return copy_place(to, place);
    }
}

// Near the end of the round its enemy makes; false when that makes none
bool write_place_of_round(const Job& job, u32 to) {
    return place_of_point(unit::route(job.enemy), LAST_BUT_ONE, to);
}

struct FlyAPlane final : Goal {
    using Goal::Goal;
    void begin(CPU* c, u32 made, u32 order, u32 of_mind) const override;
    bool is_possible(const Job& job) const override;
    bool is_done(const Job& job) const override;
    bool begin_to_act(const Job& job) const override;
    bool act(const Job& job) const override;
    bool is_stuck(const Job& job) const override { return DRIVE.is_stuck(job); }
    bool get_free(const Job&) const override { return true; }
};

// GAME 800E1E78, what each does before its first bit. False: it can't be done
bool FlyAPlane::begin_to_act(const Job& job) const {
    if (!job.enemy) return false;
    if (job.order() == FIGHT_FROM_THE_AIR) {
        for (const u32 order : orders_to_fight(job)) goal_make(job.c, job.of_goal, order);
        return true;                                // still to be started: that is when the last of them is over
    }
    const StackRoom places(job.c, 2 * position::SIZE);
    const u32 place = places.address(), away = place + position::SIZE;
    clear_place(place);
    switch (job.order()) {
    case GET_AWAY:
        write_place_away_from(job, place, place_of(job.enemy));
        path_add(job.of_mind, place);
        break;
    case BOMB_ROUTE:
        if (!write_place_of_round(job, place)) return false;
        path_add(job.of_mind, place);
        break;
    case BOMB_ROUTE_AGAIN: {
        const u32 TOO_NEAR = 6400 * 6400;
        if (!write_place_of_round(job, place)) return false;
        if (within(TOO_NEAR, place, place_of(job.buddy))) {
            write_place_away_from(job, away, place);
            path_add(job.of_mind, away);
        } else {
            path_clear(job.of_mind);
        }
        break;
    }
    case TO_THE_MIDDLE: path_add(job.of_mind, place); break;
    default: break;
    }
    goal_started(job.of_goal);
    return true;
}

// ------------------------------------------------------------------ whether it would hit
struct WayDown { Flat way; s32 down; };             // from the plane to a place; down is above 0 when that is below
WayDown way_down_to(const Job& job, u32 place) {
    const u32 from = place_of(its_plane(job));
    const s32 down = (s16)map_sub16((u32)position::y(place), (u32)position::y(from));
    return {way_between(flat_at(from), flat_at(place)), down};
}

// GAME 800E196C: the line its gun points down along comes to the ground beyond the enemy, or little before it
bool gun_reaches(const Job& job, u32 what) {
    const u32 A_LITTLE = 512 * 512;
    const WayDown to = way_down_to(job, place_of(what));
    if (to.down < 0) return false;
    const s32 angle = vehicle_type::pitch(vehicle::type(its_plane(job)));
    const s32 sine = maths::sine(angle), cosine = maths::cosine(angle);
    if (!sine) return false;                        // the game would stop here: no plane has its gun level
    const s32 ahead = to.down * cosine / sine;
    return (u32)dot(to.way, to.way) < (u32)product(ahead, ahead) + A_LITTLE;
}

// GAME 800E1A64: what it lets go now goes on as fast as the plane while it falls, and comes down there or beyond
bool would_fall_on(const Job& job, u32 what) {
    const u32 NEAR = 1280 * 1280;
    const WayDown to = way_down_to(job, place_of(what));
    if (to.down < 0) return false;
    const s32 pace = pace_of(its_plane(job));
    const s32 flown_squared = product(to.down, 4 * product(pace, pace)) / 10;
    return (u32)dot(to.way, to.way) < (u32)flown_squared + NEAR;
}

// GAME 800E1B48
bool is_over(const Job& job, u32 place) {
    const u32 NEAR = 1280 * 1280 + 32 * 32;
    const WayDown to = way_down_to(job, place);
    return to.down >= 0 && (u32)dot(to.way, to.way) < NEAR;
}

// ------------------------------------------------------------------ it drops a crate
void drop_at(const Job& job, u32 place, s16 height, u32 steps) {
    position::y.set(place, height);
    call_game(job.c, routine::DROP_BLACK_CRATE, place, steps);
}

// GAME 800E1BF8: from where its gun is, over a place. For the boss one more, two points before the last of its round
void drop_over(const Job& job, u32 target) {
    const u32 OVER_THE_BOSS = 150, ON_ITS_ROUND = 125, OVER_OTHERS = 100, FROM_THE_END = 3;
    const u32 its_gun = vehicle::weapon_manned(its_plane(job));
    const s16 height = (s16)(position::y(its_gun + weapon::PLACE) + 256);
    const StackRoom places(job.c, 2 * position::SIZE);
    const u32 place = places.address(), on_round = place + position::SIZE;
    clear_place(place);
    clear_place(on_round);
    position::x.set(place, position::x(target));
    position::z.set(place, position::z(target));
    if (!enemy_is_the_boss(job)) return drop_at(job, place, height, OVER_OTHERS);
    const u32 its_round = unit::route(job.enemy);
    place_of_point(its_round, (u16)(route::count(its_round) - FROM_THE_END), on_round);
    drop_at(job, on_round, height, ON_ITS_ROUND);
    mem_write32(WAIT_FOR_CRATE, 0);
    drop_at(job, place, height, OVER_THE_BOSS);
}

void drop_when_over(const Job& job, u32 place) {
    if (is_over(job, place)) drop_over(job, place);
}

// ------------------------------------------------------------------ what each does, a bit at a time
void fly_to_enemy(const Job& job) { fly_to(job, place_of(job.enemy)); }

// Nose down, all the time while it shoots and otherwise in every other step
void strafe(const Job& job) {
    fly_to_enemy(job);
    const bool high_enough = thing::y(its_plane(job)) < (s16)mem_read16(LOWEST_TO_SHOOT);
    if (high_enough && gun_reaches(job, job.enemy)) {
        press(job.buddy, unit::FIRE_BUTTON);
        hold_down(job);
    } else if (mem_read32(BATTLE_CLOCK) & 1) {
        hold_down(job);
    }
}

// GAME 800E15E4: a helicopter hangs in the air, and shoots once it points at the enemy
void turn_and_shoot(const Job& job) {
    const WayDown to = way_down_to(job, place_of(job.enemy));
    const u32 angle = maths::angle_of(to.way.x, to.way.z);
    const u32 distance = maths::square_root(dot(to.way, to.way));
    const u32 pitch = maths::angle_of(to.down, distance);
    if (!turn_to_angle(job.buddy, its_plane(job), (s16)angle, (s16)pitch)) return;
    if (!unit::pad_z(job.buddy)) press(job.buddy, unit::CLIMB_BUTTON);
    press(job.buddy, unit::FIRE_BUTTON);
}

// GAME 800E221C
void do_a_bit(const Job& job) {
    switch (job.order()) {
    case GET_AWAY:
        fly_to(job, path_next(job.of_mind));
        if (has_bombs(job)) drop_when_over(job, place_of(job.enemy));
        return;
    case TURN_TO_ENEMY:
        fly_to_enemy(job);
        if (has_bombs(job)) drop_when_over(job, place_of(job.enemy));
        return;
    case STRAFE: return strafe(job);
    case LET_SHOTS_FALL:
        fly_to_enemy(job);
        if (would_fall_on(job, job.enemy)) press(job.buddy, unit::FIRE_BUTTON);
        return;
    case BOMB:
        fly_to_enemy(job);
        return drop_when_over(job, place_of(job.enemy));
    case BOMB_ROUTE: case BOMB_ROUTE_AGAIN:
        fly_to(job, path_next(job.of_mind));
        return drop_when_over(job, path_next(job.of_mind));
    case TO_THE_MIDDLE: return fly_to(job, path_next(job.of_mind));
    case COME_NEARER: return fly_to_enemy(job);
    case TURN_ON_THE_SPOT: return turn_and_shoot(job);
    default: return;
    }
}

bool FlyAPlane::act(const Job& job) const { return always_done(job, do_a_bit); }

// ------------------------------------------------------------------ and when it is over
// GAME 800E18C8 and 800E1844
bool flies_straight_at(const Job& job, u32 what) {
    const s32 ALMOST = 3700;                        // of WHOLE
    const s32 up = (s16)map_sub16((u32)thing::y(what), (u32)thing::y(job.buddy));
    const Flat way = way_between(flat_at(place_of(job.buddy)), flat_at(place_of(what)));
    return shares_of(its_plane(job), way, up).ahead > ALMOST;
}

bool has_passed(const Job& job, u32 what) {
    return share_ahead(its_plane(job), way_between(flat_at(place_of(its_plane(job))), flat_at(place_of(what)))) < 0;
}

bool has_passed_or_is_near(const Job& job) {
    const u32 NEAR = 768 * 768;
    return within(NEAR, place_of(job.enemy), place_of(job.buddy)) || has_passed(job, job.enemy);
}

bool has_come_to_step(const Job& job, u32 near) { return within(near, path_next(job.of_mind), place_of(job.buddy)); }

// GAME 800E27A0
bool FlyAPlane::is_done(const Job& job) const {
    const u32 WHOLE_REACH = 0;
    const s32 HARDLY_LEANS = 200;
    switch (job.order()) {
    case GET_AWAY: return has_come_to_step(job, 1280 * 1280);
    case TURN_TO_ENEMY: return flies_straight_at(job, job.enemy) && vehicle::lean_aside(its_plane(job)) < HARDLY_LEANS;
    case STRAFE: case LET_SHOTS_FALL: case BOMB: return has_passed_or_is_near(job);
    case BOMB_ROUTE: case TURN_ON_THE_SPOT: return !job.enemy;
    case BOMB_ROUTE_AGAIN: {
        const u32 NEAR = 10 * 256 * 256;
        const bool has_path = mind::path_top(job.of_mind) != -1;
        return !has_path || !job.enemy || has_come_to_step(job, NEAR);
    }
    case COME_NEARER: return can_hit(job.c, job.of_mind, WHOLE_REACH);
    case FIGHT_FROM_THE_AIR: case TO_THE_MIDDLE: return false;
    default: return true;
    }
}

// GAME 800E26D4
bool FlyAPlane::is_possible(const Job& job) const {
    if (!its_plane(job)) return false;
    switch (job.order()) {
    case GET_AWAY: case TURN_TO_ENEMY: case STRAFE: case LET_SHOTS_FALL: case BOMB: case TURN_ON_THE_SPOT: case COME_NEARER:
    case BOMB_ROUTE: case BOMB_ROUTE_AGAIN: return job.enemy != 0;
    default: return true;
    }
}

// How many thoughts each may take
s16 time_for(u32 order) {
    switch (order) {
    case GET_AWAY: case BOMB_ROUTE_AGAIN: case STRAFE: case LET_SHOTS_FALL: case BOMB: return 500;
    case TURN_TO_ENEMY: case BOMB_ROUTE: return 400;
    case TURN_ON_THE_SPOT: case COME_NEARER: return 200;
    case TO_THE_MIDDLE: return 3000;
    default: return 4;
    }
}

// GAME 800E1D18
void FlyAPlane::begin(CPU*, u32 made, u32 order, u32 of_mind) const { goal_begin_with_time(made, order, of_mind, time_for); }

} // namespace

const Goal& FLY_A_PLANE = FlyAPlane{ra(0x800C613Cu), Layout::BEHIND_TWO_POINTERS};

} // namespace ai

// ------------------------------------------------------------------ still called by their addresses (recomp/ai.inc)
// Such a goal is behind two pointers (Layout in ai_goal_make.cpp), as those of ai_vehicle.cpp.
using namespace ai;

void ai_plane_begin(CPU* c) { FLY_A_PLANE.begin(c, goal_behind(c->r[4]), c->r[5], c->r[6]); }      // GAME 800E1D18
u32 ai_plane_begin_to_act(CPU* c) { return FLY_A_PLANE.begin_to_act({c, goal_behind(c->r[4])}); }  // GAME 800E1E78
u32 ai_plane_act(CPU* c) { return FLY_A_PLANE.act({c, goal_behind(c->r[4])}); }                    // GAME 800E221C
u32 ai_plane_is_done(CPU* c) { return FLY_A_PLANE.is_done({c, goal_behind(c->r[4])}); }            // GAME 800E27A0
u32 ai_plane_is_possible(CPU* c) { return FLY_A_PLANE.is_possible({c, goal_behind(c->r[4])}); }    // GAME 800E26D4
