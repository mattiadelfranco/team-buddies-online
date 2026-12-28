// weapon_set.cpp - a weapon set (weapon_set.h): the numbers of WEAPONS.BIN and PROJECTILES.BIN that a .tbweapons file
// changes, given to the game when it reads a weapon's or a shot's record for a battle.
//
// The game keeps both files as records of 32-bit numbers (25 a weapon, 27 a shot and a class word after the last
// shot) and turns the ones a battle needs into its own structures (GAME 801044B4, 80107588). The set names the numbers
// it changes; the record the game reads is then a copy with them, in the port's memory. Nothing of the disc is in a set.
#include "weapon_set.h"
#include "game/battle/memory/game_records.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <mutex>
#include "game/platform/platform_common.h"
#include "game/recompiled/rec.h"
#include "game/recompiled/region.h"
#include "shared/settings.h"
#include "shared/tbmap.h"
#include "game/battle/models/types.h"
#include "game/battle/vehicles/vehicle_set.h"

namespace {

const int WEAPONS = 89, SHOTS = 82, WEAPON_WORDS = 25, SHOT_WORDS = 27, CLASS = SHOT_WORDS;   // CLASS: the shot's class word
// not numbers of the record: the weapon whose sounds this one has (weapon_set_sound), and two things the game decides by
// the weapon's number when it makes it for a battle (weapon_set_weapon_end)
const int SOUND = -2, LASTING = -3, UPGRADED = -4, THROWN = -5;   // THROWN: weapon_set_thrown
// and of a shot: the shots whose effects it has, which the game picks by the shot's number (weapon_set_effect)
const int TRAIL = -6, LAUNCH = -7, END = -8;
// and the folder of the game's files a weapon looks like (weapon_set_weapon)
const int FOLDER = -9, FOLDERS = 62;
// A new weapon, shot or toy, one that takes no place of the game's: its number in a set is past the game's last, and it
// is kept at a place the game's tables have and no battle of the disc uses. LIKE: the game's one its record starts as.
const int NEW = tbmap::NEW_TOYS, LIKE = -10;
// and of a shot: the game's shot whose model it is drawn as while it flies (weapon_set_trail)
const int MODEL = -11;
const int k_new_weapons[NEW] = {29, 34, 35, 47}, k_new_shots[NEW] = {35, 44, 45, 71};
const int k_new_toys[NEW] = {tbmap::toy_place(180), tbmap::toy_place(181), tbmap::toy_place(182), tbmap::toy_place(183)};
// the place of number `id` of a set (`count` of the game's, then the new ones), -1: one of the new ones' places, not a number
int place_of(int id, int count, const int* fresh) {
    for (int i = 0; i < NEW; i++) if (id == fresh[i]) return -1;
    return id < count ? id : fresh[id - count];
}
const u32 MAX_SET_BYTES = 1u << 20;

struct Field { const char* name; int word, low, high; };
// a weapon's record; the names are those of docs/TBWEAPONS_FORMAT.md
const Field k_weapon[] = {
    {"start_ammo", 1, 0, 9999},          {"ammo_per_shot", 2, 0, 9999},      {"ticks_between_shots", 3, 0, 2000},
    {"pause_after_burst", 4, 0, 2000},   {"spread", 5, 0, 4096},             {"shots_per_burst", 7, 0, 1000},
    {"ai_range", 8, 0, 32767},           {"launch_speed", 9, 0, 32767},      {"launch_elevation", 10, -4096, 4096},
    {"shot", 11, 0, SHOTS + NEW - 1},          {"lock_min_distance", 14, 0, 32767}, {"lock_max_distance", 15, 0, 32767},
    {"shots_per_trigger", 20, 1, 16},    {"fire_on_release", 21, 0, 1},      {"recoil", 22, 0, 511},
    {"ai_value", 23, 0, 32767},          {"ai_distance", 24, 0, 32767},      {"sounds_like", SOUND, 0, WEAPONS - 1},
    {"lasting_sound", LASTING, 0, 1},    {"upgraded", UPGRADED, 0, 1},
    {"thrown", THROWN, 0, 1},
    {"model_folder", FOLDER, 0, FOLDERS - 1},
    {"like", LIKE, 0, WEAPONS - 1},
};
// a shot's record
const Field k_shot[] = {
    {"class", CLASS, 1, 7},              {"acceleration", 1, -32768, 32767}, {"gravity", 3, -32768, 32767},
    // "homing_turn" and "homing_speed" are the first names of these two words, which say the opposite of what the game
    // does with them (shots_flight.cpp: speed_loss, bend); the sets written with them stay as they are
    {"seek_slowdown", 4, 0, 32767},      {"seek_turn", 5, 0, 32767},
    {"homing_turn", 4, 0, 32767},        {"homing_speed", 5, 0, 32767},      {"bounce", 7, 0, 32767},
    {"damage", 8, 0, 255},               {"fuse_ticks", 9, -30, 32767},      {"blast_radius", 10, 0, 32767},
    {"range", 11, 0, 32767},             {"seek_distance", 12, 0, 32767},    {"seek_cone", 13, 0, 4096},
    {"retarget_ticks", 14, 0, 32767},    {"max_speed", 17, 0, 32767},        {"temperature", 22, -32768, 32767},
    {"knockback", 24, 0, 511},           {"child_shot", 25, 0, SHOTS + NEW - 1},   {"child_count", -1, 0, 8},
    {"trail_like", TRAIL, 0, SHOTS - 1}, {"launch_effect_like", LAUNCH, 0, SHOTS - 1}, {"end_effect_like", END, 0, SHOTS - 1},
    {"like", LIKE, 0, SHOTS - 1},     {"model_like", MODEL, 0, SHOTS - 1},
};

struct Change { int word; s32 value; };   // word -1: a shot's count of children (the high half of word 25); SOUND
using Changes = std::map<int, std::vector<Change>>;
Changes s_weapons, s_shots;               // the set of the settings
Changes s_level_weapons, s_level_shots;   // the set of the level that is picked
bool s_level;                             // that level has one
Changes s_session_weapons, s_session_shots;   // the set of the online session: the host's
// A toy, what a crate makes, as the set has it: the weapon or the vehicle it is (-1: the game's), its picture among the
// game's toy pictures (-1: the game's), its name in the game's three languages (empty: the game's)
struct Toy {
    int weapon = -1, vehicle = -1, icon = -1;
    std::string name[3];
    bool fresh = false;         // a new toy
    std::vector<u32> picture;   // "icon_png": its own picture for the HD look, ICON_SIDE squared, colours times alpha; empty none
    Powerup powerup;            // it gives this one of the set's power-ups, no weapon
    int like = -1;              // and has the picture of this toy, one of the game's power-ups
};
const int ICON_SIDE = 64;
const size_t ICON_BYTES = 16 * 1024;
using Toys = std::map<int, Toy>;
const int TOYS = 180, NAME_LETTERS = 28;   // a name's 32 bytes in the game: "_C", the name, a line's end, a zero
Toys s_toys, s_level_toys, s_session_toys;   // of the three sets
const u32 CLASS_VEHICLE = toy::VEHICLE, CLASS_WEAPON = toy::WEAPON;   // what a toy is
struct Icons { int first, last; };               // the game's toy pictures: of its vehicles, of its weapons
const Icons k_vehicle_icons = {8, 35}, k_weapon_icons = {36, 62};
NewVehicles s_vehicles, s_level_vehicles, s_session_vehicles;   // "vehicles" of the three sets (vehicle_set.cpp)
// "hd_colors", "hd_models" and "hd_textured" of a weapon: what the HD look draws of it (WeaponLook)
using Colors = std::map<int, WeaponLook>;
const size_t COLORS = 32, MODELS = 8, MODEL_BYTES = 192 * 1024;
Colors s_colors, s_level_colors, s_session_colors;   // of the three sets
bool s_on, s_session_on;                  // there is a set of the settings, of the online session
// "crates": what each pile builds, from red crates and with a mega one among them: the six of the game's pads, then the
// six that only a pad of 3 x 3 squares has (big_pad.cpp); a toy's place in the game's table, -1 what the map's own build
const size_t PILES = 6, BIG_PILES = 6;
struct Crates {
    bool on = false;
    int toys[PILES + BIG_PILES][2] = {};
};
Crates s_crates, s_session_crates;
bool s_crates_picked;                     // the battle to come is played with them
std::vector<u8> s_numbers;                // the weapons.json of the set of the settings, for an online session
std::mutex s_host_mtx;                    // the waiting room's thread reads s_host
HostSet s_host;                           // the same with what the room has to know of it
std::string s_name;

} // namespace
long weapon_color(const std::string& text) {
    if (text.size() != 6 || text.find_first_not_of("0123456789abcdefABCDEF") != std::string::npos) return -1;
    return strtol(text.c_str(), nullptr, 16);
}

