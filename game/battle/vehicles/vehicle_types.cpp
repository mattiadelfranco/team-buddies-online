// vehicle_types.cpp - the types of vehicles (vehicle_types.h). What they do is in vehicles_*.cpp.
#include "game/battle/vehicles/vehicle_types.h"
#include "game/battle/vehicles/vehicles.h"
#include "game/recompiled/region.h"

namespace vehicles_ours {

void Vehicle::end(CPU* c, u32 one, bool free_its_place) const { vehicles_ours::end(c, one, free_its_place); }
void Vehicle::forget(CPU* c, u32 one, u32 gone) const { vehicles_ours::forget(c, one, gone); }
void Vehicle::be_hit(CPU* c, u32 one, u32 by) const { is_hit(c, one, by); }
u32 Vehicle::warmth_kept(CPU*, u32 one) const { return friction(one); }
bool Vehicle::hidden_from(u32 one, u32 who, bool even_laden) const { return vehicles_ours::hidden_from(one, who, even_laden); }
bool Vehicle::step(CPU* c, u32 one) const { return vehicles_ours::step(c, one); }
void Vehicle::sound_of_engine(u32 one) const { vehicles_ours::sound_of_engine(one); }

void MovingVehicle::before_steps(u32 one) const { vehicles_ours::before_steps(one); }
bool MovingVehicle::step(CPU* c, u32 one) const { return step_moving(c, one); }
void MovingVehicle::kick_back(u32 one) const { vehicles_ours::kick_back(one); }
void MovingVehicle::turn_gun(u32 one) const { vehicles_ours::turn_gun(one); }
void MovingVehicle::find_axes(u32 one) const { vehicles_ours::find_axes(one); }
void MovingVehicle::stay_on_ground(u32 one) const { vehicles_ours::stay_on_ground(one); }
void MovingVehicle::stay_on_map(CPU* c, u32 one) const { vehicles_ours::stay_on_map(c, one); }

namespace {

struct OnFourWheels final : MovingVehicle {
    using MovingVehicle::MovingVehicle;
    void steer(CPU*, u32 one) const override { steer_four_wheels(one); }
    void find_turning_radius(u32 one) const override { turn_radius_of_wheels(one); }
};

struct OnTwoWheels final : MovingVehicle {
    using MovingVehicle::MovingVehicle;
    void steer(CPU*, u32 one) const override { steer_two_wheels(one); }
    void find_axes(u32 one) const override { find_axes_of_two_wheels(one); }
    void find_turning_radius(u32 one) const override { turn_radius_of_wheels(one); }
};

struct OnTracks final : MovingVehicle {
    using MovingVehicle::MovingVehicle;
    void steer(CPU*, u32 one) const override { steer_tracks(one); }
    void sound_of_engine(u32 one) const override { sound_of_tracks(one); }
    void find_turning_radius(u32 one) const override { turn_radius_of_tracks(one); }
};

struct Hovercraft final : MovingVehicle {
    using MovingVehicle::MovingVehicle;
    void steer(CPU*, u32 one) const override { steer_hover(one); }
};

struct Saucer final : MovingVehicle {
    using MovingVehicle::MovingVehicle;
    void steer(CPU*, u32 one) const override { steer_saucer(one); }
    void stay_on_ground(u32 one) const override { float_over_ground(one); }
};

struct Aeroplane final : MovingVehicle {
    using MovingVehicle::MovingVehicle;
    void steer(CPU*, u32 one) const override { steer_aeroplane(one); }
    void stay_on_map(CPU* c, u32 one) const override { look_for_edge(c, one); }
    void place_parts(CPU* c, u32 one) const override { move_parts_of_aeroplane(one); }
    void find_turning_radius(u32 one) const override { turn_radius_in_air(one); }
};

struct Helicopter final : MovingVehicle {
    using MovingVehicle::MovingVehicle;
    void steer(CPU* c, u32 one) const override { steer_helicopter(one); }
    void stay_on_map(CPU* c, u32 one) const override { look_for_edge(c, one); }
    void place_parts(CPU* c, u32 one) const override { move_parts_of_helicopter(one); }
    void find_turning_radius(u32 one) const override { turn_radius_in_air(one); }
};

struct OnLegs final : MovingVehicle {
    using MovingVehicle::MovingVehicle;
    void end(CPU* c, u32 one, bool free_its_place) const override { end_walker(c, one, free_its_place); }
    void steer(CPU*, u32 one) const override { steer_hover(one); }
    void find_axes(u32 one) const override { find_axes_of_walker(one); }
    void place_parts(CPU* c, u32 one) const override { move_legs(c, one); }
};

struct Boss final : MovingVehicle {
    using MovingVehicle::MovingVehicle;
    void end(CPU* c, u32 one, bool free_its_place) const override { end_boss(c, one, free_its_place); }
    void forget(CPU* c, u32 one, u32 gone) const override { boss_forgets(c, one, gone); }
    bool step(CPU* c, u32 one) const override { return step_boss(c, one); }
    void steer(CPU*, u32 one) const override { steer_hover(one); }
    void find_axes(u32 one) const override { find_axes_of_walker(one); }
    void place_parts(CPU* c, u32 one) const override { move_legs_of_boss(c, one); }
};

struct Turret final : Vehicle {
    using Vehicle::Vehicle;
    void forget(CPU* c, u32 one, u32 gone) const override { turret_forgets(c, one, gone); }
    void be_hit(CPU* c, u32 one, u32 by) const override { turret_is_hit(c, one, by); }
    bool step(CPU* c, u32 one) const override { return step_turret(c, one); }
    void steer(CPU* c, u32 one) const override { steer_turret(c, one); }
};

} // namespace

const Vehicle& ANY_VEHICLE = Vehicle{ra(0x800C6634u)};
const MovingVehicle& ANY_MOVING = MovingVehicle{ra(0x800C6B44u)};
const MovingVehicle& ON_FOUR_WHEELS = OnFourWheels{ra(0x800C6C24u)};
const MovingVehicle& ON_TWO_WHEELS = OnTwoWheels{ra(0x800C6D04u)};
const MovingVehicle& ON_TRACKS = OnTracks{ra(0x800C6DE4u)};
const MovingVehicle& HOVERCRAFT = Hovercraft{ra(0x800C709Cu)};
const MovingVehicle& SAUCER = Saucer{ra(0x800C6FB4u)};
const MovingVehicle& AEROPLANE = Aeroplane{ra(0x800C6ED4u)};
const MovingVehicle& HELICOPTER = Helicopter{ra(0x800C731Cu)};
const MovingVehicle& ON_LEGS = OnLegs{ra(0x800C7184u)};
const MovingVehicle& THE_BOSS = Boss{ra(0x800C7414u)};
const Vehicle& A_TURRET = Turret{ra(0x800C7274u)};

namespace {

const std::vector<const MovingVehicle*>& moving_types() {
    static const std::vector<const MovingVehicle*> k_all = {&ANY_MOVING, &ON_FOUR_WHEELS, &ON_TWO_WHEELS, &ON_TRACKS, &HOVERCRAFT,
                                                            &SAUCER, &AEROPLANE, &HELICOPTER, &ON_LEGS, &THE_BOSS};
    return k_all;
}

std::vector<const Vehicle*> all_types() {
    std::vector<const Vehicle*> all(moving_types().begin(), moving_types().end());
    all.push_back(&ANY_VEHICLE);
    all.push_back(&A_TURRET);
    return all;
}

} // namespace

const std::vector<const Vehicle*>& types() {
    static const std::vector<const Vehicle*> k_all = all_types();
    return k_all;
}

const Vehicle& type_of_vehicle(u32 one) {
    static const Behaviours<Vehicle> k_types("vehicle", types(), ANY_VEHICLE);
    return k_types.marked(vehicle::routines(one));
}

const MovingVehicle& type_of_moving_vehicle(u32 one) {
    static const Behaviours<MovingVehicle> k_types("moving vehicle", moving_types(), ANY_MOVING);
    return k_types.marked(vehicle::routines(one));
}

} // namespace vehicles_ours
