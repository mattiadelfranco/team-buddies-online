// vehicle_set.h - vehicles beside the disc's 84: numbers from 84 on, each made from a vehicle of the disc ("like") with
// numbers of its own. They are in a weapon set (weapon_set.h), which also says whose set a battle is played with.
// Format: docs/TBWEAPONS_FORMAT.md, "vehicles".
#pragma once
#include <string>
#include <vector>
#include "psx.h"

namespace tbmap { struct Json; }

struct VehicleChange {
    u32 word;    // which of the 44 numbers of the vehicle's row in VEHICLES.BIN
    u32 value;
};
struct NewVehicle {
    u32 like;                              // the disc's vehicle it starts as
    std::vector<VehicleChange> changes;
};
using NewVehicles = std::vector<NewVehicle>;   // the first one is number 84

// The set's "vehicles" (null: it has none); false with err set when the game cannot use them.
bool vehicles_read(const tbmap::Json* list, NewVehicles& out, std::string& err);
// Can a set's toy be this vehicle? One of the disc's that a new one can start as, or one of these new ones.
bool vehicle_usable(double number, const NewVehicles& fresh);
