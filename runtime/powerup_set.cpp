// powerup_set.cpp - power-ups made of effects: each is a list of effects with a strength and a time of its own, and a unit
// has several at once.
//
// The game gives a unit one place for a power-up that lasts (+820 the toy, -1 none; +822 the ticks left, 25 a second), and
// each power-up is a piece of its code (ENG 80060760, by the toy's number). That stays as it is. Beside it the effects of
// these power-ups are kept in the port's memory (POWERUP_STATE, rec.h), and where the game asks a unit's place for one of
// its own power-ups (recomp/powerup.inc) an effect of the same kind answers too: so a unit can have a shield and be faster.
// The other effects are numbers: speed, damage taken, time between shots, life each second.
//
// All that changes is in the game's memory and in whole numbers. Without such a power-up in the battle nothing is written.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>
#include "psx.h"
#include "rec.h"
#include "region.h"
#include "tbmap.h"

s32 g_powerups = 0;

namespace {

const u32 UNIT_LIFE = 176, UNIT_HURT = 178, UNIT_FLAGS = 200, UNIT_KIND = 768, UNIT_TEAM = 792, UNIT_TOY = 820, UNIT_LEFT = 822;
const u32 TEAM_UNITS = 56, TEAM_PLACES = 6, TEAM_BASE = 216, BASE_LIFE = 312;
const u32 COMPUTER = 2;             // UNIT_KIND
const int SECOND = 25;              // ticks
const u32 ENDLESS = 0xFFFF;         // ticks left: until the unit dies

// the kinds of effect; from 64 on they are the game's own power-ups, by the toy's number
enum Kind { SPEED = 1, DAMAGE, RELOAD, LIFE, HEAL, AMMO, BASE, FREEZE, TELEPORT, FRENZY = 65, SHIELD = 68 };
struct Name {
    const char* name;
    int kind;
    const char* amount;             // the field of its strength, null: it has none
    int low, high;
    bool lasts;
};
const Name k_names[] = {
    {"speed", SPEED, "percent", -90, 200, true},          {"damage_taken", DAMAGE, "percent", -100, 400, true},
    {"reload", RELOAD, "percent", -90, 400, true},        {"life_per_second", LIFE, "points", -1000, 1000, true},
    {"heal", HEAL, "points", 1, 9999, false},             {"ammo", AMMO, "points", 1, 500, false},
    {"base_life", BASE, "points", 1, 9999, false},        {"freeze", FREEZE, nullptr, 0, 0, false},
    {"teleport", TELEPORT, nullptr, 0, 0, false},         {"fast_feet", 64, nullptr, 0, 0, true},
    {"frenzy", FRENZY, nullptr, 0, 0, true},              {"shield", SHIELD, nullptr, 0, 0, true},
    {"jet_pack", 69, nullptr, 0, 0, true},                {"rocket_boots", 70, nullptr, 0, 0, true},
    {"super_vision", 75, nullptr, 0, 0, true},            {"phreak", 79, nullptr, 0, 0, true},
    {"fishy", 80, nullptr, 0, 0, true},                   {"heavy_boots", 81, nullptr, 0, 0, true},
};

struct Effect { int kind = 0, amount = 0; u32 ticks = 0; bool team = false; };
using Powerup = std::vector<Effect>;
const int FIRST = 23, LAST = 255;   // the disc's power-ups are 0 to 22
const int TOYS = 256;

std::map<int, Powerup> s_powerups;  // by number
std::map<int, int> s_toys;          // the toy that gives it

// A unit's record in POWERUP_STATE: u32 the unit, u32 free, then its effects: u8 kind (0 none), u8 the toy it came from, s16 the
// strength, u16 the ticks left, u16 the ticks to the next second
const u32 RECORD = 64, RECORDS = POWERUP_STATE_BYTES / RECORD, HEAD = 8, EFFECT = 8, EFFECTS = (RECORD - HEAD) / EFFECT;

bool whole(const tbmap::Json* v, int low, int high) {
    return v && v->kind == tbmap::Json::NUM && v->num == (double)(long)v->num && v->num >= low && v->num <= high;
}

bool read_effect(const tbmap::Json& e, const std::string& of, Effect& out, std::string& err) {
    const tbmap::Json* what = e.get("effect");
    const Name* n = nullptr;
    if (what && what->kind == tbmap::Json::STR) for (const Name& k : k_names) if (what->str == k.name) n = &k;
    if (!n) { err = of + ": an effect without an \"effect\" this version knows"; return false; }
    out.kind = n->kind;
    for (const auto& [name, v] : e.obj) {
        if (name == "effect") continue;
        if (n->amount && name == n->amount) {
            if (!whole(&v, n->low, n->high)) {
                err = of + ": \"" + name + "\" of " + n->name + " must be a whole number from " + std::to_string(n->low) + " to " + std::to_string(n->high);
                return false;
            }
            out.amount = (int)v.num;
        } else if (n->lasts && name == "seconds") {
            if (!whole(&v, 1, 1000)) { err = of + ": \"seconds\" must be a whole number from 1 to 1000"; return false; }
            out.ticks = (u32)v.num * SECOND;
        } else if (name == "for") {
            if (v.kind != tbmap::Json::STR || (v.str != "self" && v.str != "team")) { err = of + ": \"for\" must be \"self\" or \"team\""; return false; }
            out.team = v.str == "team";
        } else { err = of + ": " + n->name + " has no field \"" + name + "\""; return false; }
    }
    if (n->amount && !e.get(n->amount)) { err = of + ": " + n->name + " needs \"" + n->amount + "\""; return false; }
    if (n->lasts && !out.ticks) out.ticks = ENDLESS;
    return true;
}

bool number_of(const std::string& key, int low, int high, int& out) {
    char* end = nullptr;
    const long n = strtol(key.c_str(), &end, 10);
    if (key.empty() || *end || n < low || n > high) return false;
    out = (int)n;
    return true;
}

// "powerups": by number, each with its "effects"; "toys": the toys whose "powerup" is one of them
bool read_powerups(const std::string& text, std::map<int, Powerup>& powerups, std::map<int, int>& toys, std::string& err) {
    tbmap::Json j;
    if (!tbmap::json_read(text, j) || j.kind != tbmap::Json::OBJ) { err = "not JSON"; return false; }
    if (const tbmap::Json* list = j.get("powerups")) {
        if (list->kind != tbmap::Json::OBJ) { err = "\"powerups\" is not an object"; return false; }
        for (const auto& [key, rec] : list->obj) {
            int id;
            const std::string of = "powerups " + key;
            if (!number_of(key, FIRST, LAST, id)) { err = "powerups: no number " + key; return false; }
            const tbmap::Json* effects = rec.get("effects");
            if (rec.kind != tbmap::Json::OBJ || rec.obj.size() != 1 || !effects || effects->kind != tbmap::Json::ARR || effects->arr.empty() ||
                effects->arr.size() > EFFECTS) {
                err = of + ": it must have \"effects\", a list of 1 to " + std::to_string(EFFECTS);
                return false;
            }
            Powerup p;
            for (const tbmap::Json& e : effects->arr) {
                Effect effect;
                if (!read_effect(e, of, effect, err)) return false;
                p.push_back(effect);
            }
            powerups[id] = p;
        }
    }
    if (const tbmap::Json* list = j.get("toys")) for (const auto& [key, rec] : list->obj) {
        const tbmap::Json* p = rec.get("powerup");
        if (!p) continue;   // a weapon toy (weapon_set.cpp)
        int id;
        if (!number_of(key, 0, TOYS - 1, id)) { err = "toys: no number " + key; return false; }
        if (!whole(p, FIRST, LAST) || !powerups.count((int)p->num)) { err = "toys " + key + ": \"powerup\" is not one of \"powerups\""; return false; }
        toys[id] = (int)p->num;
    }
    return true;
}

bool in_ram(u32 a) { return a >= 0x80000000u && a < 0x80000000u + RAM_BYTES && !(a & 3); }

u32 record_of(u32 unit) {
    for (u32 i = 0; i < RECORDS; i++) if (mem_read32(POWERUP_STATE + i * RECORD) == unit) return POWERUP_STATE + i * RECORD;
    return 0;
}

// the ticks left of the longest effect of a kind, 0: the unit has none
u32 left(u32 unit, u32 kind) {
    const u32 r = record_of(unit);
    u32 most = 0;
    if (r) for (u32 e = r + HEAD; e < r + RECORD; e += EFFECT) if (mem_read8(e) == kind) most = std::max(most, (u32)mem_read16(e + 4));
    return most;
}

// what a unit's effects of a kind add up to
s32 sum(u32 unit, u32 kind) {
    const u32 r = record_of(unit);
    s32 n = 0;
    if (r) for (u32 e = r + HEAD; e < r + RECORD; e += EFFECT) if (mem_read8(e) == kind) n += (s16)mem_read16(e + 2);
    return n;
}

void clear(u32 at, u32 bytes) { for (u32 i = 0; i < bytes; i += 4) mem_write32(at + i, 0); }

void give(CPU* c, u32 fn, u32 a0, u32 a1, u32 a2) {
    const CPU keep = *c;
    c->r[4] = a0;
    c->r[5] = a1;
    c->r[6] = a2;
    c->r[29] -= 64;
    rt_call(c, fn);
    *c = keep;
}

// An effect that lasts begins on a unit. The same one from the same toy starts again; with no place left the one nearest
// its end makes way.
void begin(CPU* c, u32 unit, u32 toy, const Effect& effect) {
    u32 r = record_of(unit);
    if (!r && !(r = record_of(0))) return;
    mem_write32(r, unit);
    u32 at = 0;
    for (u32 e = r + HEAD; e < r + RECORD; e += EFFECT) if (mem_read8(e) == (u32)effect.kind && mem_read8(e + 1) == toy) at = e;
    if (!at) {
        at = r + HEAD;
        for (u32 e = at; e < r + RECORD; e += EFFECT) if (mem_read16(e + 4) < mem_read16(at + 4)) at = e;   // a free one has 0
    }
    mem_write8(at, (u8)effect.kind);
    mem_write8(at + 1, (u8)toy);
    mem_write16(at + 2, (u16)effect.amount);
    mem_write16(at + 4, (u16)effect.ticks);
    mem_write16(at + 6, SECOND);
    // as ENG 80060EF0 does for these two: a computer's buddy goes on the attack
    if ((effect.kind == SHIELD || effect.kind == FRENZY) && mem_read32(unit + UNIT_KIND) == COMPUTER) {
        give(c, ra(0x800CCD58u), unit + 288, 3, 75);
        mem_write32(unit + 288 + 40, 3);
    }
}

void apply(CPU* c, u32 unit, u32 toy, const Effect& effect) {
    switch (effect.kind) {
    case HEAL: give(c, ra(0x80075FD0u), unit, (u32)effect.amount, 0); break;
    case AMMO: give(c, ra(0x80077BD4u), unit, (u32)effect.amount, 0); break;
    case BASE: {   // as the game's own (80060A24): what stands at the team's base has the life
        const u32 team = mem_read32(unit + UNIT_TEAM), base = in_ram(team) ? mem_read32(team + TEAM_BASE) : 0;
        const u32 thing = in_ram(base) ? mem_read32(base + BASE_LIFE) : 0;
        if (in_ram(thing)) give(c, ra(0x80075FD0u), thing, (u32)effect.amount, 0);
        break;
    }
    case FREEZE:   // twice, as the game's own (80060B04)
        for (int i = 0; i < 2; i++) give(c, ra(0x80076714u), unit, (u32)-300, 0);
        break;
    case TELEPORT:   // as the game's own (80060ABC)
        mem_write32(unit + 252, 0);
        mem_write32(unit + UNIT_FLAGS, mem_read32(unit + UNIT_FLAGS) | 2);
        break;
    default: begin(c, unit, toy, effect);
    }
}

} // namespace