namespace {
bool read_colors(const tbmap::Json& v, const std::string& of, std::vector<std::pair<u32, u32>>& out, std::string& err) {
    bool ok = v.kind == tbmap::Json::OBJ && v.obj.size() <= COLORS;
    if (ok) for (const auto& [from, to] : v.obj) {
        const long a = weapon_color(from), b = to.kind == tbmap::Json::STR ? weapon_color(to.str) : -1;
        if (a < 0 || b < 0) { ok = false; break; }
        out.push_back({(u32)a, (u32)b});
    }
    if (!ok) err = of + ": \"hd_colors\" must be up to " + std::to_string(COLORS) + " colours, each \"RRGGBB\": \"RRGGBB\"";
    return ok;
}

// the bytes base64 text stands for; false: not base64
bool base64(const std::string& text, std::vector<u8>& out) {
    static const std::string k_digits = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    size_t n = text.size();
    while (n && text[n - 1] == '=') n--;
    if (text.size() % 4 || text.size() - n > 2) return false;
    u32 bits = 0;
    int have = 0;
    for (size_t i = 0; i < n; i++) {
        const size_t d = k_digits.find(text[i]);
        if (d == std::string::npos) return false;
        bits = bits << 6 | (u32)d;
        if ((have += 6) >= 8) out.push_back((u8)(bits >> (have -= 8)));
    }
    return true;
}

u64 key_of(const std::vector<u8>& bytes) { // FNV-1a
    u64 key = 14695981039346656037ull;
    for (const u8 b : bytes) key = (key ^ b) * 1099511628211ull;
    return key;
}

// "hd_models" and "hd_textured": by the hash of the game's mesh (eight hex digits), a drawing as base64. hd_arms.cpp and
// hd_textured.cpp read the drawing.
} // namespace
bool weapon_models_read(const tbmap::Json& v, const std::string& of, const char* field, std::map<u32, WeaponModel>& out, std::string& err) {
    bool ok = v.kind == tbmap::Json::OBJ && v.obj.size() <= MODELS;
    if (ok) for (const auto& [hash, drawing] : v.obj) {
        std::vector<u8> bytes;
        if (hash.size() != 8 || hash.find_first_not_of("0123456789abcdefABCDEF") != std::string::npos || drawing.kind != tbmap::Json::STR ||
            drawing.str.size() > MODEL_BYTES * 4 / 3 + 4 || !base64(drawing.str, bytes) || bytes.empty() || bytes.size() > MODEL_BYTES) { ok = false; break; }
        const u64 key = key_of(bytes);
        out[(u32)strtoul(hash.c_str(), nullptr, 16)] = {std::move(bytes), key};
    }
    if (!ok) err = of + ": \"" + field + "\" must be up to " + std::to_string(MODELS) + " drawings of at most " + std::to_string(MODEL_BYTES / 1024) + " KB, each \"a mesh's hash\": \"base64\"";
    return ok;
}

