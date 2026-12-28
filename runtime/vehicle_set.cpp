// vehicle_set.cpp - vehicles beside the disc's 84: numbers from 84 on, each made from a vehicle of the disc ("like")
// with numbers of its own.
//
// VEHICLES.BIN has a row of 44 numbers a vehicle; for a battle the game makes a type (408 bytes, GAME 800F6E58) from the
// row of each vehicle the battle needs and keeps their addresses in a table of 84 (GAME 800F5D58 reads it, 800F6B44
// fills it). The new ones' addresses are in the port's memory (VEHICLE_TYPES), and their rows are copies made when the
// game asks for them. The game also decides many things by a vehicle's number: the model's folder, where the wheels
// and the guns are, the engine's sound, what the computer does with it. So a new vehicle's type, and each vehicle made
// from it, holds the number of the one it is like; its own number is its place among the types.
//
// With no such vehicle in the battle every hook here leaves the game's values as they are, and the memory too.
#include <cstdlib>
#include <vector>
#include "platform_common.h"
#include "psx.h"
#include "rec.h"
#include "region.h"
#include "settings.h"

namespace {
const u32 ROW_WORDS = 44, ROW_BYTES = 4 * ROW_WORDS;
const u32 FOLDERS = 1121;                                 // BUDDIES.DAT: vehicle n's model is in the folder 1121 + n
const u32 CLASS_VEHICLE = 1;
const u32 TOY_RECORDS = ra(0x800BC32Cu), TOY_COUNT = ra(0x800BC328u), TOY_BYTES = 24;   // +4 class, +8 index in the class
const u32 LIKE_LAST = 77, LIKE_MECH = 83;                 // 78 to 82 are the missions': their code looks for their numbers

struct Change { u32 word; u32 value; };
struct Vehicle { u32 like; std::vector<Change> changes; };

// TB_VEHICLES="like,word=value,word=value;like,...": the vehicles 84, 85 and on for one run
std::vector<Vehicle> read_vehicles() {
    std::vector<Vehicle> out;
    const char* p = getenv("TB_VEHICLES");
    while (p && *p && out.size() < VEHICLES_NEW) {
        char* end;
        Vehicle v{(u32)strtoul(p, &end, 10), {}};
        bool ok = end != p && (v.like <= LIKE_LAST || v.like == LIKE_MECH);
        for (p = end; ok && *p == ','; p = end) {
            const u32 word = (u32)strtoul(++p, &end, 10);
            ok = end != p && *end == '=' && word < ROW_WORDS;
            if (!ok) break;
            p = end + 1;
            const u32 value = (u32)strtol(p, &end, 10);
            ok = end != p;
            v.changes.push_back({word, value});
        }
        if (!ok || (*p && *p != ';')) {
            plog("vehicles: TB_VEHICLES not used: cannot read \"%s\"\n", p);
            return {};
        }
        if (*p) p++;
        out.push_back(v);
    }
    if (!out.empty()) plog("vehicles: %u new, from number %u\n", (u32)out.size(), VEHICLES_DISC);
    return out;
}

// the battle's: in Offline Battle alone, as TB_WEAPONS
const std::vector<Vehicle>& vehicles() {
    static const std::vector<Vehicle> s_vehicles = read_vehicles(), s_none;
    return g_quick.on && !netplay_active() ? s_vehicles : s_none;
}

u32 s_making;   // the number of the vehicle whose type the game is making (GAME 800F6E58)

bool has_toy(u32 number) {
    const u32 toys = mem_read32(TOY_RECORDS), count = mem_read32(TOY_COUNT);
    for (u32 i = 0; i < count; i++)
        if (mem_read32(toys + i * TOY_BYTES + 4) == CLASS_VEHICLE && mem_read32(toys + i * TOY_BYTES + 8) == number) return true;
    return false;
}
} // namespace

u32 vehicle_count() { return VEHICLES_DISC + (u32)vehicles().size(); }

u32 vehicle_like(u32 number) {
    return number >= VEHICLES_DISC && number < vehicle_count() ? vehicles()[number - VEHICLES_DISC].like : number;
}

u32 vehicle_folder(u32 folder) { return FOLDERS + vehicle_like(folder - FOLDERS); }

u32 vehicle_slot(u32 slot, u32 table) {
    const u32 number = (slot - table) / 4;
    return number >= VEHICLES_DISC && number < vehicle_count() ? VEHICLE_TYPES + 4 * (number - VEHICLES_DISC) : slot;
}

u32 vehicle_number(u32 type) {
    for (u32 n = VEHICLES_DISC; n < vehicle_count(); n++)
        if (mem_read32(VEHICLE_TYPES + 4 * (n - VEHICLES_DISC)) == type) return n;
    return mem_read32(type + 300);
}

void vehicle_types_clear() {
    for (u32 n = VEHICLES_DISC; n < vehicle_count(); n++) mem_write32(VEHICLE_TYPES + 4 * (n - VEHICLES_DISC), 0);
}

// GAME 800F6E58 (a0 the number, a1 its row in VEHICLES.BIN, past the file's end for a new one)
void vehicle_row(CPU* c) {
    s_making = c->r[4] & 0xFFFFu;
    const u32 like = vehicle_like(s_making);
    if (like == s_making) return;
    const u32 from = c->r[5] - (s_making - like) * ROW_BYTES;
    for (u32 w = 0; w < ROW_WORDS; w++) mem_write32(VEHICLE_ROW + 4 * w, mem_read32(from + 4 * w));
    for (const Change& ch : vehicles()[s_making - VEHICLES_DISC].changes) mem_write32(VEHICLE_ROW + 4 * ch.word, ch.value);
    c->r[5] = VEHICLE_ROW;
}

u32 vehicle_toy(u32 number) { return number != s_making && has_toy(s_making) ? s_making : number; }

// SYS 8003F6BC (s2 the marks of the sounds to load): the loop over the disc's 84 vehicles is done; what it marks for
// each one in the battle, for the new ones
void vehicle_sounds(CPU* c) {
    const u32 marks = c->r[18];
    for (u32 n = VEHICLES_DISC; n < vehicle_count(); n++) {
        const u32 type = mem_read32(VEHICLE_TYPES + 4 * (n - VEHICLES_DISC)), like = vehicle_like(n);
        if (!type) continue;
        if ((s16)mem_read16(type + 192) >= 0) mem_write8(marks + 10, 1);
        const s16 engine = (s16)mem_read16(type + 256);
        if (engine >= 0) mem_write8(marks + (u32)engine, 1);
        if (like == 73) mem_write8(marks + 18, 1);
        if (like == 74) { mem_write8(marks + 19, 1); mem_write8(marks + 20, 1); }
        if (like == 26 || like == 83) for (u32 i = 12; i < 15; i++) mem_write8(marks + i, 1);
    }
}
