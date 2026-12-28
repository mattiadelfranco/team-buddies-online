// vehicle_set.cpp - the vehicles beside the disc's 84 (vehicle_set.h), in a battle.
//
// VEHICLES.BIN has a row of 44 numbers a vehicle; for a battle the game makes a type (408 bytes, GAME 800F6E58) from the
// row of each vehicle the battle needs and keeps their addresses in a table of 84 (GAME 800F5D58 reads it, 800F6B44
// fills it). The new ones' addresses are in the port's memory (VEHICLE_TYPES), and their rows are copies made when the
// game asks for them. The game also decides many things by a vehicle's number: the model's folder, where the wheels
// and the guns are, the engine's sound, what the computer does with it. So a new vehicle's type, and each vehicle made
// from it, holds the number of the one it is like; its own number is its place among the types.
//
// With no such vehicle in the battle every hook here leaves the game's values as they are, and the memory too.
#include "vehicle_set.h"
#include <cstdlib>
#include <map>
#include "game/battle/memory/game_records.h"
#include "game/recompiled/rec.h"
#include "game/recompiled/region.h"
#include "shared/tbmap.h"
#include "game/battle/weapons/weapon_set.h"

namespace {
const u32 ROW_WORDS = 44, ROW_BYTES = 4 * ROW_WORDS;
const u32 FOLDERS = 1121;                                 // BUDDIES.DAT: vehicle n's model is in the folder 1121 + n
const u32 TOY_RECORDS = ra(0x800BC32Cu), TOY_COUNT = ra(0x800BC328u);
const u32 VEHICLE_POOL = ra(0x80117EF4u);                 // -> the vehicles of the battle, one after the other
const u32 LIKE_LAST = 77, LIKE_MECH = 83;                 // 78 to 82 are the missions': their code looks for their numbers

// vehicles whose sounds the game loads by their number (SYS 8003F6BC)
const u32 BUS = 73, TANDEM_PLANE = 74, MECH_WALKER = 26;

const u32 WORD_GUN = 1, WORD_SECOND_GUN = 2;              // the row's numbers of the weapons it has, -1 none
const u32 NO_GUN = 0xFFFFFFFF;

struct Field {
    const char* name;
    u32 word;
    int low, high;
    bool negative = false;   // the row has it with a minus
};
// The names are those of docs/TBWEAPONS_FORMAT.md. The game divides by the top speed and by the acceleration, as whole
// numbers of 64ths: they start at 64.
const Field k_fields[] = {
    {"weapon", WORD_GUN, 0, 92},
    {"second_weapon", WORD_SECOND_GUN, 0, 92},
    {"top_speed", 4, 64, 16383},
    {"reverse_speed", 5, 0, 16383},
    {"reverse_acceleration", 6, 0, 600000},
    {"acceleration", 7, 64, 600000},
    {"steering", 8, 0, 1000000},
    {"braking", 9, 0, 600000, true},
    {"steering_return", 10, 0, 1000000},
    {"wheel_angle", 13, 0, 1024},
    {"health", 14, 1, 9999},
    {"slowing", 18, 0, 600000},
    {"turn_acceleration", 20, 0, 36000},
    {"turn_speed", 21, 0, 2000000},
    {"stealth", 37, 0, 1},
    {"blast_damage", 40, 0, 255},
    {"blast_radius", 41, 0, 32767},
};

const Field* field_of(const std::string& name) {
    for (const Field& field : k_fields)
        if (name == field.name) return &field;
    return nullptr;
}

bool whole_in(const tbmap::Json& value, int low, int high) {
    return value.kind == tbmap::Json::NUM && value.num >= low && value.num <= high && value.num == (double)(int)value.num;
}

bool can_be_like(int number) { return (number >= 0 && number <= (int)LIKE_LAST) || number == (int)LIKE_MECH; }

bool is_disc_vehicle(const tbmap::Json& value) { return whole_in(value, 0, LIKE_MECH) && can_be_like((int)value.num); }

bool is_look(const std::string& name) { return name == "hd_hull" || name == "hd_panel" || name == "hd_textured"; }

bool read_look(const std::string& name, const tbmap::Json& value, const std::string& what, VehicleLook& look, std::string& err) {
    if (name == "hd_textured") return weapon_models_read(value, what, "hd_textured", look.textured, err);
    const long color = value.kind == tbmap::Json::STR ? weapon_color(value.str) : -1;
    if (color < 0) {
        err = what + ": \"" + name + "\" must be a colour, \"RRGGBB\"";
        return false;
    }
    (name == "hd_hull" ? look.hull : look.panel) = (int)color;
    return true;
}

// one of the places of the game's table that a set's new weapons are kept at: not a weapon's number in a set
bool weapon_is_place(int weapon) {
    for (int fresh = 89; fresh <= 92; fresh++)
        if (weapon_set_place(fresh) == weapon) return true;
    return false;
}

bool read_vehicle(const tbmap::Json& record, const std::string& what, NewVehicle& out, std::string& err) {
    if (record.kind != tbmap::Json::OBJ) {
        err = what + " is not an object";
        return false;
    }
    const tbmap::Json* like = record.get("like");
    if (!like || !is_disc_vehicle(*like)) {
        err = what + ": needs \"like\", a vehicle of the game's from 0 to 77, or 83";
        return false;
    }
    out.like = (u32)like->num;
    for (const auto& [name, value] : record.obj) {
        if (name == "like") continue;
        if (name == "engine_like") {
            if (!is_disc_vehicle(value)) {
                err = what + ": \"engine_like\" must be a vehicle of the game's from 0 to 77, or 83";
                return false;
            }
            out.engine_like = (int)value.num;
            continue;
        }
        if (is_look(name)) {
            if (!read_look(name, value, what, out.look, err)) return false;
            continue;
        }
        const Field* field = field_of(name);
        if (!field) {
            err = what + ": no field \"" + name + "\"";
            return false;
        }
        if (!whole_in(value, field->low, field->high)) {
            err = what + ": \"" + name + "\" must be a whole number from " + std::to_string(field->low) + " to " + std::to_string(field->high);
            return false;
        }
        int number = (int)value.num;
        if (field->word == WORD_GUN || field->word == WORD_SECOND_GUN) {
            if (weapon_is_place(number)) {
                err = what + ": \"" + name + "\": no weapon " + std::to_string(number);
                return false;
            }
            number = weapon_set_place(number);
        }
        out.changes.push_back({field->word, (u32)(field->negative ? -number : number)});
    }
    return true;
}

// the vehicles of the set this battle is played with
const NewVehicles& vehicles() {
    static const NewVehicles s_none;
    const NewVehicles* of_set = weapon_set_vehicles();
    return of_set ? *of_set : s_none;
}

u32 s_making;           // the number of the vehicle whose type the game is making (GAME 800F6E58)
u32 s_engine_species;   // the species of the vehicle it sounds as, when it is new and says which
VehicleKind s_own;      // of the type that has another's for a moment (vehicle_engine)

bool is_new(u32 number) { return number >= VEHICLES_DISC && number < vehicle_count(); }

// where the address of a new vehicle's type is
u32 type_place(u32 number) { return VEHICLE_TYPES + 4 * (number - VEHICLES_DISC); }

bool has_toy(u32 number) {
    const u32 toys = mem_read32(TOY_RECORDS), count = mem_read32(TOY_COUNT);
    for (u32 i = 0; i < count; i++) {
        const u32 record = toys + i * toy::SIZE;
        if (toy::kind(record) == toy::VEHICLE && toy::number(record) == number) return true;
    }
    return false;
}
} // namespace