namespace {
bool read_records(const tbmap::Json* list, const Field* fields, size_t count, int records, const int* fresh, const char* what,
                  Changes& out, std::string& err, Colors* colors = nullptr) {
    if (!list) return true;
    if (list->kind != tbmap::Json::OBJ) { err = std::string("\"") + what + "\" is not an object"; return false; }
    for (const auto& [key, rec] : list->obj) {
        char* end = nullptr;
        const long id = strtol(key.c_str(), &end, 10);
        const int at = key.empty() || *end || id < 0 || id >= records + NEW ? -1 : place_of((int)id, records, fresh);
        if (at < 0) { err = std::string(what) + ": no number " + key; return false; }
        if (rec.kind != tbmap::Json::OBJ) { err = std::string(what) + " " + key + " is not an object"; return false; }
        if ((id >= records) != (rec.get("like") != nullptr)) {
            err = std::string(what) + " " + key + (id >= records ? ": a new one needs \"like\"" : ": \"like\" is for a new one, from " + std::to_string(records));
            return false;
        }
        out[at];   // a new one with "like" alone is one too
        for (const auto& [name, v] : rec.obj) {
            if (colors && name == "hd_colors") {
                if (!read_colors(v, std::string(what) + " " + key, (*colors)[at].colors, err)) return false;
                continue;
            }
            if (colors && name == "hd_models") {
                if (!weapon_models_read(v, std::string(what) + " " + key, "hd_models", (*colors)[at].models, err)) return false;
                continue;
            }
            if (colors && name == "hd_textured") {
                if (!weapon_models_read(v, std::string(what) + " " + key, "hd_textured", (*colors)[at].textured, err)) return false;
                continue;
            }
            const Field* f = nullptr;
            for (size_t i = 0; i < count; i++) if (name == fields[i].name) f = &fields[i];
            if (!f) { err = std::string(what) + " " + key + ": no field \"" + name + "\""; return false; }
            if (v.kind != tbmap::Json::NUM || v.num != (double)(long)v.num || v.num < f->low || v.num > f->high) {
                err = std::string(what) + " " + key + ": \"" + name + "\" must be a whole number from " + std::to_string(f->low) +
                      " to " + std::to_string(f->high);
                return false;
            }
            // a number that names a shot: its place
            const bool shot = fresh == k_new_shots ? f->word == 25 : f->word == 11;
            out[at].push_back({f->word, shot ? place_of((int)v.num, SHOTS, k_new_shots) : (s32)v.num});
            if (out[at].back().value < 0 && shot) { err = std::string(what) + " " + key + ": \"" + name + "\": no shot " + std::to_string((long)v.num); return false; }
        }
    }
    return true;
}

// a shot that frees others must not, through them, free itself: the game would never stop making shots
bool children_end(const Changes& shots, std::string& err) {
    std::map<int, int> child;
    for (const auto& [id, changes] : shots)
        for (const Change& c : changes) if (c.word == 25) child[id] = c.value;
    for (const auto& [id, to] : child) {
        int at = to;
        for (int steps = 0; child.count(at); steps++) {
            if (at == id || steps > SHOTS) { err = "shots " + std::to_string(id) + ": its children come back to it"; return false; }
            at = child[at];
        }
    }
    return true;
}

// "icon_png" of a toy: a PNG as base64 into the pixels the HD look draws (vec_image wants colours times alpha)
bool read_picture(const tbmap::Json& v, std::vector<u32>& out) {
    std::vector<u8> png;
    tbmap::Image img;
    if (v.kind != tbmap::Json::STR || v.str.size() > ICON_BYTES * 4 / 3 + 4 || !base64(v.str, png) || png.size() > ICON_BYTES ||
        !tbmap::png_read(png.data(), png.size(), img, ICON_SIDE) || img.w != ICON_SIDE || img.h != ICON_SIDE)
        return false;
    for (u32& colour : img.rgba) {
        const u32 alpha = colour >> 24;
        u32 scaled = alpha << 24;
        for (int shift = 0; shift < 24; shift += 8) scaled |= ((colour >> shift & 255) * alpha + 127) / 255 << shift;
        colour = scaled;
    }
    out = std::move(img.rgba);
    return true;
}

// the game's toys that are power-ups; 82 is a weapon, 84 the rubbish of a mission
bool powerup_toy(int id) { return id >= 62 && id <= 83 && id != 82; }

// "toys": the toys a set changes: a weapon toy of the game's to another weapon, a vehicle's to another vehicle
// (weapon_set_toys), or new ones; any toy can give one of the set's power-ups. `vehicles`, `powerups`: the set's own.
bool read_toys(const tbmap::Json* list, const NewVehicles& vehicles, const std::map<int, Powerup>& powerups, Toys& out, std::string& err) {
    if (!list) return true;
    if (list->kind != tbmap::Json::OBJ) { err = "\"toys\" is not an object"; return false; }
    static const char* const k_names[3] = {"name_en", "name_it", "name_es"};
    for (const auto& [key, rec] : list->obj) {
        char* end = nullptr;
        const long id = strtol(key.c_str(), &end, 10);
        const int at = key.empty() || *end || id < 0 || id >= TOYS + NEW ? -1 : place_of((int)id, TOYS, k_new_toys);
        if (at < 0) { err = "toys: no number " + key; return false; }
        if (rec.kind != tbmap::Json::OBJ) { err = "toys " + key + " is not an object"; return false; }
        Toy toy;
        toy.fresh = id >= TOYS;
        for (const auto& [name, v] : rec.obj) {
            const bool whole = v.kind == tbmap::Json::NUM && v.num == (double)(long)v.num;
            int lang = -1;
            for (int i = 0; i < 3; i++) if (name == k_names[i]) lang = i;
            if (name == "weapon") {
                toy.weapon = !whole || v.num < 0 || v.num >= WEAPONS + NEW ? -1 : place_of((int)v.num, WEAPONS, k_new_weapons);
                if (toy.weapon < 0) { err = "toys " + key + ": \"weapon\" must be a weapon's number, from 0 to 92"; return false; }
            } else if (name == "vehicle") {
                if (!whole || !vehicle_usable(v.num, vehicles)) { err = "toys " + key + ": \"vehicle\" must be a vehicle's number, from 0 to 77, 83, or one of the set's"; return false; }
                toy.vehicle = (int)v.num;
            } else if (name == "powerup") {
                const auto p = whole ? powerups.find((int)v.num) : powerups.end();
                if (p == powerups.end()) { err = "toys " + key + ": \"powerup\" is not one of \"powerups\""; return false; }
                toy.powerup = p->second;
            } else if (name == "like") {
                if (!whole || !powerup_toy((int)v.num)) { err = "toys " + key + ": \"like\" must be one of the game's power-up toys, 62 to 81 or 83"; return false; }
                toy.like = (int)v.num;
            } else if (name == "icon") {
                const Icons& icons = rec.get("vehicle") ? k_vehicle_icons : k_weapon_icons;
                if (!whole || v.num < icons.first || v.num > icons.last) {
                    err = "toys " + key + ": \"icon\" must be a whole number from " + std::to_string(icons.first) + " to " + std::to_string(icons.last);
                    return false;
                }
                toy.icon = (int)v.num;
            } else if (name == "icon_png") {
                if (!read_picture(v, toy.picture)) { err = "toys " + key + ": \"icon_png\" must be a PNG of 64 x 64 pixels, at most 16 KB, as base64"; return false; }
            } else if (lang >= 0) {
                bool ok = v.kind == tbmap::Json::STR && !v.str.empty() && v.str.size() <= (size_t)NAME_LETTERS;
                for (const char ch : v.str) if (ch < 32 || ch > 126) ok = false;
                if (!ok) { err = "toys " + key + ": \"" + name + "\" must be 1 to 28 plain letters, digits or signs"; return false; }
                toy.name[lang] = v.str;
            } else { err = "toys " + key + ": no field \"" + name + "\""; return false; }
        }
        const bool gives = !toy.powerup.empty();
        const int kinds = (toy.weapon >= 0) + (toy.vehicle >= 0) + gives;
        if (kinds > 1) { err = "toys " + key + ": it is one of \"weapon\", \"vehicle\" and \"powerup\", not two"; return false; }
        if (toy.fresh && (kinds == 0 || toy.name[0].empty())) {
            err = "toys " + key + ": a new toy needs \"weapon\", \"vehicle\" or \"powerup\", and \"name_en\"";
            return false;
        }
        if (gives && toy.icon >= 0) { err = "toys " + key + ": with \"powerup\" it has no \"icon\""; return false; }
        if (gives && toy.like < 0 && !powerup_toy(at)) { err = "toys " + key + ": with \"powerup\" it needs \"like\""; return false; }
        if (!gives && toy.like >= 0) { err = "toys " + key + ": \"like\" goes with \"powerup\""; return false; }
        out[at] = toy;
    }
    return true;
}

// "crates": six pairs, or twelve with those of the bigger pads, as a level's (docs/TBMAP_FORMAT.md)
bool read_crates(const tbmap::Json* list, const Toys& toys, Crates& out, std::string& err) {
    if (!list) return true;
    const size_t piles = list->kind == tbmap::Json::ARR ? list->arr.size() : 0;
    bool ok = piles == PILES || piles == PILES + BIG_PILES;
    for (auto& pair : out.toys) pair[0] = pair[1] = -1;
    for (size_t pile = 0; ok && pile < piles; pile++) {
        const tbmap::Json& pair = list->arr[pile];
        ok = pair.kind == tbmap::Json::ARR && pair.arr.size() == 2;
        for (size_t mega = 0; ok && mega < 2; mega++) {
            const tbmap::Json& id = pair.arr[mega];
            ok = id.kind == tbmap::Json::NUM && id.num == (double)(int)id.num && id.num >= -1 && id.num < TOYS + NEW;
            if (!ok) break;
            const int at = id.num < 0 ? -1 : place_of((int)id.num, TOYS, k_new_toys);
            ok = id.num < 0 || (at >= 0 && (id.num < TOYS || toys.count(at)));
            out.toys[pile][mega] = at;
        }
    }
    out.on = ok;
    if (!ok) err = "\"crates\" must be 6 or 12 pairs of toys [red, mega]: the game's, 0 to 179, the set's new ones, or -1 for the map's";
    return ok;
}

// weapons.json: the numbers a set changes
bool read_numbers(const std::vector<u8>& numbers, Changes& weapons, Changes& shots, std::string& err, Toys* toys = nullptr,
                  Colors* colors = nullptr, NewVehicles* vehicles = nullptr, Crates* crates = nullptr) {
    Crates no_crates;
    if (!crates) crates = &no_crates;
    Toys none;
    Colors plain;
    NewVehicles no_vehicles;
    if (!toys) toys = &none;
    if (!colors) colors = &plain;
    if (!vehicles) vehicles = &no_vehicles;
    tbmap::Json w;
    if (!tbmap::json_read(std::string(numbers.begin(), numbers.end()), w) || w.kind != tbmap::Json::OBJ) { err = "weapons.json is not JSON"; return false; }
    std::map<int, Powerup> powerups;
    return powerups_read(w.get("powerups"), powerups, err) &&
           read_records(w.get("weapons"), k_weapon, sizeof k_weapon / sizeof k_weapon[0], WEAPONS, k_new_weapons, "weapons", weapons, err, colors) &&
           read_records(w.get("shots"), k_shot, sizeof k_shot / sizeof k_shot[0], SHOTS, k_new_shots, "shots", shots, err) && children_end(shots, err) &&
           vehicles_read(w.get("vehicles"), *vehicles, err) && read_toys(w.get("toys"), *vehicles, powerups, *toys, err) &&
           read_crates(w.get("crates"), *toys, *crates, err);
}

bool read_set(const std::vector<u8>& bytes, Changes& weapons, Changes& shots, std::string& name, std::string& err,
              std::vector<u8>* kept = nullptr, Toys* toys = nullptr, Colors* colors = nullptr, NewVehicles* vehicles = nullptr) {
    if (bytes.size() > MAX_SET_BYTES) { err = "larger than 1 MB"; return false; }
    std::vector<std::pair<std::string, std::vector<u8>>> files;
    if (!tbmap::unzip(bytes, files, err)) return false;
    const std::vector<u8>* manifest = nullptr;
    const std::vector<u8>* numbers = nullptr;
    for (const auto& f : files) {
        if (f.first == "manifest.json") manifest = &f.second;
        if (f.first == "weapons.json") numbers = &f.second;
    }
    if (!manifest || !numbers) { err = "no manifest.json or no weapons.json"; return false; }
    tbmap::Json m;
    if (!tbmap::json_read(std::string(manifest->begin(), manifest->end()), m) || m.kind != tbmap::Json::OBJ) { err = "manifest.json is not JSON"; return false; }
    const tbmap::Json* format = m.get("format");
    if (!format || format->kind != tbmap::Json::NUM || format->num != 1) { err = "a format this version does not read"; return false; }
    if (const tbmap::Json* n = m.get("name"); n && n->kind == tbmap::Json::STR) name = n->str.substr(0, 64);
    if (kept) *kept = *numbers;
    return read_numbers(*numbers, weapons, shots, err, toys, colors, vehicles);
}

// the record at `from` (words of 4 bytes) as the set has it, at `to`
void changed(u32 from, u32 to, int words, const std::vector<Change>& changes) {
    for (int i = 0; i < words; i++) mem_write32(to + 4 * (u32)i, mem_read32(from + 4 * (u32)i));
    for (const Change& c : changes) {
        if (c.word == 25) mem_write32(to + 100, (mem_read32(to + 100) & 0xFFFF0000u) | (u32)c.value);
        else if (c.word == -1) mem_write32(to + 100, (mem_read32(to + 100) & 0xFFFFu) | (u32)c.value << 16);
        else if (c.word >= 0 && c.word < words) mem_write32(to + 4 * (u32)c.word, (u32)c.value);
    }
}

} // namespace

bool weapon_set_check(const std::vector<u8>& bytes, std::string& err) {
    Changes weapons, shots;
    std::string name;
    return read_set(bytes, weapons, shots, name, err);
}

