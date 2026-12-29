// vehicle_set.h - vehicles beside the disc's 84: numbers from 84 on, each made from a vehicle of the disc ("like") with
// numbers of its own. They are in a weapon set (weapon_set.h), which also says whose set a battle is played with.
// Format: docs/TBWEAPONS_FORMAT.md, "vehicles".
#pragma once
#include <map>
#include <string>
#include <vector>
#include "game/console/psx.h"
#include "game/battle/weapons/weapon_set.h"

struct VehicleChange {
    u32 word;    // which of the 44 numbers of the vehicle's row in VEHICLES.BIN
    u32 value;
};
// What the HD look makes of it: the vehicle it is like in other colours, or with models of the set's for its parts.
struct VehicleLook {
    int hull = -1, panel = -1;             // "hd_hull", "hd_panel": 0xRRGGBB; -1: as the vehicle it is like
    std::map<u32, WeaponModel> textured;   // "hd_textured": by the hash of the mesh of a part, what is drawn in its place
};
struct NewVehicle {
    u32 like;                              // the disc's vehicle it starts as
    int engine_like = -1;                  // the disc's vehicle whose engine it sounds as; -1: the one it is like
    std::vector<VehicleChange> changes;
    VehicleLook look;
};
using NewVehicles = std::vector<NewVehicle>;   // the first one is number 84

// The set's "vehicles" (null: it has none); false with err set when the game cannot use them.
bool vehicles_read(const tbmap::Json* list, NewVehicles& out, std::string& err);
// Can a set's toy be this vehicle? One of the disc's that a new one can start as, or one of these new ones.
bool vehicle_usable(double number, const NewVehicles& fresh);
// The disc's number of the vehicle that this object of the game's is, for a new one that of the one it is like; -1: no vehicle.
int vehicle_of_object(u32 object);
// The HD look of the vehicle that this object of the game's is; null: it is none of the new ones.
const VehicleLook* vehicle_look(u32 object);

// The type of a vehicle is made from its row by the rewrite (types_rows.cpp) or by the game (type_routines.h, the hooks): the row to
// make it from, and then what it sounds as when the set gives it the engine of another.
u32 vehicle_row_of(u32 number, u32 row);
struct VehicleKind { u32 species, number; };
VehicleKind vehicle_engine_of(const VehicleKind& own);