bool vehicles_read(const tbmap::Json* list, NewVehicles& out, std::string& err) {
    if (!list) return true;
    if (list->kind != tbmap::Json::OBJ) {
        err = "\"vehicles\" is not an object";
        return false;
    }
    std::map<long, NewVehicle> by_number;
    for (const auto& [key, record] : list->obj) {
        char* end = nullptr;
        const long number = strtol(key.c_str(), &end, 10);
        if (key.empty() || *end || number < (long)VEHICLES_DISC || number >= (long)(VEHICLES_DISC + VEHICLES_NEW)) {
            err = "vehicles: no number " + key;
            return false;
        }
        if (!read_vehicle(record, "vehicles " + key, by_number[number], err)) return false;
    }
    for (auto& [number, vehicle] : by_number) {
        if (number != (long)(VEHICLES_DISC + out.size())) {   // the game goes through all the numbers up to the last
            err = "vehicles " + std::to_string(number) + ": the numbers must follow each other from " + std::to_string(VEHICLES_DISC);
            return false;
        }
        out.push_back(std::move(vehicle));
    }
    return true;
}

bool vehicle_usable(double number, const NewVehicles& fresh) {
    if (number < 0 || number >= (double)(VEHICLES_DISC + fresh.size()) || number != (double)(int)number) return false;
    return number >= VEHICLES_DISC || can_be_like((int)number);
}

u32 vehicle_count() { return VEHICLES_DISC + (u32)vehicles().size(); }

u32 vehicle_like(u32 number) { return is_new(number) ? vehicles()[number - VEHICLES_DISC].like : number; }

u32 vehicle_folder(u32 folder) { return FOLDERS + vehicle_like(folder - FOLDERS); }

u32 vehicle_slot(u32 slot, u32 table) {
    const u32 number = (slot - table) / 4;
    return is_new(number) ? type_place(number) : slot;
}