// ---------------------------------------------------------------- several sets at once
// The settings can name more than one set (the launcher's Weapons page turns each weapon on by itself): they become one,
// as if written in one weapons.json. The new weapons, shots, toys and vehicles of each file (89, 82, 180 and 84 on) get the
// next free numbers in the order of the list, and what names them follows; a number of the game's that two files change has the
// later file's fields over the earlier one's.
namespace {
// JSON text of a value; an object's keys in the order of the map, so the same sets give the same bytes on every machine
void json_text(const tbmap::Json& v, std::string& out) {
    switch (v.kind) {
    case tbmap::Json::NUL: out += "null"; break;
    case tbmap::Json::BOOL: out += v.b ? "true" : "false"; break;
    case tbmap::Json::NUM: {
        char text[40];
        if (v.num == (double)(long long)v.num) snprintf(text, sizeof text, "%lld", (long long)v.num);
        else snprintf(text, sizeof text, "%.17g", v.num);
        out += text;
        break;
    }
    case tbmap::Json::STR:
        out += '"';
        for (const char ch : v.str) {
            if (ch == '"' || ch == '\\') { out += '\\'; out += ch; }
            else if ((unsigned char)ch < 32) { char text[8]; snprintf(text, sizeof text, "\\u%04x", ch); out += text; }
            else out += ch;
        }
        out += '"';
        break;
    case tbmap::Json::ARR:
        out += '[';
        for (size_t i = 0; i < v.arr.size(); i++) { if (i) out += ','; json_text(v.arr[i], out); }
        out += ']';
        break;
    case tbmap::Json::OBJ: {
        out += '{';
        bool first = true;
        for (const auto& [key, value] : v.obj) {
            if (!first) out += ',';
            first = false;
            json_text(tbmap::Json{tbmap::Json::STR, 0, false, key, {}, {}}, out);
            out += ':';
            json_text(value, out);
        }
        out += '}';
        break;
    }
    }
}

// what each new number of one kind of a file's records becomes in the set of them all
using Renumbered = std::map<int, int>;
// a field that names a record of another kind, or of its own: a weapon's "shot", a toy's "vehicle"
struct Naming { const char* field; const Renumbered& renumbered; };

// One kind of record ("weapons", "shots", "toys" or "vehicles") of a file into the set of them all. `first_new`: the first
// number that is a new one of this kind; `most`: how many new ones a battle has room for; `taken`: how many the files
// before took. False: the file has more new ones than are left.
bool merge_kind(const tbmap::Json& file, const char* kind, int first_new, int most, int& taken, Renumbered& renumbered) {
    const tbmap::Json* records = file.get(kind);
    if (!records || records->kind != tbmap::Json::OBJ) return true;
    std::vector<int> fresh;
    for (const auto& [key, record] : records->obj)
        if (const int number = atoi(key.c_str()); number >= first_new) fresh.push_back(number);
    std::sort(fresh.begin(), fresh.end());   // the map has "100" before "89": numbers in their own order
    if (taken + (int)fresh.size() > most) return false;
    for (const int number : fresh) renumbered[number] = first_new + taken++;
    return true;
}
void merge_records(const tbmap::Json& file, const char* kind, const Renumbered& renumbered, const std::vector<Naming>& namings, tbmap::Json& all) {
    const tbmap::Json* records = file.get(kind);
    if (!records || records->kind != tbmap::Json::OBJ) return;
    tbmap::Json& into = all.obj[kind];
    into.kind = tbmap::Json::OBJ;
    for (const auto& [key, record] : records->obj) {
        const auto own = renumbered.find(atoi(key.c_str()));
        tbmap::Json& merged = into.obj[own != renumbered.end() ? std::to_string(own->second) : key];
        if (record.kind != tbmap::Json::OBJ) { merged = record; continue; }   // refused later, with its reason
        merged.kind = tbmap::Json::OBJ;
        for (const auto& [name, value] : record.obj) {
            tbmap::Json& field = merged.obj[name] = value;
            if (value.kind != tbmap::Json::NUM) continue;
            for (const Naming& naming : namings) {
                if (name != naming.field) continue;
                if (const auto named = naming.renumbered.find((int)value.num); named != naming.renumbered.end()) field.num = named->second;
            }
        }
    }
}

bool read_file(const std::string& path, std::vector<u8>& bytes) {
    if (FILE* f = fopen(path.c_str(), "rb")) {
        u8 buf[65536];
        size_t n;
        while ((n = fread(buf, 1, sizeof buf, f)) > 0 && bytes.size() <= MAX_SET_BYTES) bytes.insert(bytes.end(), buf, buf + n);
        fclose(f);
    }
    return !bytes.empty();
}
} // namespace

// A set of the launcher's (.tbset, docs/TBWEAPONS_FORMAT.md): what each pile of crates builds, a toy of the game's by its
// number or one of a .tbweapons file's, "FILE#TOY". The files it names go in `files`.
static bool read_recipes(const std::string& path, tbmap::Json& set, std::vector<std::string>& files, std::string& err) {
    std::vector<u8> bytes;
    if (!read_file(path, bytes)) { err = "cannot be read"; return false; }
    if (!tbmap::json_read(std::string(bytes.begin(), bytes.end()), set) || set.kind != tbmap::Json::OBJ) { err = "is not JSON"; return false; }
    const tbmap::Json* format = set.get("format");
    if (!format || format->kind != tbmap::Json::NUM || format->num != 1) { err = "a format this version does not read"; return false; }
    const tbmap::Json* crates = set.get("crates");
    if (!crates || crates->kind != tbmap::Json::ARR) { err = "no \"crates\""; return false; }
    for (const tbmap::Json& pair : crates->arr)
        for (const tbmap::Json& toy : pair.arr) {
            if (toy.kind != tbmap::Json::STR) continue;
            const std::string file = toy.str.substr(0, toy.str.rfind('#'));
            if (file.empty() || file.find_first_of("/\\") != std::string::npos) { err = "\"" + toy.str + "\" is not a file of the weapons folder"; return false; }
            if (std::find(files.begin(), files.end(), file) == files.end()) files.push_back(file);
        }
    return true;
}

static void host_set() {
    std::lock_guard<std::mutex> lock(s_host_mtx);
    s_host.change++;
    s_host.numbers = s_numbers;
    s_host.custom = s_on;
}
static void set_read(const std::string& list);
void weapon_set_init() {
    const char* env = getenv("TB_WEAPONS");
    set_read(env && *env ? env : g_settings.weapon_set);
    host_set();
}
void weapon_set_change(const std::string& files) {
    set_read(files);
    host_set();
}
bool weapon_set_host(HostSet& set) {
    std::lock_guard<std::mutex> lock(s_host_mtx);
    if (set.change == s_host.change) return false;
    set = s_host;
    return true;
}

