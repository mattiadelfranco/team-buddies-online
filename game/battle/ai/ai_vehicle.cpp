// ai_vehicle.cpp - the goals of a Buddy with a vehicle (ai.h): it gets in, drives or flies somewhere and gets out again
// (sorts 43, 44, 48, 52, 54, 109-117, 157, 206-209 and 222-224), turns the vehicle round where it is (234), and flies
// (55, 181, 182, 210 and 225).
//
// Those that go somewhere look for the way when they begin, which makes the goals for its legs (ai_vehicle_way.cpp). A leg
// is a goal of sort 206 to 209 or 115, made with the place it is to go to, and that is what does the driving.
#include "ai.h"

namespace ai {
namespace {

namespace routine {
// the game's routines these call: what each takes, and what it answers
constexpr u32 NEXT_POINT = ra(0x8005DF68u);         // unit, where to write it: the next point of the round it makes
constexpr u32 NEAREST_ZONE = ra(0x800E4DC8u);       // where to write its middle, place: a drop zone with a crate, 0 none
constexpr u32 NEAREST_VEHICLE = ra(0x800F27D0u);    // place, a vehicle that does not count
constexpr u32 SEAT_OF = ra(0x800F3170u);            // vehicle, unit: the seat it is in, -1 none
constexpr u32 MIDDLE_OF_SIDE = ra(0x800FAC88u);     // vehicle, which side, where to write it
}

constexpr u32 BATTLE_TIME = ra(0x800C0490u);        // how long the battle has lasted, in thousandths of a second

// The tables of the routines of the goals that are made with a place

// The sorts of goals, by what it is to do
enum Drive : u32 {
    TO_ZONE = 43, TO_ENEMYS_ZONE = 44,              // where crates have come down: the nearest, the one nearest to its enemy's base
    FETCH_CRATE = 48,
    TO_POINT = 52,                                  // the one it has in mind
    MAKE_ROUNDS = 54,                               // from point to point, without an end
    GET_IN_TO_DRIVE = 109, FIND_VEHICLE = 110, GET_IN_TO_RIDE = 111, GET_OUT = 112,
    BESIDE_PAD = 113,                               // its team's
    TO_ENEMY = 114, NEAR_ENOUGH_TO_FIRE = 115,
    OFF_PAD = 116,
    NOTHING = 117,
    TO_THING_248 = 157,
    LOOK_AGAIN = 206,                               // the way is looked for again from here
    LEG = 207,
    LOOK_AGAIN_TOO = 208,
    LAST_LEG = 209,                                 // it stops there
    STOP = 222,
    TO_FRIEND = 223, FOLLOW_FRIEND = 224
};
enum Flight : u32 { TO_THING = 55, ROUND_A_THING = 181, FLY_TO_ENEMY = 182, FLY_TO_STEP = 210, FLY_TO_FRIEND = 225 };

// Orders for the smaller goals these make
constexpr u32 DRIVE_AND_LOOK_AGAIN = 215, DRIVE_THERE = 217, FLY_THERE = 225, LOOK_AT_NEXT_STEP = 438;

constexpr u32 MIDDLE_SQUARE = 4;                    // of a pad's nine
constexpr u32 NO_SIZE = 0;
bool drives(u32 buddy) { return unit::state_flags(buddy) & unit::DRIVES; }

// ------------------------------------------------------------------ how long it may take
// GAME 800DA018 and 800DD730: to get to someone as long as walking there would take, if there is anyone; 0: as long as any
// goal
s16 time_to(const Job& job, u32 what) { return what ? time_to_walk(place_of(job.buddy), place_of(what)) : 0; }

s16 time_to_drive(const Job& job) {
    switch (job.sort()) {
    case NEAR_ENOUGH_TO_FIRE: case FLY_TO_ENEMY: return time_to(job, job.enemy);
    case FOLLOW_FRIEND: return time_to(job, mind::friend_unit(job.of_mind));
    case MAKE_ROUNDS: return 250;
    case STOP: return 75;
    case FLY_TO_FRIEND: return 4096;
    default: return 0;
    }
}

s16 time_to_fly(const Job& job) {
    switch (job.sort()) {
    case FLY_TO_ENEMY: return time_to(job, job.enemy);
    case FLY_TO_FRIEND: return time_to(job, mind::friend_unit(job.of_mind));
    case TO_THING: return time_to(job, mind::thing_248(job.of_mind));
    case ROUND_A_THING: case FLY_TO_STEP: return 75;
    default: return 0;
    }
}

// ------------------------------------------------------------------ before it drives
// How far from what it attacks it stops: two thirds of its reach
u32 distance_to_fire(const Job& job) { return attack_reach(job.of_mind) * 8 / 12; }

// To a place beside something, that much away from it
void drive_beside(const Job& job, u32 what, u32 distance) {
    walk_past(job.of_mind, what);
    const StackRoom beside(job.c, position::SIZE);
    stand_beside(job.c, job.of_goal, beside.address(), {job.buddy, place_of(what), (s32)distance, what, NO_SIZE});
    find_way_to_drive(job, beside.address());
}

// Writes a place beside its team's pad where its vehicle can stand
void place_beside_pad(const Job& job, u32 to, s32 distance) {
    const StackRoom middle(job.c, position::SIZE);
    pad_square_middle(job.c, middle.address(), job.buddy, MIDDLE_SQUARE);
    stand_beside(job.c, job.of_goal, to, {job.buddy, middle.address(), distance, unit::vehicle(job.buddy), NO_SIZE});
}

void drive_beside_pad(const Job& job) {
    const s32 THREE_SQUARES = 1536;
    const StackRoom beside(job.c, position::SIZE);
    place_beside_pad(job, beside.address(), THREE_SQUARES);
    make_on_the_way(job.c, job.of_goal, DRIVE_THERE, beside.address());
}

void drive_off_pad(const Job& job) {
    const s32 FOUR_SQUARES = 2048;
    const u32 THAT_FLY = 1u << vehicle::PLANE | 1u << vehicle::SAUCER | 1u << vehicle::HELICOPTER | 1u << vehicle::HELICOPTER_TOO;
    const u32 its_vehicle = unit::vehicle(job.buddy);
    walk_past(job.of_mind, its_vehicle);
    const StackRoom beside(job.c, position::SIZE);
    place_beside_pad(job, beside.address(), FOUR_SQUARES);
    const bool flies = 1u << (vehicle::species(its_vehicle) % 32) & THAT_FLY;
    if (flies) make_on_the_way(job.c, job.of_goal, FLY_THERE, beside.address());
    else find_way_to_drive(job, beside.address());
}

// With no zone where crates lie the place stays the middle of the map
void drive_to_zone_near(const Job& job, u32 place) {
    const StackRoom zone(job.c, position::SIZE);
    clear_place(zone.address());
    call_game(job.c, routine::NEAREST_ZONE, zone.address(), place);
    make_on_the_way(job.c, job.of_goal, DRIVE_AND_LOOK_AGAIN, zone.address());
}

void drive_to_enemys_zone(const Job& job) {
    const u32 its_base = pad::base_thing(team::pad(unit::team(job.enemy)));
    drive_to_zone_near(job, place_of(its_base ? its_base : job.buddy));
}

// A leg to a place that is near but to its side: it turns there first
bool has_to_turn_first(const Job& job) {
    const u32 NEAR = 1024 * 1024;
    const u32 step = path_next(job.of_mind);
    return !faces_place(unit::vehicle(job.buddy), step) && within(NEAR, step, place_of(job.buddy));
}

// GAME 800DA14C. The game's fault: from the thing it has in mind it keeps as far as its enemy is wide, which it may not have.
void begin_to_drive(const Job& job) {
    const u32 of_mind = job.of_mind;
    switch (job.sort()) {
    case BESIDE_PAD: return drive_beside_pad(job);
    case OFF_PAD: return drive_off_pad(job);
    case LOOK_AGAIN: case LOOK_AGAIN_TOO:
        walk_past(of_mind, unit::vehicle(job.buddy));
        find_way_to_drive(job, path_next(of_mind));
        return;
    case TO_ENEMY: return drive_beside(job, job.enemy, distance_to_fire(job) + half_width(job.c, job.enemy));
    case TO_THING_248: return drive_beside(job, mind::thing_248(of_mind), distance_to_fire(job) + half_width(job.c, job.enemy));
    case TO_FRIEND: return drive_beside(job, mind::friend_unit(of_mind), distance_to_fire(job));
    case FETCH_CRATE:
        walk_past(of_mind, mind::crate(of_mind));
        find_way_to_drive(job, place_of(mind::crate(of_mind)));
        return;
    case TO_POINT: find_way_to_drive(job, of_mind + mind::POINT); return;
    case TO_ZONE: return drive_to_zone_near(job, place_of(job.buddy));
    case TO_ENEMYS_ZONE: return drive_to_enemys_zone(job);
    case LEG:
        if (has_to_turn_first(job)) goal_make(job.c, job.of_goal, LOOK_AT_NEXT_STEP);
        else goal_started(job.of_goal);
        return;
    case MAKE_ROUNDS:
        path_add(of_mind, of_mind + mind::POINT);
        return goal_started(job.of_goal);
    default: return goal_started(job.of_goal);
    }
}

// ------------------------------------------------------------------ at work
// The seat it wants is where the vehicle's own code looks for it (unit::seat_wanted)
void get_in(const Job& job, s8 seat) {
    unit::seat_wanted.set(job.buddy, seat);
    press(job.buddy, unit::GET_IN_BUTTON);
    goal_finish_well(job.c, job.of_goal);
}

void find_vehicle(const Job& job) {
    const u32 nearest = call_game(job.c, routine::NEAREST_VEHICLE, place_of(job.buddy), unit::vehicle(job.buddy));
    watch(job.of_mind, mind::vehicle, nearest);
    walk_past(job.of_mind, nearest);
    goal_finish_well(job.c, job.of_goal);
}

void follow_friend(const Job& job) {
    const u32 NEAR = 1280 * 1280;
    const u32 whose_friend = mind::friend_unit(job.of_mind);
    if (within(NEAR, place_of(whose_friend), place_of(job.buddy))) drive_and_stop_by(job, whose_friend, false);
    else drive_to(job, whose_friend);
}

// It takes no notice of how it gets to a point, and goes on to the next as soon as its front is there
void make_rounds(const Job& job) {
    const u32 FRONT = 1;
    const u32 its_vehicle = unit::vehicle(job.buddy);
    drive_to_step(job);
    if (pace_of(its_vehicle) > vehicle_type::speed(vehicle::type(its_vehicle))) let_go_of_gas(job.buddy);
    const StackRoom front(job.c, position::SIZE);
    call_game(job.c, routine::MIDDLE_OF_SIDE, its_vehicle, FRONT, front.address());
    if (!within(AT_THE_STEP, path_next(job.of_mind), front.address())) return;
    call_game(job.c, routine::NEXT_POINT, job.buddy, path_next(job.of_mind));
    set_point(job.of_mind, path_next(job.of_mind));
}

// GAME 800DA79C
void drive(const Job& job) {
    const s8 DRIVER = 0, ANOTHER_SEAT = 1;
    switch (job.sort()) {
    case GET_IN_TO_DRIVE: return get_in(job, DRIVER);
    case GET_IN_TO_RIDE: return get_in(job, ANOTHER_SEAT);
    case GET_OUT: return press(job.buddy, unit::GET_OUT_BUTTON);
    case FIND_VEHICLE: return find_vehicle(job);
    case NOTHING: goal_finish_well(job.c, job.of_goal); return;
    case LEG: return drive_to_step(job);
    case NEAR_ENOUGH_TO_FIRE: case LAST_LEG: return drive_and_stop_at_step(job, false);
    case STOP: return drive_and_stop_at_step(job, true);
    case FOLLOW_FRIEND: return follow_friend(job);
    case MAKE_ROUNDS: return make_rounds(job);
    }
}

// ------------------------------------------------------------------ whether it is done
// It is where it should be, and brakes until it stands
bool has_stopped(u32 buddy) {
    let_go_of_gas(buddy);
    if (pace_of(unit::vehicle(buddy)) <= 0) return true;
    push_back(buddy);
    return false;
}

bool hardly_moves(u32 its_vehicle) {
    const s32 a_step_of_gas = (s16)vehicle_type::acceleration(vehicle::type(its_vehicle)) >> 6; // it is in 64ths
    return size_of(pace_of(its_vehicle)) < a_step_of_gas;
}

// It has the crate, or no room for it
bool has_fetched(u32 its_vehicle, u32 its_crate) {
    if (crate::vehicle(its_crate) == its_vehicle) return true;
    return vehicle_type::most_crates(vehicle::type(its_vehicle)) == vehicle::crates(its_vehicle);
}

// A team without a pad has it in the middle of the map
bool is_off_pad(const Job& job) {
    const u32 FOUR_SQUARES = 2048 * 2048;
    const StackRoom middle(job.c, position::SIZE);
    clear_place(middle.address());
    if (team::pad(unit::team(job.buddy))) pad_square_middle(job.c, middle.address(), job.buddy, MIDDLE_SQUARE);
    return !within(FOUR_SQUARES, middle.address(), place_of(job.buddy));
}

struct Driving : Goal {
    using Goal::Goal;
    void begin(CPU* c, u32 made, u32 order, u32 of_mind) const override;
    bool is_possible(const Job& job) const override;
    bool is_done(const Job& job) const override;
    bool begin_to_act(const Job& job) const override { return always_done(job, begin_to_drive); }    // GAME 800DA14C
    bool act(const Job& job) const override { return always_done(job, drive); }                      // GAME 800DA79C
    bool is_stuck(const Job& job) const override;
    bool get_free(const Job& job) const override;
};

struct DriveToPlace final : Driving {
    using Driving::Driving;
    bool finish(const Job& job, bool well) const override { return finish_with_place(job.c, job.of_goal, well); }
};

// GAME 800DAB5C
bool Driving::is_done(const Job& job) const {
    const u32 THREE_QUARTERS = 12;                  // of its reach, in sixteenths
    const u32 its_vehicle = unit::vehicle(job.buddy);
    switch (job.sort()) {
    case GET_IN_TO_DRIVE: case GET_IN_TO_RIDE: return its_vehicle == mind::vehicle(job.of_mind);
    case GET_OUT: return !its_vehicle;
    case TO_ENEMY: case NEAR_ENOUGH_TO_FIRE: return can_hit(job.c, job.of_mind, THREE_QUARTERS) && has_stopped(job.buddy);
    case TO_FRIEND: case FOLLOW_FRIEND: {
        const u32 reach = attack_reach(job.of_mind);
        return within(reach * reach, place_of(mind::friend_unit(job.of_mind)), place_of(job.buddy)) && has_stopped(job.buddy);
    }
    case FETCH_CRATE: return has_fetched(its_vehicle, mind::crate(job.of_mind));
    case OFF_PAD: return is_off_pad(job);
    case LEG: return next_step_within(job.of_mind, AT_THE_STEP);
    case LAST_LEG: return next_step_within(job.of_mind, AT_THE_STEP) && hardly_moves(its_vehicle);
    case STOP: return pace_of(its_vehicle) == 0;
    default: return false;
    }
}

// ------------------------------------------------------------------ whether it can be
bool can_drive_to_step(const Job& job) {
    const u32 GROUND = 9;
    const u32 SOLID = kind_bit(KIND_CRATE) | kind_bit(KIND_VEHICLE) | kind_bit(KIND_SCENERY) | kind_bit(GROUND);
    const u32 NONE_IGNORED = 0;
    if (!unit::vehicle(job.buddy)) return false;
    const u32 step = path_next(job.of_mind);
    if (!on_the_map(job.c, step) || thing_at(job.c, job.buddy, step, SOLID, NONE_IGNORED)) return false;
    return drives(job.buddy) && !mem_read32(GROUND_IN_THE_WAY);
}

bool has_base(CPU* c, u32 enemy) {
    if (!enemy || sort_of(c, enemy) != thing::UNIT) return false;
    return pad::base_thing(team::pad(unit::team(enemy))) != 0;
}

bool can_carry_crate(const Job& job) {
    const u32 its_vehicle = unit::vehicle(job.buddy);
    return its_vehicle && mind::crate(job.of_mind) && vehicle_type::most_crates(vehicle::type(its_vehicle));
}

// GAME 800DAEFC. The game's fault: to go beside its pad it looks at the vehicle it is after, which it may not have.
bool Driving::is_possible(const Job& job) const {
    const u32 wanted = mind::vehicle(job.of_mind);
    switch (job.sort()) {
    case TO_ENEMYS_ZONE: return has_base(job.c, job.enemy);
    case FETCH_CRATE: return can_carry_crate(job);
    case GET_IN_TO_DRIVE: return wanted != 0;
    case GET_IN_TO_RIDE: return wanted && vehicle_type::seats(vehicle::type(wanted)) >= 2;
    case BESIDE_PAD: return drives(job.buddy) && vehicle::species(wanted) != vehicle::TURRET;
    case TO_ENEMY: case NEAR_ENOUGH_TO_FIRE: return job.enemy && drives(job.buddy);
    case TO_FRIEND: case FOLLOW_FRIEND: return mind::friend_unit(job.of_mind) && drives(job.buddy);
    case LOOK_AGAIN: case LEG: case LOOK_AGAIN_TOO: case LAST_LEG: return can_drive_to_step(job);
    default: return true;
    }
}

// ------------------------------------------------------------------ when it is stuck
bool count_as_stuck(const Job& job) {
    goal::time.set(job.of_goal, goal::time(job.of_goal) + 1); // this thought does not count
    mind::stuck.set(job.of_mind, mind::stuck(job.of_mind) + 1);
    return true;
}

bool is_moving(const Job& job) {
    mind::stuck.set(job.of_mind, 0);
    return false;
}

// GAME 800DB250: it slides on a slope, or stands against some of the scenery. When that is in the place it is to go to there
// is no use in trying on.
bool Driving::is_stuck(const Job& job) const {
    const u32 A_MOMENT = 500;                       // thousandths of a second
    const u32 FOR_GOOD = 0x7FFFFFFF;
    const u32 its_vehicle = unit::vehicle(job.buddy);
    if (!its_vehicle) return false;
    if (mem_read32(BATTLE_TIME) - vehicle::last_on_slope(its_vehicle) < A_MOMENT) return count_as_stuck(job);
    const u32 touched = unit::touched(its_vehicle);
    if (!touched || kind_of(job.c, touched) != KIND_SCENERY) return is_moving(job);
    if (!would_touch_body(job.c, its_vehicle + vehicle::BODY, touched + thing::BODY, path_next(job.of_mind))) return count_as_stuck(job);
    mind::stuck.set(job.of_mind, FOR_GOOD);
    return true;
}

// GAME 800DB3E0: goes back for a while, or on when it went back already
bool Driving::get_free(const Job& job) const {
    const u32 TRIES_AS_BEFORE = 5, GIVES_UP = 15;
    const u32 stuck = mind::stuck(job.of_mind);
    const u32 buddy = job.buddy;
    if (stuck < TRIES_AS_BEFORE) return true;
    if (stuck >= GIVES_UP) {
        release_pad(job.of_mind);
        return false;
    }
    const u32 its_species = vehicle::species(unit::vehicle(buddy));
    const bool on_wheels = its_species == vehicle::FOUR_WHEELS || its_species == vehicle::TWO_WHEELS;
    if (its_species == vehicle::TRACKS && !(unit::buttons_held(buddy) & unit::GAS_BUTTON)) {
        if (unit::pad_z(buddy) != -FULL) return true;
        hold_gas(buddy);
        unit::pad_z.set(buddy, 0);
        return true;
    }
    let_go_of_gas(buddy);
    push_back(buddy);
    if (on_wheels) unit::pad_x.set(buddy, -unit::pad_x(buddy));
    return true;
}

// ------------------------------------------------------------------ it turns the vehicle (sort 234)
enum Look : u32 {
    AT_ENEMY = 433, AT_FRIEND = 434, AT_NEXT_STEP = 438,
    SUCK_IN = 667                                   // the story's big enemy: looks at its own and sucks it in
};

bool holds_someone() { return weapon::held_unit(mem_read32(STEERED_WEAPON)) != 0; }

// A driver who is alone lets the gun go back to where it points at rest
void leave_the_gun(const Job& job) {
    const u32 its_vehicle = unit::vehicle(job.buddy);
    if (vehicle_type::seats(vehicle::type(its_vehicle)) < 2) return;
    if (vehicle::driver(its_vehicle) != job.buddy || vehicle::riders(its_vehicle) != 1) return;
    vehicle::gun_returns.set(its_vehicle, 1);
}

void look_at(const Job& job, u32 place) {
    turn_on_the_spot(job, way_between(flat_at(place_of(unit::vehicle(job.buddy))), flat_at(place)));
}

void suck_in(const Job& job) {
    if (points_to(job, place_of(job.enemy))) {
        if (!holds_someone()) press(job.buddy, unit::FIRE_BUTTON);
        return;
    }
    goal::time.set(job.of_goal, goal::time(job.of_goal) + 1); // this thought does not count
    look_at(job, place_of(job.enemy));
}

struct TurnVehicle final : Driving {
    using Driving::Driving;
    void begin(CPU* c, u32 made, u32 order, u32 of_mind) const override;
    bool is_possible(const Job& job) const override;
    bool is_done(const Job& job) const override;
    bool act(const Job& job) const override;
};

// GAME 800DC8BC
bool TurnVehicle::act(const Job& job) const {
    switch (order_row::number(goal::order_row(job.of_goal))) {
    case AT_ENEMY: look_at(job, place_of(job.enemy)); break;
    case AT_FRIEND: look_at(job, place_of(mind::friend_unit(job.of_mind))); break;
    case AT_NEXT_STEP: look_at(job, path_next(job.of_mind)); break;
    case SUCK_IN: suck_in(job); break;
    default: return goal_finish_well(job.c, job.of_goal);
    }
    leave_the_gun(job);
    return true;
}

// GAME 800DCBF8
bool TurnVehicle::is_possible(const Job& job) const {
    const s32 LONG_ENOUGH = 250;                    // thoughts left
    if (!unit::vehicle(job.buddy)) return false;
    switch (order_row::number(goal::order_row(job.of_goal))) {
    case AT_ENEMY: return job.enemy != 0;
    case AT_FRIEND: return mind::friend_unit(job.of_mind) != 0;
    case AT_NEXT_STEP: return mind::path_top(job.of_mind) >= 0;
    case SUCK_IN: return goal::time(job.of_goal) < LONG_ENOUGH ? holds_someone() : job.enemy != 0;
    default: return false;
    }
}

// The gun turns by itself: who sits at it only has to look there
bool is_at_the_gun(const Job& job) {
    const u32 its_vehicle = unit::vehicle(job.buddy);
    const u32 its_type = vehicle::type(its_vehicle);
    if (!vehicle::gunner_ready(its_vehicle) || vehicle_type::gun_part(its_type) < 0) return false;
    return (s32)call_game(job.c, routine::SEAT_OF, its_vehicle, job.buddy) == vehicle_type::gunner_seat(its_type);
}

bool gunner_looks_at_enemy(const Job& job) {
    const u32 its_vehicle = unit::vehicle(job.buddy);
    const s32 a_step = (s16)vehicle_type::turn_step(vehicle::type(its_vehicle));
    const Flat way = made_whole(way_between(flat_at(place_of(its_vehicle)), flat_at(place_of(job.enemy))));
    return (dot(way, facing_of(job.buddy)) >> 12) > WHOLE - a_step;
}

// GAME 800DCCE4
bool TurnVehicle::is_done(const Job& job) const {
    switch (order_row::number(goal::order_row(job.of_goal))) {
    case AT_ENEMY:
        if (is_at_the_gun(job)) return gunner_looks_at_enemy(job);
        return points_to(job, place_of(job.enemy));
    case AT_FRIEND: return points_to(job, place_of(mind::friend_unit(job.of_mind)));
    case AT_NEXT_STEP: return points_to(job, path_next(job.of_mind));
    case SUCK_IN: return !job.enemy;
    default: return false;
    }
}

// ------------------------------------------------------------------ it flies
// GAME 800DD910 and 800DE800
void fly(const Job& job) {
    switch (job.sort()) {
    case FLY_TO_ENEMY: return fly_to(job, place_of(job.enemy));
    case TO_THING: return fly_to(job, place_of(mind::thing_248(job.of_mind)));
    case FLY_TO_FRIEND: return fly_to(job, place_of(mind::friend_unit(job.of_mind)));
    case ROUND_A_THING: return fly_round(job, mind::other_crate(job.of_mind));
    }
}

// GAME 800DDBB8
void fly_to_thing(const Job& job, u32 what) { fly_to(job, place_of(what)); }

void fly_to_step(const Job& job) { fly_to(job, path_next(job.of_mind)); }

struct Flying : Driving {
    using Driving::Driving;
    void begin(CPU* c, u32 made, u32 order, u32 of_mind) const override;
    bool is_possible(const Job& job) const override;
    bool is_done(const Job& job) const override;
    bool act(const Job& job) const override { return always_done(job, fly); }
    bool get_free(const Job&) const override { return true; }
};

struct FlyToPlace final : Flying {
    using Flying::Flying;
    bool act(const Job& job) const override { return always_done(job, fly_to_step); }                // GAME 800DE800
    bool finish(const Job& job, bool well) const override { return finish_with_place(job.c, job.of_goal, well); }
};

// GAME 800DD9E0: it goes round, or after a friend, until its time is up
bool Flying::is_done(const Job& job) const {
    const u32 NEAR = 1024 * 1024;
    switch (job.sort()) {
    case FLY_TO_ENEMY: return within(NEAR, place_of(job.enemy), place_of(job.buddy));
    case TO_THING: return within(NEAR, place_of(mind::thing_248(job.of_mind)), place_of(job.buddy));
    case FLY_TO_STEP: return next_step_within(job.of_mind, AT_THE_STEP);
    case ROUND_A_THING: case FLY_TO_FRIEND: return false;
    default: return true;
    }
}

// GAME 800DD86C
bool Flying::is_possible(const Job& job) const {
    if (!unit::vehicle(job.buddy)) return false;
    switch (job.sort()) {
    case FLY_TO_ENEMY: return job.enemy != 0;
    case FLY_TO_FRIEND: return mind::friend_unit(job.of_mind) != 0;
    case TO_THING: return mind::thing_248(job.of_mind) != 0;
    default: return true;
    }
}

// ------------------------------------------------------------------ in memory
// Makes one that goes to a place, which it puts on its mind's path. -> the goal
u32 construct_with_place(u32 memory, const Goal& type, u32 order, u32 of_mind, u32 place) {
    const u32 made = goal_make_of(memory, type);
    path_add(of_mind, place);
    goal_begin(made, order, of_mind);
    return made;
}

void give_time(u32 made, s16 time) {
    const bool as_any_goal = time == 0;
    if (!as_any_goal) goal::time.set(made, time);
}

// GAME 800DA018
void Driving::begin(CPU* c, u32 made, u32 order, u32 of_mind) const {
    goal_begin(made, order, of_mind);
    give_time(made, time_to_drive({c, made}));
}

// GAME 800DC888
void TurnVehicle::begin(CPU*, u32 made, u32 order, u32 of_mind) const {
    const u32 THOUGHTS = 256;
    goal_begin(made, order, of_mind);
    goal::time.set(made, THOUGHTS);
}

// GAME 800DD730
void Flying::begin(CPU* c, u32 made, u32 order, u32 of_mind) const {
    goal_begin(made, order, of_mind);
    give_time(made, time_to_fly({c, made}));
}

} // namespace

const Goal& DRIVE = Driving{ra(0x800C56BCu), Layout::BEHIND_TWO_POINTERS};
const Goal& DRIVE_TO_PLACE = DriveToPlace{ra(0x800C55FCu), Layout::BEHIND_TWO_POINTERS};
const Goal& TURN_VEHICLE = TurnVehicle{ra(0x800C565Cu), Layout::BEHIND_TWO_POINTERS};
const Goal& FLY = Flying{ra(0x800C577Cu), Layout::BEHIND_TWO_POINTERS};
const Goal& FLY_TO_PLACE = FlyToPlace{ra(0x800C571Cu), Layout::BEHIND_TWO_POINTERS};

// GAME 800DD234
u32 vehicle_make_to_place(CPU*, u32 memory, u32 order, u32 of_mind, u32 place) {
    const u32 made = construct_with_place(memory, DRIVE_TO_PLACE, order, of_mind, place);
    goal::time.set(made, time_to_walk(place_of(mind::unit(of_mind)), path_next(of_mind)));
    return memory;
}

// GAME 800DE400
u32 fly_make_to_place(CPU*, u32 memory, u32 order, u32 of_mind, u32 place) {
    construct_with_place(memory, FLY_TO_PLACE, order, of_mind, place);
    return memory;
}

} // namespace ai