u32 vehicle_number(u32 type) {
    for (u32 number = VEHICLES_DISC; number < vehicle_count(); number++)
        if (mem_read32(type_place(number)) == type) return number;
    return vehicle_type::number(type);
}

void vehicle_types_clear() {
    for (u32 number = VEHICLES_DISC; number < vehicle_count(); number++) mem_write32(type_place(number), 0);
}

// The type of vehicle `number` is about to be made from this row of VEHICLES.BIN, past the file's end for a new one: the
// row to make it from. A new vehicle's is a copy of the one it is like, with the set's numbers.
u32 vehicle_row_of(u32 number, u32 row) {
    s_making = number;
    if (!is_new(s_making)) return row;
    const NewVehicle& vehicle = vehicles()[s_making - VEHICLES_DISC];
    const auto row_of = [&](u32 number) { return row - (s_making - number) * ROW_BYTES; };
    const u32 row_of_like = row_of(vehicle.like);
    if (vehicle.engine_like >= 0) s_engine_species = mem_read32(row_of((u32)vehicle.engine_like));
    for (u32 word = 0; word < ROW_WORDS; word++) mem_write32(VEHICLE_ROW + 4 * word, mem_read32(row_of_like + 4 * word));
    for (const VehicleChange& change : vehicle.changes) {
        const u32 at = VEHICLE_ROW + 4 * change.word;
        const bool gun = change.word == WORD_GUN || change.word == WORD_SECOND_GUN;
        if (gun && mem_read32(at) == NO_GUN) continue;   // its model has no barrel for one
        mem_write32(at, change.value);
    }
    return VEHICLE_ROW;
}
void vehicle_row_made(CPU* c) { c->r[5] = vehicle_row_of(c->r[4] & 0xFFFFu, c->r[5]); }

// GAME 800F737C (a0 a type) gives it its engine's sound, with how loud and how high it is still and at full speed, by its
// species and its number: for a new vehicle with an engine of another's, by that one's. The end gives it its own again.
static bool has_other_engine() { return is_new(s_making) && vehicles()[s_making - VEHICLES_DISC].engine_like >= 0; }

VehicleKind vehicle_engine_of(const VehicleKind& own) {
    if (!has_other_engine()) return own;
    return {s_engine_species, (u32)vehicles()[s_making - VEHICLES_DISC].engine_like};
}

void vehicle_engine(u32 type) {
    if (!has_other_engine()) return;
    s_own = {vehicle_type::species(type), vehicle_type::number(type)};
    const VehicleKind other = vehicle_engine_of(s_own);
    vehicle_type::species.set(type, other.species);
    vehicle_type::number.set(type, other.number);
}
void vehicle_engine_end(u32 type) {
    if (!has_other_engine()) return;
    vehicle_type::species.set(type, s_own.species);
    vehicle_type::number.set(type, s_own.number);
}

u32 vehicle_toy(u32 number) { return number != s_making && has_toy(s_making) ? s_making : number; }

int vehicle_of_object(u32 object) {
    const u32 pool = mem_read32(VEHICLE_POOL) & RAM_MASK, at = object & RAM_MASK;
    const bool in_pool = pool && at >= pool && at < pool + vehicles_most() * vehicle_size();
    const u32 type = in_pool ? vehicle::type(object) : 0;
    return type ? (int)vehicle_type::number(type) : -1;
}

const VehicleLook* vehicle_look(u32 object) {
    if (vehicles().empty() || vehicle_of_object(object) < 0) return nullptr;
    const u32 number = vehicle_number(vehicle::type(object));
    return is_new(number) ? &vehicles()[number - VEHICLES_DISC].look : nullptr;
}

// SYS 8003F6BC (s2 the marks of the sounds to load, a byte each): the loop over the disc's 84 vehicles is done; what it
// marks for each one in the battle, for the new ones
void vehicle_sounds(CPU* c) {
    const u32 marks = c->r[18];
    for (u32 number = VEHICLES_DISC; number < vehicle_count(); number++) {
        const u32 type = mem_read32(type_place(number)), like = vehicle_like(number);
        if (!type) continue;
        if (vehicle_type::gun_part(type) >= 0) mem_write8(marks + 10, 1);
        const s16 engine = vehicle_type::engine_sound(type);
        if (engine >= 0) mem_write8(marks + (u32)engine, 1);
        if (like == BUS) mem_write8(marks + 18, 1);
        if (like == TANDEM_PLANE) {
            mem_write8(marks + 19, 1);
            mem_write8(marks + 20, 1);
        }
        if (like == MECH_WALKER || like == LIKE_MECH)
            for (u32 step = 12; step < 15; step++) mem_write8(marks + step, 1);
    }
}