static void set_read(const std::string& list) {
    s_crates = Crates();
    s_weapons.clear();
    s_shots.clear();
    s_toys.clear();
    s_colors.clear();
    s_vehicles.clear();
    s_numbers.clear();
    s_on = false;
    // the files, separated by ';'; a name without a folder is in weapons/ beside the game, where the launcher keeps them
    std::vector<std::string> paths;
    for (size_t at = 0; at <= list.size();) {
        const size_t end = std::min(list.find(';', at), list.size());
        std::string path = list.substr(at, end - at);
        while (!path.empty() && path.front() == ' ') path.erase(0, 1);
        while (!path.empty() && path.back() == ' ') path.pop_back();
        if (!path.empty()) paths.push_back(path.find_first_of("/\\") == std::string::npos ? g_base_dir + "weapons/" + path : path);
        at = end + 1;
    }
    // a set of crates among them (one: the last) stands for the files its piles name
    tbmap::Json recipes;
    std::map<std::string, Renumbered> toys_of;   // by path: what the numbers of a file's new toys became
    for (size_t i = 0; i < paths.size();) {
        const std::string path = paths[i];
        if (path.size() < 6 || path.compare(path.size() - 6, 6, ".tbset") != 0) { i++; continue; }
        paths.erase(paths.begin() + (long)i);
        std::vector<std::string> files;
        std::string err;
        tbmap::Json set;
        if (!read_recipes(path, set, files, err)) { plog("weapons: %s not used: %s\n", path.c_str(), err.c_str()); continue; }
        recipes = set;
        for (const std::string& file : files) paths.push_back(g_base_dir + "weapons/" + file);
    }
    if (paths.empty() && recipes.kind != tbmap::Json::OBJ) return;
    tbmap::Json all;
    all.kind = tbmap::Json::OBJ;
    int new_weapons = 0, new_shots = 0, new_toys = 0, new_vehicles = 0, used = 0;
    std::string names;
    for (const std::string& path : paths) {
        std::vector<u8> bytes, numbers;
        Changes weapons, shots;
        std::string name, err;
        if (!read_file(path, bytes)) err = "cannot be read";
        tbmap::Json file;
        if (err.empty() && read_set(bytes, weapons, shots, name, err, &numbers) &&
            (!tbmap::json_read(std::string(numbers.begin(), numbers.end()), file) || file.kind != tbmap::Json::OBJ))
            err = "weapons.json is not JSON";
        Renumbered weapon_is, shot_is, toy_is, vehicle_is;
        int w = new_weapons, s = new_shots, t = new_toys, v = new_vehicles;
        if (err.empty() && !(merge_kind(file, "weapons", WEAPONS, NEW, w, weapon_is) && merge_kind(file, "shots", SHOTS, NEW, s, shot_is) &&
                             merge_kind(file, "toys", TOYS, NEW, t, toy_is) && merge_kind(file, "vehicles", VEHICLES_DISC, VEHICLES_NEW, v, vehicle_is)))
            err = "a battle has room for four new weapons, four new toys and 64 new vehicles, and the sets before it took them";
        if (!err.empty()) { plog("weapons: %s not used: %s\n", path.c_str(), err.c_str()); continue; }
        new_weapons = w, new_shots = s, new_toys = t, new_vehicles = v;
        toys_of[path] = toy_is;
        merge_records(file, "weapons", weapon_is, {{"shot", shot_is}}, all);
        merge_records(file, "shots", shot_is, {{"child_shot", shot_is}}, all);
        merge_records(file, "toys", toy_is, {{"weapon", weapon_is}, {"vehicle", vehicle_is}}, all);
        merge_records(file, "vehicles", vehicle_is, {{"weapon", weapon_is}, {"second_weapon", weapon_is}}, all);
        for (const auto& [section, records] : file.obj) {   // any other part of a set (its power-ups): the later file's over the earlier one's
            if (section == "weapons" || section == "shots" || section == "toys" || section == "vehicles" || section == "crates") continue;
            tbmap::Json& into = all.obj[section];
            if (records.kind != tbmap::Json::OBJ || (into.kind != tbmap::Json::OBJ && into.kind != tbmap::Json::NUL)) { into = records; continue; }
            into.kind = tbmap::Json::OBJ;
            for (const auto& [key, record] : records.obj) into.obj[key] = record;
        }
        names += (used++ ? ", " : "") + name;
    }
    if (recipes.kind == tbmap::Json::OBJ) {   // its toys by their numbers in the set of them all; one whose file is not used: the map's
        tbmap::Json crates = *recipes.get("crates");
        for (tbmap::Json& pair : crates.arr)
            for (tbmap::Json& toy : pair.arr) {
                if (toy.kind != tbmap::Json::STR) continue;
                const size_t mark = toy.str.rfind('#');
                const auto file = toys_of.find(g_base_dir + "weapons/" + toy.str.substr(0, mark));
                int number = mark == std::string::npos ? -1 : atoi(toy.str.c_str() + mark + 1);
                if (file == toys_of.end()) number = -1;
                else if (const auto is = file->second.find(number); is != file->second.end()) number = is->second;
                toy = tbmap::Json();
                toy.kind = tbmap::Json::NUM;
                toy.num = number;
            }
        all.obj["crates"] = crates;
        if (const tbmap::Json* name = recipes.get("name"); name && name->kind == tbmap::Json::STR) all.obj["name"] = *name;
    } else if (!used) return;
    std::string text, err;
    json_text(all, text);
    s_numbers.assign(text.begin(), text.end());
    s_name = names.substr(0, 200);
    if (!read_numbers(s_numbers, s_weapons, s_shots, err, &s_toys, &s_colors, &s_vehicles, &s_crates)) {   // each was good alone: two of them do not go together
        s_weapons.clear();
        s_shots.clear();
        s_toys.clear();
        s_colors.clear();
        s_vehicles.clear();
        s_numbers.clear();
        s_crates = Crates();
        plog("weapons: the sets \"%s\" are not used together: %s\n", s_name.c_str(), err.c_str());
        return;
    }
    s_on = used > 0;
    if (s_crates.on) plog("weapons: a set of crates of the player's own\n");
    if (s_on) plog("weapons: %d set%s on (%s): %zu weapons, %zu shots changed, %zu weapons with a look of their own, %zu new vehicles\n", used, used == 1 ? "" : "s",
         s_name.c_str(), s_weapons.size(), s_shots.size(), s_colors.size(), s_vehicles.size());
    if (s_numbers.size() > WEAPON_SET_MAX_NUMBERS) {
        s_numbers.clear();
        plog("weapons: their weapons.json is more than an online session carries: online battles keep the game's weapons\n");
    }
}

std::string weapon_set_words(const std::vector<u8>& numbers) {
    tbmap::Json set;
    if (numbers.empty() || !tbmap::json_read(std::string(numbers.begin(), numbers.end()), set)) return "";
    const tbmap::Json* crates = set.get("crates");
    if (!crates || crates->kind != tbmap::Json::ARR) return "";
    const auto hex = [](const tbmap::Json* text) {
        std::string out;
        char two[3];
        if (text && text->kind == tbmap::Json::STR)
            for (const unsigned char ch : text->str.substr(0, 64)) { snprintf(two, sizeof two, "%02x", ch); out += two; }
        return out;
    };
    std::string line = hex(set.get("name")) + ";", names;
    bool first = true;
    for (const tbmap::Json& pair : crates->arr)
        for (const tbmap::Json& toy : pair.arr) {
            line += (first ? "" : ",") + std::to_string((int)toy.num);
            first = false;
        }
    if (const tbmap::Json* toys = set.get("toys"); toys && toys->kind == tbmap::Json::OBJ)
        for (const auto& [number, toy] : toys->obj)
            if (const std::string name = hex(toy.get("name_en")); !name.empty()) names += (names.empty() ? "" : ",") + number + "=" + name;
    return line + ";" + names;
}

bool weapon_set_numbers_ok(const std::vector<u8>& numbers, std::string& err) {
    Changes weapons, shots;
    return read_numbers(numbers, weapons, shots, err);
}

void weapon_set_session(const std::vector<u8>& numbers) {
    s_session_weapons.clear();
    s_session_shots.clear();
    s_session_toys.clear();
    s_session_colors.clear();
    s_session_vehicles.clear();
    s_session_crates = Crates();
    std::string err;
    s_session_on = false;
    if (numbers.empty()) return;
    if (!read_numbers(numbers, s_session_weapons, s_session_shots, err, &s_session_toys, &s_session_colors, &s_session_vehicles, &s_session_crates)) {   // checked in the waiting room already
        s_session_weapons.clear();
        s_session_shots.clear();
        s_session_toys.clear();
        s_session_colors.clear();
        s_session_vehicles.clear();
        s_session_crates = Crates();
        return;
    }
    s_session_on = true;
    plog("weapons: the session's weapon set, the host's: %zu weapons, %zu shots changed, %zu new vehicles\n", s_session_weapons.size(), s_session_shots.size(),
         s_session_vehicles.size());
}

// A custom level's own set (its weapons.json) is that level's on every machine, online too: the level's file is the same
// for all of them. Empty: the level has none. A set the game refuses leaves the game's weapons, with a line in the log.
void weapon_set_level(const std::vector<u8>& numbers, const std::string& level) {
    s_level_weapons.clear();
    s_level_shots.clear();
    s_level_toys.clear();
    s_level_colors.clear();
    s_level_vehicles.clear();
    s_level = false;
    if (numbers.empty()) return;
    std::string err;
    if (!read_numbers(numbers, s_level_weapons, s_level_shots, err, &s_level_toys, &s_level_colors, &s_level_vehicles)) {
        s_level_weapons.clear();
        s_level_shots.clear();
        s_level_toys.clear();
        s_level_colors.clear();
        s_level_vehicles.clear();
        plog("weapons: %s: its weapon set is not used: %s\n", level.c_str(), err.c_str());
    } else plog("weapons: %s: its own weapon set, %zu weapons, %zu shots changed, %zu new vehicles\n", level.c_str(), s_level_weapons.size(), s_level_shots.size(),
                s_level_vehicles.size());
    s_level = true;   // the level's word on weapons: the set of the settings stays out of its battles, refused or not
}

// The numbers a battle is played with. A level's own set first. Else, online, the session's: the host's, the same on
// every machine. Else the set of the settings, in the battles the launcher starts on this PC (Offline Battle): not in
// the story, which stays the game's.
static const std::vector<Change>* changes_of(bool shot, int id) {
    const Changes* from = s_level ? (shot ? &s_level_shots : &s_level_weapons)
                        : netplay_active() ? (shot ? &s_session_shots : &s_session_weapons)
                        : g_quick.on ? (shot ? &s_shots : &s_weapons) : nullptr;
    if (!from) return nullptr;
    const auto it = from->find(id);
    return it == from->end() ? nullptr : &it->second;
}