// ------------------------------------------------------------------ still called by their addresses (recomp/ai.inc)
using namespace ai;

void ai_vehicle_begin(CPU* c) { DRIVE.begin(c, goal_behind(c->r[4]), c->r[5], c->r[6]); }                // GAME 800DA018
u32 ai_vehicle_act(CPU* c) { return DRIVE.act({c, goal_behind(c->r[4])}); }                              // GAME 800DA79C
u32 ai_vehicle_is_done(CPU* c) { return DRIVE.is_done({c, goal_behind(c->r[4])}); }                      // GAME 800DAB5C
u32 ai_vehicle_is_possible(CPU* c) { return DRIVE.is_possible({c, goal_behind(c->r[4])}); }              // GAME 800DAEFC
u32 ai_vehicle_is_stuck(CPU* c) { return DRIVE.is_stuck({c, goal_behind(c->r[4])}); }                    // GAME 800DB250
u32 ai_vehicle_get_free(CPU* c) { return DRIVE.get_free({c, goal_behind(c->r[4])}); }                    // GAME 800DB3E0
u32 ai_vehicle_turn_act(CPU* c) { return TURN_VEHICLE.act({c, goal_behind(c->r[4])}); }                  // GAME 800DC8BC
u32 ai_vehicle_turn_is_done(CPU* c) { return TURN_VEHICLE.is_done({c, goal_behind(c->r[4])}); }          // GAME 800DCCE4
u32 ai_vehicle_turn_is_possible(CPU* c) { return TURN_VEHICLE.is_possible({c, goal_behind(c->r[4])}); }  // GAME 800DCBF8
void ai_fly_begin(CPU* c) { FLY.begin(c, goal_behind(c->r[4]), c->r[5], c->r[6]); }                      // GAME 800DD730
u32 ai_fly_act(CPU* c) { return FLY.act({c, goal_behind(c->r[4])}); }                                    // GAME 800DD910
u32 ai_fly_is_done(CPU* c) { return FLY.is_done({c, goal_behind(c->r[4])}); }                            // GAME 800DD9E0
u32 ai_fly_is_possible(CPU* c) { return FLY.is_possible({c, goal_behind(c->r[4])}); }                    // GAME 800DD86C

