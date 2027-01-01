// toy_facts.cpp - see toy_facts.h
#include "toy_facts.h"
#include "game/battle/memory/game_records.h"
#include "game/data/battle_values.h"
#include "game/data/bundles.h"
#include "game/data/model_texts.h"
#include "game/hud/hud_hd.h"
#include <algorithm>
#include <array>
#include <set>

namespace {

enum Sign : u32 {
    BURNS = 1, FREEZES = 2, EXPLODES = 4, SEEKS = 8, UNSEEN = 16, HEALS = 32, OWN_LASER = 64, STAYS = 128, SHOOTS_BY_ITSELF = 256, NO_VEHICLES = 512,
};

constexpr size_t LEVELS = 3;

struct Facts {
    u32 signs = 0;
    std::array<s32, LEVELS> values{};                // 0: there is nothing to tell
    s32 count = 0;
};

// A record of values/, as the battle reads it from its file
class Record {
public:
    Record(const char* table, u32 number) : bytes_(battle_values::record(table, number)) {}
    template <class T> s32 operator[](Field<T> field) const {
        u32 value = 0;
        for (u32 i = 0; i < sizeof(T); i++) value |= (u32)bytes_[field.offset + i] << (8 * i);
        return (s32)(T)value;
    }

private:
    std::vector<u8> bytes_;
};

// A shot's kind is in the row that comes after all the shots
s32 kind_of_shot(u32 number) {
    static const std::vector<u8> file = battle_values::records("shots");
    return file[battle_values::count("shots") * shot_row::SIZE + 4 * number];
}

// ---------------------------------------------------------------- weapons
struct Hit { s32 damage; u32 signs; };

// Some shots do their harm by those they burst into
Hit hit_of(const Record& weapon) {
    constexpr s32 PUDDLE = 7, SEEKER = 4;            // shot kinds
    constexpr s32 SETS_ALIGHT = 100;                 // who is hit gets half as warm as the shot, and burns from 50 degrees
    constexpr s32 LARGE = 512;                       // from here on the reach of a shot is an explosion's
    const u32 shot_number = (u32)weapon[weapon_row::shot_number];
    const Record shot("shots", shot_number);
    Hit hit{shot[shot_row::damage] * weapon[weapon_row::shots_at_once], 0};
    s32 reach = shot[shot_row::reach];
    if (shot[shot_row::temperature] >= SETS_ALIGHT) hit.signs |= BURNS;
    if (shot[shot_row::temperature] < 0) hit.signs |= FREEZES;
    if (kind_of_shot(shot_number) == SEEKER) hit.signs |= SEEKS;
    if (const s32 number = shot[shot_row::child]; number >= 0) {
        const Record child("shots", (u32)number);
        if (kind_of_shot((u32)number) == PUDDLE) {
            hit.signs |= child[shot_row::temperature] > 0 ? BURNS : FREEZES;
        } else {
            hit.damage += child[shot_row::damage] * shot[shot_row::children];
            reach = std::max(reach, child[shot_row::reach]);
        }
    }
    if (reach >= LARGE && hit.damage) hit.signs |= EXPLODES;
    return hit;
}

Facts facts_of_weapon(u32 number) {
    constexpr s32 STEPS = 25 * 60, NO_END = -1;      // of a minute
    constexpr s32 THROWN = 3, MINE = 8;              // shot kinds
    const Record weapon("weapons", number), shot("shots", (u32)weapon[weapon_row::shot_number]);
    const Hit hit = hit_of(weapon);
    const s32 burst = std::max(1, weapon[weapon_row::burst]);
    const s32 steps = std::max(1, burst * weapon[weapon_row::between_shots] + weapon[weapon_row::between_bursts]);
    const s32 kind = kind_of_shot((u32)weapon[weapon_row::shot_number]);
    const bool is_thrown = kind == THROWN || kind == MINE;   // what it ends by is no range: a fuse, or who treads on it
    const s32 range = is_thrown ? 0 : shot[shot_row::range], a_shot = weapon[weapon_row::ammo_a_shot];
    return {hit.signs, {hit.damage, burst * STEPS / steps, range ? range : weapon[weapon_row::reach]}, a_shot ? weapon[weapon_row::ammunition] / a_shot : NO_END};
}

// ---------------------------------------------------------------- vehicles
// The seats are the parts of its model called "hole_1..." (types_models.cpp)
s32 seats_of(u32 number) {
    constexpr u32 FIRST_FOLDER = 1121;               // battle_models.cpp
    const std::vector<u8> file = model_texts::whole_file(FIRST_FOLDER + number);
    const std::string bytes(file.begin(), file.end()), SEAT = "hole_";
    std::set<char> seats;
    for (size_t at = bytes.find(SEAT); at != std::string::npos; at = bytes.find(SEAT, at + 1)) seats.insert(bytes[at + SEAT.size()]);
    return (s32)seats.size();
}

Facts facts_of_vehicle(u32 number) {
    const Record vehicle("vehicles", number);
    Facts facts{0, {vehicle[vehicle_row::life], vehicle[vehicle_row::speed], 0}, seats_of(number)};
    if (const s32 weapon = vehicle[vehicle_row::weapon]; weapon >= 0) {
        const Hit hit = hit_of(Record("weapons", (u32)weapon));
        facts.values[2] = hit.damage;
        facts.signs |= hit.signs;
    }
    if (vehicle[vehicle_row::sneaks]) facts.signs |= UNSEEN;
    if (!facts.values[1]) facts.signs |= STAYS;
    if (!facts.values[1] && !facts.count) facts.signs |= SHOOTS_BY_ITSELF;
    return facts;
}

// ---------------------------------------------------------------- Buddies
// What a type can do beside its numbers (species_buddies.cpp, unit_ride.cpp)
u32 gifts_of(u32 type) {
    switch (type) {
    case 3: case 41: return HEALS;
    case 5: case 39: return OWN_LASER | NO_VEHICLES;
    default: return 0;
    }
}

Facts facts_of_buddy(u32 type) {
    const Record unit("units", type);
    return {gifts_of(type) | (unit[unit_row::sneaks] ? UNSEEN : 0u), {unit[unit_row::life], unit[unit_row::top_speed], unit[unit_row::blow_damage]}, 0};
}

// ---------------------------------------------------------------- all of them
Facts facts_of(u32 kind, u32 number) {
    switch (kind) {
    case toy::VEHICLE: return facts_of_vehicle(number);
    case toy::WEAPON: return facts_of_weapon(number);
    case toy::BUDDY: return facts_of_buddy(number);
    default: return {};
    }
}

// 1 to 5: where a value stands among the different ones that its kind of toy has
s32 level_of(s32 value, const std::set<s32>& all) {
    constexpr s32 MOST = 5;
    if (value <= 0) return 0;
    const s32 below = (s32)std::distance(all.begin(), all.find(value)), last = std::max(1, (s32)all.size() - 1);
    return 1 + (below * (MOST - 1) + last / 2) / last;
}

}  // namespace

std::string launcher_toy_facts() {
    constexpr u32 KINDS = 4;
    std::vector<std::pair<u32, Facts>> toys;
    std::array<std::array<std::set<s32>, LEVELS>, KINDS> values;
    for (size_t number = 0; number < battle_values::count("toys"); number++) {
        const Record toy("toys", (u32)number);
        const u32 kind = (u32)toy[Field<u32>{0}];
        toys.push_back({kind, facts_of(kind, (u32)toy[Field<u32>{4}])});
        for (size_t i = 0; i < LEVELS; i++)
            if (const s32 value = toys.back().second.values[i]; value > 0) values[kind][i].insert(value);
    }
    std::string line = "TBFACTS 1 ";
    for (size_t number = 0; number < toys.size(); number++) {
        const auto& [kind, facts] = toys[number];
        if (number) line += "|";
        line += std::to_string(facts.signs);
        for (size_t i = 0; i < LEVELS; i++) line += "," + std::to_string(level_of(facts.values[i], values[kind][i]));
        line += "," + std::to_string(facts.count) + "," + std::to_string(hd_better_toy((int)number));
    }
    return line;
}