static void folders_back();

// the game's weapon or shot a new one starts as, -1: not a new one
static int like_of(const std::vector<Change>* changes) {
    if (changes) for (const Change& ch : *changes) if (ch.word == LIKE) return ch.value;
    return -1;
}

// the toys of the set a battle is played with (as changes_of)
static const Toys* toys_now() {
    return s_level ? &s_level_toys : netplay_active() ? &s_session_toys : g_quick.on ? &s_toys : nullptr;
}

const NewVehicles* weapon_set_vehicles() {
    return s_level ? &s_level_vehicles : netplay_active() ? &s_session_vehicles : g_quick.on ? &s_vehicles : nullptr;
}

// The HD look draws a toy's picture (hd_item): the set's own for this toy of the game's table, or null.
const u32* weapon_set_toy_picture(int toy, int& side) {
    const Toys* toys = toys_now();
    if (!toys) return nullptr;
    const auto found = toys->find(toy);
    if (found == toys->end() || found->second.picture.empty()) return nullptr;
    side = ICON_SIDE;
    return found->second.picture.data();
}

// TOYS.BIN as the game has just read it: a count, then 12 bytes a toy
static const u32 FILE_TOYS = 4, FILE_TOY_BYTES = 12, FILE_CLASS = 0, FILE_INDEX = 4, FILE_ICON = 8;

// the picture of the game's own toy of each vehicle, -1 when it has none: a turret's, or a vehicle no crate makes
static std::vector<int> vehicle_icons(u32 file) {
    std::vector<int> icons(VEHICLES_DISC, -1);
    const u32 count = mem_read32(file);
    for (u32 i = 0; i < count; i++) {
        const u32 toy = file + FILE_TOYS + FILE_TOY_BYTES * i;
        const u32 vehicle = mem_read32(toy + FILE_INDEX);
        if (mem_read32(toy + FILE_CLASS) == CLASS_VEHICLE && vehicle < VEHICLES_DISC) icons[vehicle] = (int)mem_read32(toy + FILE_ICON);
    }
    return icons;
}

// ENG 80073FE4 (a0: TOYS.BIN: class, number in its class, picture) makes the game's table of toys. A weapon toy of the
// game's becomes the set's weapon, a vehicle's the set's vehicle, with its picture.
void weapon_set_toys(CPU* c) {
    folders_back();   // a battle begins: the index as the game has it
    // A set is played with the HD graphics alone: what it makes of a weapon's look is drawn there. The launcher asks
    // for them before such a battle, and online no START comes while a player has them off (netplay.cpp). A battle
    // started by hand without them does not begin.
    if (!netplay_active() && (s_level || (g_quick.on && s_on)) && !settings_hd(g_settings)) {
        plog("weapons: a battle with a weapon set needs the HD graphics, which are off: not started\n");
        platform_request_quit();
    }
    const Toys* toys = toys_now();
    if (!toys) return;
    const u32 file = c->r[4], count = mem_read32(file);
    const std::vector<int> icons = vehicle_icons(file);   // before any toy is changed
    for (const auto& [id, toy] : *toys) {
        const u32 at = file + FILE_TOYS + FILE_TOY_BYTES * (u32)id;
        if ((u32)id >= count) continue;
        if (toy.like >= 0 && (u32)toy.like < count)   // class, number in it and picture of the power-up it is like
            for (u32 i = 0; i < FILE_TOY_BYTES; i += 4) mem_write32(at + i, mem_read32(file + FILE_TOYS + FILE_TOY_BYTES * (u32)toy.like + i));
        int icon = toy.icon;
        if (toy.vehicle >= 0) {
            if (toy.fresh) mem_write32(at + FILE_CLASS, CLASS_VEHICLE);   // the new toys' places are weapons'
            if (mem_read32(at + FILE_CLASS) != CLASS_VEHICLE) continue;
            if (icon < 0) icon = icons[vehicle_like((u32)toy.vehicle)];
            mem_write32(at + FILE_INDEX, (u32)toy.vehicle);
        } else {
            if (mem_read32(at + FILE_CLASS) != CLASS_WEAPON) continue;
            if (toy.weapon >= 0) mem_write32(at + FILE_INDEX, (u32)toy.weapon);
        }
        if (icon >= 0) mem_write32(at + FILE_ICON, (u32)icon);
    }
}

std::map<int, PowerupToy> weapon_set_powerups() {
    std::map<int, PowerupToy> out;
    if (const Toys* toys = toys_now())
        for (const auto& [id, toy] : *toys) if (!toy.powerup.empty()) out[id] = {toy.powerup, toy.like >= 0 ? toy.like : id};
    return out;
}

// The end of ENG 800742E8, which gives the toys of the battle their names in the game's language, 32 bytes each
// (+16 of a toy's 24 bytes in the table at ENG 800BE820): the set's names over them.
void weapon_set_names_end(CPU*) {
    const Toys* toys = toys_now();
    if (!toys) return;
    const u32 table = mem_read32(ra(0x800BC32Cu)), count = mem_read32(ra(0x800BC328u)), setting = mem_read32(ra(0x8004A9C4u));
    const int lang = setting == 2 || setting == 4 ? 2 : setting == 1 || setting == 3 ? 1 : 0;   // as the routine picks its text
    if (!table) return;
    for (const auto& [id, toy] : *toys) {
        const u32 name = (u32)id < count ? mem_read32(table + 24 * (u32)id + 16) : 0;
        const std::string& own = toy.name[lang].empty() && toy.fresh ? toy.name[0] : toy.name[lang];   // a new toy: never the place's name
        if (!name || own.empty()) continue;
        const std::string text = "_C" + own + "\n";   // as the game's own: its mark for a centred line first
        for (size_t i = 0; i <= text.size(); i++) mem_write8(name + (u32)i, (u8)text.c_str()[i]);
    }
}

// A weapon's model in hand, its Buddy's poses and its toy's files are a folder of BUDDIES.DAT, entry FOLDER_ENTRY + the
// first number of the weapon's record. The game has more folders than weapons that use them. For a weapon the set gives
// another folder, the entry of its own in the game's copy of the BUDDIES.DAT index (sector and size, 8 bytes an entry)
// says where the other one is, until the next battle's toys are read (weapon_set_toys).
static const u32 DAT_INDEX = ra(0x80043B60u), FOLDER_ENTRY = 1059;
static std::map<u32, std::pair<u32, u32>> s_folder_was;   // the index entries changed, as the game had them

static void folders_back() {
    for (const auto& [entry, was] : s_folder_was) {
        mem_write32(DAT_INDEX + 8 * entry, was.first);
        mem_write32(DAT_INDEX + 8 * entry + 4, was.second);
    }
    s_folder_was.clear();
}

static void folder_from(u32 own, u32 other) {
    if (own >= (u32)FOLDERS || own == other) return;
    const u32 at = DAT_INDEX + 8 * (FOLDER_ENTRY + own), from = DAT_INDEX + 8 * (FOLDER_ENTRY + other);
    const auto was = s_folder_was.find(FOLDER_ENTRY + other);   // the other one's own place, if it was changed too
    const u32 sector = was != s_folder_was.end() ? was->second.first : mem_read32(from);
    const u32 size = was != s_folder_was.end() ? was->second.second : mem_read32(from + 4);
    s_folder_was.emplace(FOLDER_ENTRY + own, std::make_pair(mem_read32(at), mem_read32(at + 4)));
    mem_write32(at, sector);
    mem_write32(at + 4, size);
}

// Weapon `number` is about to be made from this record of WEAPONS.BIN: the one to make it from, with the set's numbers
u32 weapon_set_weapon_row(u32 number, u32 row) {
    const std::vector<Change>* changes = changes_of(false, (int)number);
    if (!changes) return row;
    // a new weapon: the record of the one it is like, whose folder of files it has too unless the set names another (the
    // game loads a folder once for all the weapons that have it); one of the game's: its own folder reads as the other
    const int like = like_of(changes);
    const u32 record = like < 0 ? row : row + 4 * WEAPON_WORDS * (u32)(like - (int)number);
    changed(record, WEAPON_SET_RECORD, WEAPON_WORDS, *changes);
    for (const Change& ch : *changes) {
        if (ch.word != FOLDER) continue;
        if (like < 0) folder_from(mem_read32(record), (u32)ch.value);
        else mem_write32(WEAPON_SET_RECORD, (u32)ch.value);
    }
    return WEAPON_SET_RECORD;
}
void weapon_set_weapon(CPU* c) { c->r[5] = weapon_set_weapon_row(c->r[4], c->r[5]); }   // GAME 801044B4