// ENG 80074C60: a battle is being laid out. For now the power-ups are those of the file TB_POWERUPS names, in the battles
// off line that the launcher starts (as weapon_set.cpp: not in the story).
void powerup_battle() {
    if (g_powerups) clear(POWERUP_STATE, POWERUP_STATE_BYTES);
    g_powerups = 0;
    s_powerups.clear();
    s_toys.clear();
    const char* path = getenv("TB_POWERUPS");
    if (!path || !*path || netplay_active() || !g_quick.on) return;
    std::string text, err;
    if (FILE* f = fopen(path, "rb")) {
        char buf[4096];
        size_t n;
        while ((n = fread(buf, 1, sizeof buf, f)) > 0 && text.size() <= 1u << 20) text.append(buf, n);
        fclose(f);
    }
    if (!read_powerups(text, s_powerups, s_toys, err)) {
        s_toys.clear();
        plog("powerups: %s not used: %s\n", path, err.c_str());
        return;
    }
    g_powerups = !s_toys.empty();
    plog("powerups: %zu of its own, %zu toys give them\n", s_powerups.size(), s_toys.size());
}

// ENG 80060864: the unit (s1) takes a power-up, the toy s3. True: it is one of these and has done its work; what is left
// to the game is the sparkle with the toy's picture.
bool powerup_take(CPU* c) {
    if (!g_powerups) return false;
    const u32 unit = c->r[17], toy = c->r[19];
    const auto it = s_toys.find((int)toy);
    if (it == s_toys.end()) return false;
    const u32 team = mem_read32(unit + UNIT_TEAM);
    for (const Effect& effect : s_powerups[it->second]) {
        apply(c, unit, toy, effect);
        if (effect.team && in_ram(team)) for (u32 i = 0; i < TEAM_PLACES; i++) {
            const u32 other = mem_read32(team + TEAM_UNITS + 4 * i);
            if (other != unit && in_ram(other) && mem_read32(other + UNIT_TEAM) == team && effect.kind != BASE) apply(c, other, toy, effect);
        }
    }
    give(c, ra(0x800402E0u), 11, unit + 8, 4095);   // the sound of a power-up
    plog("powerups: unit %08X takes toy %u, power-up %d\n", unit, toy, it->second);
    return true;
}

