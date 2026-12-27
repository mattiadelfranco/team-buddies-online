// weapon_set.cpp - a weapon set (weapon_set.h): the numbers of WEAPONS.BIN and PROJECTILES.BIN that a .tbweapons file
// changes, given to the game when it reads a weapon's or a shot's record for a battle.
//
// The game keeps both files as records of 32-bit numbers (25 a weapon, 27 a shot and a class word after the last
// shot) and turns the ones a battle needs into its own structures (GAME 801044B4, 80107588). The set names the numbers
// it changes; the record the game reads is then a copy with them, in the port's memory. Nothing of the disc is in a set.
#include "weapon_set.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include "rec.h"
#include "settings.h"
#include "tbmap.h"

namespace {

const int WEAPONS = 89, SHOTS = 82, WEAPON_WORDS = 25, SHOT_WORDS = 27, CLASS = SHOT_WORDS;   // CLASS: the shot's class word
// not numbers of the record: the weapon whose sounds this one has (weapon_set_sound), and two things the game decides by
// the weapon's number when it makes it for a battle (weapon_set_weapon_end)
const int SOUND = -2, LASTING = -3, UPGRADED = -4, THROWN = -5;   // THROWN: weapon_set_thrown
// and of a shot: the shots whose effects it has, which the game picks by the shot's number (weapon_set_effect)
const int TRAIL = -6, LAUNCH = -7, END = -8;
const u32 MAX_SET_BYTES = 1u << 20;

struct Field { const char* name; int word, low, high; };
// a weapon's record; the names are those of docs/TBWEAPONS_FORMAT.md
const Field k_weapon[] = {
    {"start_ammo", 1, 0, 9999},          {"ammo_per_shot", 2, 0, 9999},      {"ticks_between_shots", 3, 0, 2000},
    {"pause_after_burst", 4, 0, 2000},   {"spread", 5, 0, 4096},             {"shots_per_burst", 7, 0, 1000},
    {"ai_range", 8, 0, 32767},           {"launch_speed", 9, 0, 32767},      {"launch_elevation", 10, -4096, 4096},
    {"shot", 11, 0, SHOTS - 1},          {"lock_min_distance", 14, 0, 32767}, {"lock_max_distance", 15, 0, 32767},
    {"shots_per_trigger", 20, 1, 16},    {"fire_on_release", 21, 0, 1},      {"recoil", 22, 0, 511},
    {"ai_value", 23, 0, 32767},          {"ai_distance", 24, 0, 32767},      {"sounds_like", SOUND, 0, WEAPONS - 1},
    {"lasting_sound", LASTING, 0, 1},    {"upgraded", UPGRADED, 0, 1},
    {"thrown", THROWN, 0, 1},
};
// a shot's record
const Field k_shot[] = {
    {"class", CLASS, 1, 7},              {"acceleration", 1, -32768, 32767}, {"gravity", 3, -32768, 32767},
    {"homing_turn", 4, 0, 32767},        {"homing_speed", 5, 0, 32767},      {"bounce", 7, 0, 32767},
    {"damage", 8, 0, 255},               {"fuse_ticks", 9, -30, 32767},      {"blast_radius", 10, 0, 32767},
    {"range", 11, 0, 32767},             {"seek_distance", 12, 0, 32767},    {"seek_cone", 13, 0, 4096},
    {"retarget_ticks", 14, 0, 32767},    {"max_speed", 17, 0, 32767},        {"temperature", 22, -32768, 32767},
    {"knockback", 24, 0, 511},           {"child_shot", 25, 0, SHOTS - 1},   {"child_count", -1, 0, 8},
    {"trail_like", TRAIL, 0, SHOTS - 1}, {"launch_effect_like", LAUNCH, 0, SHOTS - 1}, {"end_effect_like", END, 0, SHOTS - 1},
};

struct Change { int word; s32 value; };   // word -1: a shot's count of children (the high half of word 25); SOUND
using Changes = std::map<int, std::vector<Change>>;
Changes s_weapons, s_shots;               // the set of the settings
Changes s_level_weapons, s_level_shots;   // the set of the level that is picked
bool s_level;                             // that level has one
Changes s_session_weapons, s_session_shots;   // the set of the online session: the host's
std::vector<u8> s_numbers;                // the weapons.json of the set of the settings, for an online session
std::string s_name;

bool read_records(const tbmap::Json* list, const Field* fields, size_t count, int records, const char* what, Changes& out,
                  std::string& err) {
    if (!list) return true;
    if (list->kind != tbmap::Json::OBJ) { err = std::string("\"") + what + "\" is not an object"; return false; }
    for (const auto& [key, rec] : list->obj) {
        char* end = nullptr;
        const long id = strtol(key.c_str(), &end, 10);
        if (key.empty() || *end || id < 0 || id >= records) { err = std::string(what) + ": no number " + key; return false; }
        if (rec.kind != tbmap::Json::OBJ) { err = std::string(what) + " " + key + " is not an object"; return false; }
        for (const auto& [name, v] : rec.obj) {
            const Field* f = nullptr;
            for (size_t i = 0; i < count; i++) if (name == fields[i].name) f = &fields[i];
            if (!f) { err = std::string(what) + " " + key + ": no field \"" + name + "\""; return false; }
            if (v.kind != tbmap::Json::NUM || v.num != (double)(long)v.num || v.num < f->low || v.num > f->high) {
                err = std::string(what) + " " + key + ": \"" + name + "\" must be a whole number from " + std::to_string(f->low) +
                      " to " + std::to_string(f->high);
                return false;
            }
            out[(int)id].push_back({f->word, (s32)v.num});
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

// weapons.json: the numbers a set changes
bool read_numbers(const std::vector<u8>& numbers, Changes& weapons, Changes& shots, std::string& err) {
    tbmap::Json w;
    if (!tbmap::json_read(std::string(numbers.begin(), numbers.end()), w) || w.kind != tbmap::Json::OBJ) { err = "weapons.json is not JSON"; return false; }
    return read_records(w.get("weapons"), k_weapon, sizeof k_weapon / sizeof k_weapon[0], WEAPONS, "weapons", weapons, err) &&
           read_records(w.get("shots"), k_shot, sizeof k_shot / sizeof k_shot[0], SHOTS, "shots", shots, err) && children_end(shots, err);
}

bool read_set(const std::vector<u8>& bytes, Changes& weapons, Changes& shots, std::string& name, std::string& err,
              std::vector<u8>* kept = nullptr) {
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
    return read_numbers(*numbers, weapons, shots, err);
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

void weapon_set_init() {
    s_weapons.clear();
    s_shots.clear();
    s_numbers.clear();
    const char* env = getenv("TB_WEAPONS");
    const std::string path = env && *env ? env : g_settings.weapon_set;
    if (path.empty()) return;
    std::vector<u8> bytes;
    if (FILE* f = fopen(path.c_str(), "rb")) {
        u8 buf[65536];
        size_t n;
        while ((n = fread(buf, 1, sizeof buf, f)) > 0 && bytes.size() <= MAX_SET_BYTES) bytes.insert(bytes.end(), buf, buf + n);
        fclose(f);
    }
    std::string err;
    if (bytes.empty()) err = "cannot be read";
    if (!err.empty() || !read_set(bytes, s_weapons, s_shots, s_name, err, &s_numbers)) {
        s_weapons.clear();
        s_shots.clear();
        s_numbers.clear();
        plog("weapons: %s not used: %s\n", path.c_str(), err.c_str());
        return;
    }
    plog("weapons: set \"%s\" (%s): %zu weapons, %zu shots changed\n", s_name.c_str(), path.c_str(), s_weapons.size(), s_shots.size());
    if (s_numbers.size() > WEAPON_SET_MAX_NUMBERS) {
        s_numbers.clear();
        plog("weapons: its weapons.json is more than an online session carries: online battles keep the game's weapons\n");
    }
}

const std::vector<u8>& weapon_set_numbers() { return s_numbers; }

bool weapon_set_numbers_ok(const std::vector<u8>& numbers, std::string& err) {
    Changes weapons, shots;
    return read_numbers(numbers, weapons, shots, err);
}

void weapon_set_session(const std::vector<u8>& numbers) {
    s_session_weapons.clear();
    s_session_shots.clear();
    std::string err;
    if (numbers.empty()) return;
    if (!read_numbers(numbers, s_session_weapons, s_session_shots, err)) {   // checked in the waiting room already
        s_session_weapons.clear();
        s_session_shots.clear();
        return;
    }
    plog("weapons: the session's weapon set, the host's: %zu weapons, %zu shots changed\n", s_session_weapons.size(), s_session_shots.size());
}

// A custom level's own set (its weapons.json) is that level's on every machine, online too: the level's file is the same
// for all of them. Empty: the level has none. A set the game refuses leaves the game's weapons, with a line in the log.
void weapon_set_level(const std::vector<u8>& numbers, const std::string& level) {
    s_level_weapons.clear();
    s_level_shots.clear();
    s_level = false;
    if (numbers.empty()) return;
    std::string err;
    if (!read_numbers(numbers, s_level_weapons, s_level_shots, err)) {
        s_level_weapons.clear();
        s_level_shots.clear();
        plog("weapons: %s: its weapon set is not used: %s\n", level.c_str(), err.c_str());
    } else plog("weapons: %s: its own weapon set, %zu weapons, %zu shots changed\n", level.c_str(), s_level_weapons.size(), s_level_shots.size());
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

// GAME 801044B4 (a0 the weapon, a1 its record in WEAPONS.BIN): the record with the set's numbers
void weapon_set_weapon(CPU* c) {
    const std::vector<Change>* changes = changes_of(false, (int)c->r[4]);
    if (!changes) return;
    changed(c->r[5], WEAPON_SET_RECORD, WEAPON_WORDS, *changes);
    c->r[5] = WEAPON_SET_RECORD;
}

// The end of GAME 801044B4 (a2 the weapon as the battle has it): two of its marks at +66 are the game's choice by the
// weapon's number, 0x10 for a weapon that is an upgraded one (its shots are marked so) and 0x20 for a sound that lasts
// while it fires. The set's word for them.
void weapon_set_weapon_end(CPU* c) {
    const u32 weapon = c->r[6];
    const std::vector<Change>* changes = changes_of(false, (int)mem_read16(weapon + 6));
    if (!changes) return;
    u16 marks = mem_read16(weapon + 66);
    for (const Change& ch : *changes) {
        const u16 bit = ch.word == UPGRADED ? 0x10 : ch.word == LASTING ? 0x20 : 0;
        marks = ch.value ? marks | bit : marks & (u16)~bit;
    }
    mem_write16(weapon + 66, marks);
}

// GAME 8010BA54, where a shot leaves (s4 the weapon, v0 its number): the game throws the shots of some weapons, the
// grenades' and the like, at the weapon's own angle whatever the aim's height, and picks them by number. v0 becomes
// the grenades' number for a weapon the set has thrown, and one that is not thrown for a weapon it has not.
void weapon_set_thrown(CPU* c) {
    const std::vector<Change>* changes = changes_of(false, (int)mem_read16(c->r[20] + 6));
    if (!changes) return;
    for (const Change& ch : *changes) if (ch.word == THROWN) c->r[2] = ch.value ? 2u : 0u;
}

// GAME 80107588 (a0 the shot, a1 its record in PROJECTILES.BIN, a2 its class word): the same for a shot
void weapon_set_shot(CPU* c) {
    const std::vector<Change>* changes = changes_of(true, (int)c->r[4]);
    if (!changes) return;
    changed(c->r[5], WEAPON_SET_RECORD, SHOT_WORDS, *changes);
    mem_write32(WEAPON_SET_RECORD + 4 * CLASS, mem_read32(c->r[6]));
    for (const Change& ch : *changes) if (ch.word == CLASS) mem_write32(WEAPON_SET_RECORD + 4 * CLASS, (u32)ch.value);
    c->r[5] = WEAPON_SET_RECORD;
    c->r[6] = WEAPON_SET_RECORD + 4 * CLASS;
}

// The effects of a shot are the game's choice by the shot's number, in three places that have just read it: v1 at GAME
// 8010BE04, what a shot leaves behind as it flies; a0 at ENG 800859BC, what shows where it leaves the weapon; v1 at
// GAME 8010C83C, what shows where it ends. The set gives a shot the number of the shot whose effect it has.
static void effect_of(u32& number, int which) {
    if (const std::vector<Change>* changes = changes_of(true, (int)number))
        for (const Change& ch : *changes) if (ch.word == which) { number = (u32)ch.value; return; }
}
void weapon_set_trail(CPU* c) { effect_of(c->r[3], TRAIL); }
void weapon_set_launch_effect(CPU* c) { effect_of(c->r[4], LAUNCH); }
void weapon_set_end_effect(CPU* c) { effect_of(c->r[3], END); }

// The weapon whose sounds a weapon has: another one's when the set says so
static u32 sounds_of(u32 weapon) {
    if (const std::vector<Change>* changes = changes_of(false, (int)weapon))
        for (const Change& ch : *changes) if (ch.word == SOUND) return (u32)ch.value;
    return weapon;
}

// SYS 8004033C (a3 the weapon): every sound of a weapon, the shot's, the one that lasts while it fires, the hit's, is
// chosen there by the weapon's number alone.
void weapon_set_sound(CPU* c) { c->r[7] = sounds_of(c->r[7] & 0xFFFFu); }

// SYS 8003F8A0: a battle loads the sounds of its weapons only. v1 is where the game reads which sounds weapon a1
// needs, in the table at a3 of a byte a weapon: those of the weapon it sounds like.
void weapon_set_sound_load(CPU* c) { c->r[3] = c->r[7] + sounds_of(c->r[5]); }