// Two of a weapon's marks (weapon_type::flags) are the game's choice by its number: BETTER, for one that is an upgraded
// one (its shots are marked so), and LONG_SOUND, for a sound that lasts while it fires. The set's word for them.
u16 weapon_set_marks(u32 number, u16 marks) {
    const std::vector<Change>* changes = changes_of(false, (int)number);
    if (!changes) return marks;
    if (const int like = like_of(changes); like >= 0) marks |= types::weapon_marks_by_number((u32)like);   // a new weapon: those of the one it is like
    for (const Change& ch : *changes) {
        const u16 bit = ch.word == UPGRADED ? weapon_type::BETTER : ch.word == LASTING ? weapon_type::LONG_SOUND : 0;
        marks = ch.value ? marks | bit : marks & (u16)~bit;
    }
    return marks;
}
void weapon_set_weapon_end(CPU* c) {   // the end of GAME 801044B4 (a2 the weapon's type)
    const u32 type = c->r[6];
    weapon_type::flags.set(type, weapon_set_marks(weapon::number(type), weapon_type::flags(type)));
}

// GAME 8010BA54, where a shot leaves (s4 the weapon, v0 its number): the game throws the shots of some weapons, the
// grenades' and the like, at the weapon's own angle whatever the aim's height, and picks them by number. v0 becomes
// the grenades' number for a weapon the set has thrown, and one that is not thrown for a weapon it has not.
void weapon_set_thrown(CPU* c) {
    const std::vector<Change>* changes = changes_of(false, (int)weapon::number(c->r[20]));
    if (!changes) return;
    if (const int like = like_of(changes); like >= 0) c->r[2] = (u32)like;   // a new weapon: as the one it is like, unless the set says
    for (const Change& ch : *changes) if (ch.word == THROWN) c->r[2] = ch.value ? 2u : 0u;
}

// The same for a shot, from its record in PROJECTILES.BIN and its class word
ShotRow weapon_set_shot_row(u32 number, const ShotRow& of_disc) {
    const std::vector<Change>* changes = changes_of(true, (int)number);
    if (!changes) return of_disc;
    const int like = like_of(changes), by = like < 0 ? 0 : like - (int)number;   // a new shot: the record and class of the one it is like
    changed(of_disc.row + 4 * SHOT_WORDS * (u32)by, WEAPON_SET_RECORD, SHOT_WORDS, *changes);
    mem_write32(WEAPON_SET_RECORD + 4 * CLASS, mem_read32(of_disc.kind + 4 * (u32)by));
    for (const Change& ch : *changes) if (ch.word == CLASS) mem_write32(WEAPON_SET_RECORD + 4 * CLASS, (u32)ch.value);
    return {WEAPON_SET_RECORD, WEAPON_SET_RECORD + 4 * CLASS};
}
void weapon_set_shot(CPU* c) {   // GAME 80107588
    const ShotRow of_set = weapon_set_shot_row(c->r[4], {c->r[5], c->r[6]});
    c->r[5] = of_set.row;
    c->r[6] = of_set.kind;
}

// The effects of a shot are the game's choice by the shot's number, in three places that have just read it: v1 at GAME
// 8010BE04, what a shot leaves behind as it flies; a0 at ENG 800859BC, what shows where it leaves the weapon; v1 at
// GAME 8010C83C, what shows where it ends. The set gives a shot the number of the shot whose effect it has.
static void effect_of(u32& number, int which) {
    if (const std::vector<Change>* changes = changes_of(true, (int)number))
    {
        for (const Change& ch : *changes) if (ch.word == which) { number = (u32)ch.value; return; }
        if (const int like = like_of(changes); like >= 0) number = (u32)like;   // a new shot: those of the one it is like
    }
}
// The game's shot whose model in flight shot `shot` has by the set, -1: its own. A new shot: that of the one it is like.
static int model_of(int shot) {
    const std::vector<Change>* changes = changes_of(true, shot);
    if (!changes) return -1;
    for (const Change& ch : *changes) if (ch.word == MODEL) return ch.value;
    return like_of(changes);
}

// The model a shot is drawn as in flight is the game's choice by the shot's number: a table of a place in the list of
// loaded models for each shot, which the loader of a weapon's folder fills for that weapon's shot (ENG 800A37D0).
// A shot the set gives another's model gets that one's place, here where one leaves its weapon.
static const u32 MODEL_RECORDS = ra(0x800BE0E4u), MODEL_KINDS = ra(0x800BE56Cu), KIND_WEAPONS = 16, KIND_SHOTS = 20;
static void shot_model(int shot) {
    const int model = model_of(shot);
    const u32 of_shots = mem_read32(MODEL_KINDS + KIND_SHOTS);
    if (model < 0 || shot >= SHOTS || !of_shots) return;
    const s16 place = (s16)mem_read16(of_shots + 2 * (u32)model);
    if (place > 0) mem_write16(of_shots + 2 * (u32)shot, (u16)place);
}

void weapon_set_trail(CPU* c) {
    shot_model((int)c->r[3]);
    effect_of(c->r[3], TRAIL);
}
u32 weapon_set_launch_effect_of(u32 number) {
    effect_of(number, LAUNCH);
    return number;
}
void weapon_set_end_effect(CPU* c) { effect_of(c->r[3], END); }

// The weapon whose sounds a weapon has: another one's when the set says so
static u32 sounds_of(u32 weapon) {
    if (const std::vector<Change>* changes = changes_of(false, (int)weapon))
    {
        for (const Change& ch : *changes) if (ch.word == SOUND) return (u32)ch.value;
        if (const int like = like_of(changes); like >= 0) return (u32)like;   // a new weapon: those of the one it is like
    }
    return weapon;
}

// SYS 8004033C (a3 the weapon): every sound of a weapon, the shot's, the one that lasts while it fires, the hit's, is
// chosen there by the weapon's number alone.
void weapon_set_sound(CPU* c) { c->r[7] = sounds_of(c->r[7] & 0xFFFFu); }

// SYS 8003F8A0: a battle loads the sounds of its weapons only. v1 is where the game reads which sounds weapon a1
// needs, in the table at a3 of a byte a weapon: those of the weapon it sounds like.
void weapon_set_sound_load(CPU* c) { c->r[3] = c->r[7] + sounds_of(c->r[5]); }

// The weapon a mesh that is drawn belongs to, -1 none. The game keeps what it loaded of each folder of its files in one
// piece, a model's meshes after the folder's record: the table at ENG 800C05D8 has the records, the one at 800C0A60 + 16
// each weapon's place in it (ENG 800AD988 goes that way to give a weapon's model its palette). Two weapons with one
// folder ("model_folder") share one record: then it is `held`, the weapon of the unit that is drawn, if it is one of
// them, and else none of them, the game's own look.
static int weapon_of_mesh(u32 mesh, int held, const Colors& looks) {
    static const u32 RECORDS = MODEL_RECORDS, KINDS = MODEL_KINDS;
    const u32 places = (KINDS - RECORDS) / 4, of_weapons = mem_read32(KINDS + KIND_WEAPONS);
    u32 best = 0;
    mesh &= RAM_MASK;
    for (u32 i = 0; i < places; i++)
        if (const u32 r = mem_read32(RECORDS + 4 * i) & RAM_MASK; r && r <= mesh && r > best) best = r;
    if (!best || !of_weapons) return -1;
    int one = -1, many = 0;
    for (int id = 0; id < WEAPONS; id++)
        if (const s16 at = (s16)mem_read16(of_weapons + 2 * (u32)id); at >= 0 && (u32)at < places && (mem_read32(RECORDS + 4 * (u32)at) & RAM_MASK) == best) {
            if (id == held) return id;
            one = id;
            many++;
        }
    if (many) return many == 1 ? one : -1;
    // not a weapon's: a shot's model in flight, then, which has the look of the set's weapon that fires a shot with that
    // model, when a single weapon with a look of its own does
    const u32 of_shots = mem_read32(KINDS + KIND_SHOTS);
    for (const auto& [weapon, look] : looks) {
        const std::vector<Change>* changes = changes_of(false, weapon);
        if (!changes || !of_shots) continue;
        for (const Change& ch : *changes) {
            if (ch.word != 11 || ch.value < 0 || ch.value >= SHOTS) continue;
            const int model = model_of(ch.value), shot = model < 0 ? ch.value : model;
            const s16 at = (s16)mem_read16(of_shots + 2 * (u32)shot);
            if (at > 0 && (u32)at < places && (mem_read32(RECORDS + 4 * (u32)at) & RAM_MASK) == best) one = weapon, many++;
        }
    }
    return many == 1 ? one : -1;
}

