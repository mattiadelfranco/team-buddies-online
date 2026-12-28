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
#include "game_records.h"
#include "rec.h"
#include "region.h"
#include "tbmap.h"
#include "weapon_set.h"

namespace {
const u32 ROW_WORDS = 44, ROW_BYTES = 4 * ROW_WORDS;
const u32 FOLDERS = 1121;                                 // BUDDIES.DAT: vehicle n's model is in the folder 1121 + n
const u32 TOY_RECORDS = ra(0x800BC32Cu), TOY_COUNT = ra(0x800BC328u);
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
    if (!like || !whole_in(*like, 0, LIKE_MECH) || !can_be_like((int)like->num)) {
        err = what + ": needs \"like\", a vehicle of the game's from 0 to 77, or 83";
        return false;
    }
    out.like = (u32)like->num;
    for (const auto& [name, value] : record.obj) {
        if (name == "like") continue;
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

u32 s_making;   // the number of the vehicle whose type the game is making (GAME 800F6E58)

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

// GAME 800F6E58 (a0 the number, a1 its row in VEHICLES.BIN, past the file's end for a new one) makes a type: a new
// vehicle's row is a copy of the one it is like, with the set's numbers.
void vehicle_row(CPU* c) {
    s_making = c->r[4] & 0xFFFFu;
    if (!is_new(s_making)) return;
    const u32 row = c->r[5];
    const u32 row_of_like = row - (s_making - vehicle_like(s_making)) * ROW_BYTES;
    for (u32 word = 0; word < ROW_WORDS; word++) mem_write32(VEHICLE_ROW + 4 * word, mem_read32(row_of_like + 4 * word));
    for (const VehicleChange& change : vehicles()[s_making - VEHICLES_DISC].changes) {
        const u32 at = VEHICLE_ROW + 4 * change.word;
        const bool gun = change.word == WORD_GUN || change.word == WORD_SECOND_GUN;
        if (gun && mem_read32(at) == NO_GUN) continue;   // its model has no barrel for one
        mem_write32(at, change.value);
    }
    c->r[5] = VEHICLE_ROW;
}

u32 vehicle_toy(u32 number) { return number != s_making && has_toy(s_making) ? s_making : number; }

// SYS 8003F6BC (s2 the marks of the sounds to load, a byte each): the loop over the disc's 84 vehicles is done; what it
// marks for each one in the battle, for the new ones
void vehicle_sounds(CPU* c) {
    const u32 marks = c->r[18];
    for (u32 number = VEHICLES_DISC; number < vehicle_count(); number++) {
        const u32 type = mem_read32(type_place(number)), like = vehicle_like(number);
        if (!type) continue;
        if (vehicle_type::shot_sound(type) >= 0) mem_write8(marks + 10, 1);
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