// GAME 800D9ED4, 800DC738, 800DD0D8, 800DD5E0, 800DE2A4 and 800E1494
void ai_vehicle_destroy(CPU* c) { goal_destroy(goal_behind(c->r[4]), lists::frees_memory(c->r[5])); }

// GAME 800DD234 and 800DE400: the place is on the stack
u32 ai_vehicle_make_to_place(CPU* c) { return vehicle_make_to_place(c, c->r[4], c->r[6], c->r[7], argument_on_stack(c, 4)); }
u32 ai_fly_make_to_place(CPU* c) { return fly_make_to_place(c, c->r[4], c->r[6], c->r[7], argument_on_stack(c, 4)); }

// GAME 800DDBB8
u32 ai_fly_to_thing(CPU* c) { return fly_to_thing({c, goal_behind(c->r[4])}, c->r[5]), true; }

// GAME 800DE1CC: it is given where the pad of who flies it is
u32 ai_fly_turn_to_angle(CPU* c) {
    return turn_to_angle(c->r[6] - unit::CONTROLS, c->r[5], (s16)c->r[7], (s16)argument_on_stack(c, 4));
}

// GAME 800DA14C
u32 ai_vehicle_begin_to_act(CPU* c) { return DRIVE.begin_to_act({c, goal_behind(c->r[4])}); }

// GAME 800DD588 and 800DE820
u32 ai_vehicle_finish(CPU* c) { return DRIVE_TO_PLACE.finish({c, goal_behind(c->r[4])}, c->r[5] != 0); }

// GAME 800DC888
void ai_vehicle_turn_begin(CPU* c) { TURN_VEHICLE.begin(c, goal_behind(c->r[4]), c->r[5], c->r[6]); }

// GAME 800DE800 and 800DDC28
u32 ai_fly_to_step_act(CPU* c) { return FLY_TO_PLACE.act({c, goal_behind(c->r[4])}); }