const WeaponLook* weapon_set_look(u32 mesh, int held) {
    const Colors* from = s_level ? &s_level_colors : netplay_active() ? &s_session_colors : g_quick.on ? &s_colors : nullptr;
    if (!from || from->empty()) return nullptr;
    const auto it = from->find(weapon_of_mesh(mesh, held, *from));
    return it == from->end() ? nullptr : &it->second;
}

// The look of a shot in flight is that of the weapon that fired it: its mesh lies in the folder of whichever weapon
// of the battle brought the shot's model, which says nothing of who fired.
const WeaponLook* weapon_set_look_of(int weapon) {
    const Colors* from = s_level ? &s_level_colors : netplay_active() ? &s_session_colors : g_quick.on ? &s_colors : nullptr;
    if (!from) return nullptr;
    const auto it = from->find(weapon);
    return it == from->end() ? nullptr : &it->second;
}

// The battle's toys are known and nothing of them is loaded yet (ENG 800A4858, after hidden_toys): the game loads the
// folders of the weapons its toys are, and makes those weapons. Two more are wanted there: the weapon a trial battle
// gives (--battle-now give=), and for a shot drawn as another's model a weapon of the game's that fires that other
// shot, whose folder has the model. Their toys go to places of the list no battle fills; no crate gives them.
std::vector<u8> cd_config_file(const std::string& name);   // cdrom.cpp
static const u32 LIST = ra(0x80117E94u), LIST_PLACES = 18, FREE[] = {11, 14, 15, 16};   // as hidden_toys.cpp
static const u32 TOY_RECORDS = ra(0x800BC32Cu), TOY_BYTES = 24;   // the table in RAM: 24 bytes a toy

// the recipes of the set a battle is played with, as toys_now
static const Crates& crates_now() {
    static const Crates none{};
    return s_level ? none : netplay_active() ? s_session_crates : g_quick.on ? s_crates : none;
}
void weapon_set_crates_picked(bool picked) { s_crates_picked = picked; }

// Before anything reads the battle's toys (ENG 800A4858): what each pile builds, when the battle was picked with the
// set's own recipes. In the list the six piles are at these places, and 7 after those with a mega crate among them.
void weapon_set_crates() {
    static const u32 PILE_AT[PILES] = {0, 1, 2, 5, 6, 10}, MEGA = 7;
    const Crates& crates = crates_now();
    const u32 records = mem_read32(TOY_RECORDS), count = mem_read32(TOY_RECORDS - 4);
    if (!crates.on || !s_crates_picked || !records) return;
    for (u32 pile = 0; pile < (big_pad() ? PILES + BIG_PILES : PILES); pile++)
        for (u32 mega = 0; mega < 2; mega++)
            if (const int toy = crates.toys[pile][mega]; toy >= 0 && (u32)toy < count) {
                const u32 record = records + (u32)toy * TOY_BYTES;
                // the teams start with what these three build, and the game does not look what it is
                if (const u32 needs = mega ? 0 : pile == 0 ? toy::WEAPON : pile == 2 || pile == 4 ? toy::BUDDY : 0; needs && toy::kind(record) != needs) {
                    plog("weapons: a pile of the set's builds what no team can start with: it builds the battle's\n");
                    continue;
                }
                mem_write32(pile < PILES ? LIST + 4 * (PILE_AT[pile] + MEGA * mega) : BIG_PAD_TOYS + 4 * (pile - (u32)PILES + MEGA * mega), record);
            }
}

void weapon_set_battle_toys() {
    const int given = g_quick.on && !netplay_active() ? weapon_set_place(g_quick.give) : -1;
    const Changes* shots = s_level ? &s_level_shots : netplay_active() ? &s_session_shots : g_quick.on ? &s_shots : nullptr;
    bool models = false;
    if (shots) for (const auto& [id, changes] : *shots) models |= model_of(id) >= 0;
    const u32 records = mem_read32(TOY_RECORDS), count = mem_read32(TOY_RECORDS - 4);
    // The new weapons of a set that is not a level's own (the player's, or the host's online) have no crates of a level
    // to come from, and without recipes of its own ("crates") each takes a pile of the battle that builds a weapon. The first two crates side by side, the
    // second four in a square, the third and the fourth those piles with a mega crate among them. One crate, the
    // Buddies' piles stay the battle's. New vehicles take the pile that builds the battle's vehicles, the cube of eight:
    // the first without a mega crate, the second with one among them; a third has no pile.
    static const u32 PILE_PLACES[NEW] = {1, 5, 1 + 7, 5 + 7};   // in the list: a pile with a mega crate is 7 after
    static const u32 CUBE_PLACES[] = {10, 10 + 7}, CUBES = 2;
    const Toys* toys = s_level ? nullptr : toys_now();
    if (toys && records && !crates_now().on) {
        u32 next = 0, next_cube = 0;
        for (const int place_in_table : k_new_toys) {
            const auto found = toys->find(place_in_table);
            if (found == toys->end() || !found->second.fresh) continue;
            if (found->second.vehicle >= 0) {
                if (next_cube < CUBES) mem_write32(LIST + 4 * CUBE_PLACES[next_cube++], records + (u32)place_in_table * TOY_BYTES);
                else plog("weapons: a third new vehicle has no crates in this battle\n");
                continue;
            }
            if (next >= (u32)NEW) continue;
            const u32 at = LIST + 4 * PILE_PLACES[next++], was = mem_read32(at);
            if (was && toy::kind(was) != CLASS_WEAPON) { plog("weapons: a pile of this battle builds no weapon: a new weapon has no crates here\n"); continue; }
            mem_write32(at, records + (u32)place_in_table * TOY_BYTES);
        }
    }
    if (given < 0 && !models) return;
    auto in_battle = [&](int weapon) {
        for (u32 i = 0; i < LIST_PLACES; i++)
            if (const u32 toy = mem_read32(LIST + 4 * i); toy && toy::kind(toy) == CLASS_WEAPON && (int)toy::number(toy) == weapon) return true;
        return false;
    };
    auto add = [&](int weapon) {
        if (in_battle(weapon)) return true;
        for (u32 id = 0; records && id < count && id < (u32)TOYS; id++) {
            const u32 toy = records + id * TOY_BYTES;
            if (toy::kind(toy) != CLASS_WEAPON || (int)toy::number(toy) != weapon) continue;
            for (const u32 place : FREE)
                if (!mem_read32(LIST + 4 * place)) { mem_write32(LIST + 4 * place, toy); return true; }
            plog("weapons: no place left in the battle for weapon %d\n", weapon);
            return false;
        }
        return false;   // no toy is that weapon
    };
    if (given >= 0 && !add(given)) plog("weapons: give=%d: no toy is that weapon, so the battle does not load it\n", g_quick.give);
    if (!models) return;
    // the disc's weapons: the shot each fires (word 11 of its 25) and whether it has a folder (word 0)
    static const std::vector<u8> disc = cd_config_file("WEAPONS.BIN");
    if (disc.size() < 4 + 100 * (size_t)WEAPONS) return;
    auto word = [&](int weapon, int n) { s32 v; memcpy(&v, &disc[4 + 100 * (size_t)weapon + 4 * (size_t)n], 4); return (int)v; };
    auto shot_of = [&](int weapon) {   // as the battle's set has it
        const std::vector<Change>* changes = changes_of(false, weapon);
        const int like = like_of(changes);
        int shot = word(like < 0 ? weapon : like, 11);
        if (changes) for (const Change& ch : *changes) if (ch.word == 11) shot = ch.value;
        return shot;
    };
    std::vector<int> wanted;   // the game's shots whose models the battle's weapons need
    for (int weapon = 0; weapon < WEAPONS; weapon++)
        if (in_battle(weapon))
            if (const int model = model_of(shot_of(weapon)); model >= 0) wanted.push_back(model);
    for (const int model : wanted) {
        bool there = false;
        for (int pass = 0; pass < 2 && !there; pass++)   // one of the battle's first, else the first with a toy
            for (int weapon = 0; weapon < WEAPONS && !there; weapon++) {
                if (like_of(changes_of(false, weapon)) >= 0 || word(weapon, 0) < 0 || word(weapon, 11) != model || shot_of(weapon) != model) continue;
                there = pass ? add(weapon) : in_battle(weapon);
            }
        if (!there) plog("weapons: no weapon of the game brings the model of shot %d to the battle: its shots are not drawn as it\n", model);
    }
}

bool weapon_set_on() { return s_on; }

int weapon_set_place(int weapon) { return weapon >= WEAPONS && weapon < WEAPONS + NEW ? k_new_weapons[weapon - WEAPONS] : weapon; }