// ENG 8005F8E0: a unit's tick, where the game counts its own power-up down
void powerup_tick(u32 unit) {
    const u32 r = g_powerups ? record_of(unit) : 0;
    if (!r) return;
    bool any = false;
    for (u32 e = r + HEAD; e < r + RECORD; e += EFFECT) {
        const u32 kind = mem_read8(e), ticks = mem_read16(e + 4);
        if (!kind) continue;
        if (kind == LIFE) {
            const u32 wait = mem_read16(e + 6) - 1u;
            mem_write16(e + 6, (u16)(wait ? wait : SECOND));
            // it can hurt but not kill: a point of life stays
            const s32 full = (s16)mem_read16(unit + UNIT_LIFE), hurt = (s16)mem_read16(unit + UNIT_HURT);
            if (!wait && hurt < full) mem_write16(unit + UNIT_HURT, (u16)std::clamp(hurt - (s16)mem_read16(e + 2), 0, full - 1));
        }
        if (ticks == ENDLESS || ticks > 1) {
            if (ticks != ENDLESS) mem_write16(e + 4, (u16)(ticks - 1));
            any = true;
        } else clear(e, EFFECT);
    }
    if (!any) mem_write32(r, 0);
}

// a unit begins (ENG 8005F110) or dies (ENG 80076D90, GAME 80105000)
void powerup_drop(u32 unit) {
    if (const u32 r = g_powerups ? record_of(unit) : 0) clear(r, RECORD);
}

