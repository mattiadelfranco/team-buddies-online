// vehicle_types.h - what each species of vehicle (vehicle_type::species) does in its own way: things.h, behaviours.h. A new
// vehicle of a set or of a level has the type of its species, which its row of the types names.
#pragma once
#include "game/battle/memory/things.h"
#include <vector>

namespace vehicles_ours {

// What all have in common, the turrets too. A record is of this very type while it is being made, and as it ends.
struct Vehicle : ArmedThing {
    using ArmedThing::ArmedThing;
    void end(CPU* c, u32 one, bool free_its_place) const override;
    void forget(CPU* c, u32 one, u32 gone) const override;
    ThingKind kind(CPU*, u32) const override { return KIND_VEHICLE; }
    u32 sort(CPU*, u32) const override { return thing::VEHICLE; }
    void be_hit(CPU* c, u32 one, u32 by) const override;
    u32 warmth_kept(CPU* c, u32 one) const override;
    void use_ammunition(u32, u32) const override {}                     // it never runs out
    bool hidden_from(u32 one, u32 who, bool even_laden) const override;

    virtual void before_steps(u32) const {}                             // before any of them takes its step
    virtual bool step(CPU* c, u32 one) const;                           // -> false: it is no more
    virtual void steer(CPU*, u32) const {}                              // as the pad, or the computer, wants
    virtual void sound_of_engine(u32 one) const;
    virtual void kick_back(u32) const {}                                // its own shot pushes it
    virtual void turn_gun(u32) const {}                                 // what its gunner aims with
};

// One that goes about on its wheels, or as if it had some
struct MovingVehicle : Vehicle {
    using Vehicle::Vehicle;
    void before_steps(u32 one) const override;
    bool step(CPU* c, u32 one) const override;
    void kick_back(u32 one) const override;
    void turn_gun(u32 one) const override;

    virtual void find_axes(u32 one) const;                              // how it is turned, from where its wheels are
    virtual void stay_on_ground(u32 one) const;
    virtual void stay_on_map(CPU* c, u32 one) const;
    virtual void place_parts(CPU*, u32) const {}                        // those of its model that move by themselves
    virtual void find_turning_radius(u32) const {}                      // for the computer's driver
};

const Vehicle& type_of_vehicle(u32 one);
const MovingVehicle& type_of_moving_vehicle(u32 one);                   // of all but a turret

extern const Vehicle& ANY_VEHICLE;
extern const MovingVehicle& ANY_MOVING;                                 // while it is being made
extern const MovingVehicle& ON_FOUR_WHEELS;
extern const MovingVehicle& ON_TWO_WHEELS;
extern const MovingVehicle& ON_TRACKS;
extern const MovingVehicle& HOVERCRAFT;
extern const MovingVehicle& SAUCER;
extern const MovingVehicle& AEROPLANE;
extern const MovingVehicle& HELICOPTER;
extern const MovingVehicle& ON_LEGS;
extern const MovingVehicle& THE_BOSS;
extern const Vehicle& A_TURRET;

const std::vector<const Vehicle*>& types();

} // namespace vehicles_ours