u32 powerup_among(u32 unit, u32 own, u32 a, u32 b, u32 d) {
    if (own == a || own == b || own == d) return own;
    for (const u32 toy : {a, b, d}) if (toy && left(unit, toy)) return toy;
    return own;
}

u32 powerup_ticks(u32 unit, u32 toy) {
    return mem_read16(unit + UNIT_TOY) == toy ? mem_read16(unit + UNIT_LEFT) : left(unit, toy);
}

u32 powerup_speed_of(u32 unit, u32 speed) {
    return (u32)std::min<s32>((s32)speed * std::max(100 + sum(unit, SPEED), 10) / 100, 0xFFFF);
}

u32 powerup_reload_of(u32 unit, u32 ticks) {
    const s32 n = (s32)ticks * std::max(100 + sum(unit, RELOAD), 10) / 100;
    return (u32)std::clamp(n, 1, 0xFFFF);
}

u32 powerup_damage_of(u32 unit, u32 damage) {
    const s32 percent = std::max(100 + sum(unit, DAMAGE), 0);
    return percent ? std::max((u32)((u64)damage * (u32)percent / 100), 1u) : 0;
}

int powerup_toy_shown(u32 unit) {
    const u32 r = g_powerups ? record_of(unit) : 0;
    int toy = -1;
    u32 most = 0;
    if (r) for (u32 e = r + HEAD; e < r + RECORD; e += EFFECT)
        if (mem_read16(e + 4) > most && (mem_read16(e + 4) & 0xFFE1)) {   // it blinks near its end, as the game's
            most = mem_read16(e + 4);
            toy = mem_read8(e + 1);
        }
    return toy;
}
