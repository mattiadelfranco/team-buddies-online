// powerup_set.cpp - power-ups made of effects: each is a list of effects with a strength and a time of its own, and a unit
// has several at once.
//
// The game gives a unit one place for a power-up that lasts (unit::powerup, the toy it came from, and
// unit::powerup_ticks), and each power-up is a piece of its code (unit_powerup.cpp, by the toy's number). That stays as it is.
// Beside it the effects of these power-ups are kept in the port's memory (POWERUP_STATE, rec.h), and where the game asks a
// unit's place for one of its own power-ups (recomp/powerup.inc) an effect of the same kind answers too: so a unit can
// have a shield and be faster. The other effects are numbers: speed, damage taken, time between shots, life each second.
//
// Online every machine must work out the same, so all that changes is in the game's memory and in whole numbers. Without
// such a power-up in the battle nothing is written.
#include "powerup_set.h"
#include <algorithm>
#include <cstdlib>
#include "game/battle/memory/game_records.h"
#include "game/console/psx.h"
#include "game/recompiled/rec.h"
#include "game/recompiled/region.h"
#include "game/battle/weapons/weapon_set.h"

s32 g_powerups = 0;

namespace {

// ------------------------------------------------------------------ the kinds of effect
// Those that the game's own power-ups have too go by the number of that power-up's toy, so that a question of the game's
// code ("has it the shield, 68?") finds them. The others have the numbers below, which no such toy has.
enum EffectKind : u32 {
    NO_EFFECT = 0,
    SPEED = 1,             // percent more
    DAMAGE_TAKEN = 2,      // percent more
    RELOAD = 3,            // percent more time between shots
    LIFE_PER_SECOND = 4,   // points
    HEAL = 5,              // points, at once
    AMMO = 6,              // rounds, at once
    BASE_LIFE = 7,         // points for the team's base, at once
    FREEZE = 8,            // at once
    TELEPORT = 9,          // at once
};

// how a kind is written in a weapons.json
struct EffectName {
    const char* name;
    u32 kind;
    const char* amount;    // the field that holds its strength, null: it has none
    int lowest, highest;   // what that field may be
    bool lasts;            // it may have "seconds"
};
const EffectName EFFECT_NAMES[] = {
    {"speed", SPEED, "percent", -90, 200, true},
    {"damage_taken", DAMAGE_TAKEN, "percent", -100, 400, true},
    {"reload", RELOAD, "percent", -90, 400, true},
    {"life_per_second", LIFE_PER_SECOND, "points", -1000, 1000, true},
    {"heal", HEAL, "points", 1, 9999, false},
    {"ammo", AMMO, "points", 1, 500, false},
    {"base_life", BASE_LIFE, "points", 1, 9999, false},
    {"freeze", FREEZE, nullptr, 0, 0, false},
    {"teleport", TELEPORT, nullptr, 0, 0, false},
    {"fast_feet", toy::FAST_FEET, nullptr, 0, 0, true},
    {"frenzy", toy::GUN_FRENZY, nullptr, 0, 0, true},
    {"shield", toy::SHIELD, nullptr, 0, 0, true},
    {"jet_pack", toy::JET_PACK, nullptr, 0, 0, true},
    {"rocket_boots", toy::ROCKET_BOOTS, nullptr, 0, 0, true},
    {"super_vision", toy::SUPER_VISION, nullptr, 0, 0, true},
    {"phreak", toy::PHREAK, nullptr, 0, 0, true},
    {"fishy", toy::FISHY, nullptr, 0, 0, true},
    {"heavy_boots", toy::HEAVY_BOOTS, nullptr, 0, 0, true},
};

const int FIRST_NEW_POWERUP = 23, LAST_NEW_POWERUP = 255;   // the disc's are 0 to 22
const int LONGEST_SECONDS = 1000;
const int TICKS_PER_SECOND = 25;
const u32 UNTIL_DEATH = 0xFFFF;                             // as the ticks left: they are not counted down

// ------------------------------------------------------------------ the game's routines used here
const u32 GIVE_LIFE = ra(0x80075FD0u);         // (thing, points)
const u32 GIVE_AMMO = ra(0x80077BD4u);         // (unit, rounds)
const u32 CHILL = ra(0x80076714u);             // (unit, points below 0, 0): colder by so much, until it is a block of ice
const u32 SET_ATTITUDE = ra(0x800CCD58u);      // (mind, attitude, how strongly)
const u32 PLAY_SOUND = ra(0x800402E0u);        // (sound, position, volume)

const u32 POWERUP_SOUND = 11, FULL_VOLUME = 4095;
const s32 POWERUP_CHILL = -300;                // the game's freeze gives it twice
const u32 POWERUP_ATTITUDE_STRENGTH = 75;

std::map<int, PowerupToy> s_toys;              // the battle's toys that give one of these power-ups, by number

// ------------------------------------------------------------------ the effects a unit has, in POWERUP_STATE
// A unit's record: the unit, a word not used, then a row of effects. A record whose unit is 0 is free.
namespace record {
const u32 SIZE = 64, FIRST_EFFECT = 8;
constexpr Field<u32> unit{0};
}
namespace effect {
const u32 SIZE = 8;
constexpr Field<u8> kind{0};                   // NO_EFFECT: this place is free
constexpr Field<u8> toy{1};                    // the toy it came from
constexpr Field<s16> amount{2};
constexpr Field<u16> ticks_left{4};
constexpr Field<u16> ticks_to_second{6};       // for what happens once a second
}
const u32 RECORDS = POWERUP_STATE_BYTES / record::SIZE;
const u32 EFFECTS_PER_UNIT = (record::SIZE - record::FIRST_EFFECT) / effect::SIZE;

// the places for effects of a unit's record, to go through with a for; none when the unit has no record (0)
struct EffectPlaces {
    struct Place {
        u32 address;
        u32 operator*() const { return address; }
        void operator++() { address += effect::SIZE; }
        bool operator!=(const Place& other) const { return address != other.address; }
    };
    u32 unit_record;
    Place begin() const { return {unit_record ? unit_record + record::FIRST_EFFECT : 0}; }
    Place end() const { return {unit_record ? unit_record + record::SIZE : 0}; }
};

// the record of a unit, 0 when it has none; of unit 0: the first free one
u32 record_of(u32 unit) {
    for (u32 i = 0; i < RECORDS; i++) {
        const u32 at = POWERUP_STATE + i * record::SIZE;
        if (record::unit(at) == unit) return at;
    }
    return 0;
}

void clear(u32 address, u32 bytes) {
    for (u32 i = 0; i < bytes; i += 4) mem_write32(address + i, 0);
}

// how long the longest effect of a kind still lasts on a unit, 0: it has none
u32 longest_left(u32 unit, u32 kind) {
    u32 longest = 0;
    for (const u32 place : EffectPlaces{record_of(unit)})
        if (effect::kind(place) == kind) longest = std::max<u32>(longest, effect::ticks_left(place));
    return longest;
}

// what the effects of a kind on a unit add up to
s32 total_amount(u32 unit, u32 kind) {
    s32 total = 0;
    for (const u32 place : EffectPlaces{record_of(unit)})
        if (effect::kind(place) == kind) total += effect::amount(place);
    return total;
}

// ------------------------------------------------------------------ reading a weapons.json
bool is_whole(const tbmap::Json& value, int lowest, int highest) {
    if (value.kind != tbmap::Json::NUM) return false;
    if (value.num != (double)(long)value.num) return false;
    return value.num >= lowest && value.num <= highest;
}

const EffectName* effect_named(const tbmap::Json* name) {
    if (!name || name->kind != tbmap::Json::STR) return nullptr;
    for (const EffectName& known : EFFECT_NAMES)
        if (name->str == known.name) return &known;
    return nullptr;
}

// One field of an effect, other than its name. An error's text is what is wrong, without where; empty: none.
std::string read_effect_field(const EffectName& known, const std::string& field, const tbmap::Json& value, PowerupEffect& out) {
    if (known.amount && field == known.amount) {
        if (!is_whole(value, known.lowest, known.highest))
            return "\"" + field + "\" of " + known.name + " must be a whole number from " + std::to_string(known.lowest) + " to " +
                   std::to_string(known.highest);
        out.amount = (int)value.num;
        return "";
    }
    if (known.lasts && field == "seconds") {
        if (!is_whole(value, 1, LONGEST_SECONDS)) return "\"seconds\" must be a whole number from 1 to " + std::to_string(LONGEST_SECONDS);
        out.ticks = (u32)value.num * TICKS_PER_SECOND;
        return "";
    }
    if (field == "for") {
        const bool team = value.kind == tbmap::Json::STR && value.str == "team";
        const bool self = value.kind == tbmap::Json::STR && value.str == "self";
        if (!team && !self) return "\"for\" must be \"self\" or \"team\"";
        out.team = team;
        return "";
    }
    return std::string(known.name) + " has no field \"" + field + "\"";
}

// one of the "effects" of a power-up; the error's text is as above
std::string read_effect(const tbmap::Json& json, PowerupEffect& out) {
    const EffectName* known = effect_named(json.get("effect"));
    if (!known) return "an effect without an \"effect\" this version knows";
    out.kind = (int)known->kind;
    for (const auto& [field, value] : json.obj) {
        if (field == "effect") continue;
        const std::string wrong = read_effect_field(*known, field, value, out);
        if (!wrong.empty()) return wrong;
    }
    if (known->amount && !json.get(known->amount)) return std::string(known->name) + " needs \"" + known->amount + "\"";
    if (known->lasts && !out.ticks) out.ticks = UNTIL_DEATH;
    return "";
}

// a power-up's number, the key it has in "powerups"
bool read_powerup_number(const std::string& key, int& out) {
    char* end = nullptr;
    const long number = strtol(key.c_str(), &end, 10);
    if (key.empty() || *end || number < FIRST_NEW_POWERUP || number > LAST_NEW_POWERUP) return false;
    out = (int)number;
    return true;
}

// ------------------------------------------------------------------ giving effects to a unit
bool in_ram(u32 address) { return address >= 0x80000000u && address < 0x80000000u + RAM_BYTES && !(address & 3); }

// calls a routine of the game in the middle of another one, which finds its registers as they were
void call_game(CPU* c, u32 routine, u32 first, u32 second, u32 third) {
    const u32 STACK_ROOM = 64;   // the caller's own words at its stack pointer stay out of the routine's way
    const CPU before = *c;
    c->r[4] = first;
    c->r[5] = second;
    c->r[6] = third;
    c->r[29] -= STACK_ROOM;
    rt_call(c, routine);
    *c = before;
}

// The place for a new effect in a unit's record: that of the same effect from the same toy, which so starts again, or
// else the one nearest its end. A free place has no ticks left, so it comes first.
u32 place_for(u32 unit_record, u32 toy, u32 kind) {
    u32 nearest_end = unit_record + record::FIRST_EFFECT;
    u32 same = 0;
    for (const u32 place : EffectPlaces{unit_record}) {
        if (effect::kind(place) == kind && effect::toy(place) == toy) same = place;
        if (effect::ticks_left(place) < effect::ticks_left(nearest_end)) nearest_end = place;
    }
    return same ? same : nearest_end;
}

// an effect that lasts begins on a unit
void begin_effect(CPU* c, u32 unit, u32 toy, const PowerupEffect& given) {
    u32 unit_record = record_of(unit);
    if (!unit_record) unit_record = record_of(0);
    if (!unit_record) return;
    record::unit.set(unit_record, unit);

    const u32 kind = (u32)given.kind;
    const u32 place = place_for(unit_record, toy, kind);
    effect::kind.set(place, (u8)kind);
    effect::toy.set(place, (u8)toy);
    effect::amount.set(place, (s16)given.amount);
    effect::ticks_left.set(place, (u16)given.ticks);
    effect::ticks_to_second.set(place, TICKS_PER_SECOND);

    // a computer's buddy that feels strong goes on the attack, as with the game's own two (begin_powerup, unit_powerup.cpp)
    const bool strong = kind == toy::SHIELD || kind == toy::GUN_FRENZY;
    if (strong && unit::control(unit) == unit::BY_COMPUTER) {
        const u32 its_mind = unit + unit::MIND;
        call_game(c, SET_ATTITUDE, its_mind, mind::ON_THE_ATTACK, POWERUP_ATTITUDE_STRENGTH);
        mind::attitude_given.set(its_mind, mind::ON_THE_ATTACK);
    }
}

// as the game's own (heal_base, unit_powerup.cpp): what stands at the team's base has the base's life
void heal_base(CPU* c, u32 unit, u32 points) {
    const u32 team = unit::team(unit);
    const u32 pad = in_ram(team) ? team::pad(team) : 0;
    const u32 base_thing = in_ram(pad) ? pad::base_thing(pad) : 0;
    if (in_ram(base_thing)) call_game(c, GIVE_LIFE, base_thing, points, 0);
}

void give_effect(CPU* c, u32 unit, u32 toy, const PowerupEffect& given) {
    const u32 amount = (u32)given.amount;
    switch (given.kind) {
    case HEAL:
        call_game(c, GIVE_LIFE, unit, amount, 0);
        break;
    case AMMO:
        call_game(c, GIVE_AMMO, unit, amount, 0);
        break;
    case BASE_LIFE:
        heal_base(c, unit, amount);
        break;
    case FREEZE:     // twice, as the game's own (freeze, unit_powerup.cpp)
        call_game(c, CHILL, unit, (u32)POWERUP_CHILL, 0);
        call_game(c, CHILL, unit, (u32)POWERUP_CHILL, 0);
        break;
    case TELEPORT:   // as the game's own (unit_powerup.cpp): the unit's next steps do the rest
        unit::leaving_steps.set(unit, 0);
        unit::effect_flags.set(unit, unit::effect_flags(unit) | unit::TELEPORTS);
        break;
    default:
        begin_effect(c, unit, toy, given);
    }
}

// the same effect for the others of the unit's team
void give_effect_to_mates(CPU* c, u32 unit, u32 toy, const PowerupEffect& given) {
    const u32 team = unit::team(unit);
    if (!in_ram(team)) return;
    for (u32 i = 0; i < team::UNIT_PLACES; i++) {
        const u32 mate = team::units(team, i);
        if (mate != unit && in_ram(mate) && unit::team(mate) == team) give_effect(c, mate, toy, given);
    }
}

// ------------------------------------------------------------------ a step of the rules
// Life that comes or goes once a second. It can hurt but not kill: a point of life stays.
void life_per_second_step(u32 unit, u32 place) {
    const u16 wait = (u16)(effect::ticks_to_second(place) - 1);
    if (wait) {
        effect::ticks_to_second.set(place, wait);
        return;
    }
    effect::ticks_to_second.set(place, TICKS_PER_SECOND);
    const s32 life = unit::life(unit), hurt = unit::hurt(unit);
    if (hurt >= life) return;   // it is dying
    unit::hurt.set(unit, (s16)std::clamp(hurt - effect::amount(place), 0, life - 1));
}

// one step less for an effect; false: that was its last
bool count_down(u32 place) {
    const u32 ticks_left = effect::ticks_left(place);
    if (ticks_left == UNTIL_DEATH) return true;
    if (ticks_left <= 1) {
        clear(place, effect::SIZE);
        return false;
    }
    effect::ticks_left.set(place, (u16)(ticks_left - 1));
    return true;
}

// so many percent of a number of the game's; 100 leaves it as it is
s32 percent_of(s32 number, s32 percent) { return number * percent / 100; }

} // namespace

// "powerups" of a weapons.json: by number, each with its "effects"
bool powerups_read(const tbmap::Json* section, std::map<int, Powerup>& out, std::string& err) {
    if (!section) return true;
    if (section->kind != tbmap::Json::OBJ) {
        err = "\"powerups\" is not an object";
        return false;
    }
    for (const auto& [key, powerup] : section->obj) {
        int number;
        if (!read_powerup_number(key, number)) {
            err = "powerups: no number " + key;
            return false;
        }
        const tbmap::Json* effects = powerup.get("effects");
        const bool is_list = effects && effects->kind == tbmap::Json::ARR;
        if (powerup.obj.size() != 1 || !is_list || effects->arr.empty() || effects->arr.size() > EFFECTS_PER_UNIT) {
            err = "powerups " + key + ": it must have \"effects\", a list of 1 to " + std::to_string(EFFECTS_PER_UNIT);
            return false;
        }
        for (const tbmap::Json& json : effects->arr) {
            PowerupEffect given;
            const std::string wrong = read_effect(json, given);
            if (!wrong.empty()) {
                err = "powerups " + key + ": " + wrong;
                return false;
            }
            out[number].push_back(given);
        }
    }
    return true;
}

// ENG 80074C60: a battle is being laid out. Its power-ups are those of the weapon set it is played with.
void powerup_battle() {
    if (g_powerups) clear(POWERUP_STATE, POWERUP_STATE_BYTES);
    s_toys = weapon_set_powerups();
    g_powerups = !s_toys.empty();
    if (g_powerups) plog("powerups: %zu toys give one of the set's\n", s_toys.size());
}

int powerup_look(int toy) {
    const auto found = s_toys.find(toy);
    return found == s_toys.end() ? toy : found->second.look;
}

// What is left to the caller is the sign with the toy's picture
bool powerup_take_of_set(CPU* c, u32 unit, u32 toy) {
    if (!g_powerups) return false;
    const auto found = s_toys.find((int)toy);
    if (found == s_toys.end()) return false;

    for (const PowerupEffect& given : found->second.effects) {
        give_effect(c, unit, toy, given);
        // the team has one base: its life comes once, not once for each buddy
        if (given.team && given.kind != BASE_LIFE) give_effect_to_mates(c, unit, toy, given);
    }
    call_game(c, PLAY_SOUND, POWERUP_SOUND, unit::x.at(unit), FULL_VOLUME);
    plog("powerups: unit %08X takes toy %u\n", unit, toy);
    return true;
}

// ENG 80060864, in the game's own routine (unit_powerup.cpp has the port's): the unit is in s1, the toy's number in s3
bool powerup_take(CPU* c) { return powerup_take_of_set(c, c->r[17], c->r[19]); }

// ENG 8005F8E0: a unit's step, where the game counts its own power-up down
void powerup_tick(u32 unit) {
    if (!g_powerups) return;
    const u32 unit_record = record_of(unit);
    if (!unit_record) return;
    bool some_left = false;
    for (const u32 place : EffectPlaces{unit_record}) {
        const u32 kind = effect::kind(place);
        if (kind == NO_EFFECT) continue;
        if (kind == LIFE_PER_SECOND) life_per_second_step(unit, place);
        if (count_down(place)) some_left = true;
    }
    if (!some_left) record::unit.set(unit_record, 0);
}

// a unit begins, has been teleported by its power-up, or dies of the Armageddon barrel: it has no effects
void powerup_drop(u32 unit) {
    if (!g_powerups) return;
    if (const u32 unit_record = record_of(unit)) clear(unit_record, record::SIZE);
}

// The game looks for one of up to three of its power-ups (0: no toy) on a unit whose own place holds `own`. Gives that
// back when it is one of them, or else the first that an effect stands for.
u32 powerup_among(u32 unit, u32 own, u32 first, u32 second, u32 third) {
    if (own == first || own == second || own == third) return own;
    for (const u32 toy : {first, second, third})
        if (toy && longest_left(unit, toy)) return toy;
    return own;
}

// for how many steps a unit still has the power-up of this toy, its own or an effect
u32 powerup_ticks(u32 unit, u32 toy) {
    const bool own = (u16)unit::powerup(unit) == toy;
    return own ? unit::powerup_ticks(unit) : longest_left(unit, toy);
}

// a unit's top speed with its effects: never below a tenth, or it would stand still for good
u32 powerup_speed_of(u32 unit, u32 speed) {
    const s32 percent = std::max(100 + total_amount(unit, SPEED), 10);
    return (u32)std::min(percent_of((s32)speed, percent), 0xFFFF);
}

// the steps until its weapon shoots again: at least one, and never below a tenth of the game's
u32 powerup_reload_of(u32 unit, u32 ticks) {
    const s32 percent = std::max(100 + total_amount(unit, RELOAD), 10);
    return (u32)std::clamp(percent_of((s32)ticks, percent), 1, 0xFFFF);
}

// The damage of a hit on it. At -100 percent a hit does nothing; above that it takes a point at least.
u32 powerup_damage_of(u32 unit, u32 damage) {
    const s32 percent = std::max(100 + total_amount(unit, DAMAGE_TAKEN), 0);
    if (!percent) return 0;
    const u32 taken = (u32)((u64)damage * (u32)percent / 100);   // 64 bits: a kill at once is a very large number
    return std::max(taken, 1u);
}

// for its sign in the HUD: the toy of the effect that lasts longest, -1 none or while the sign blinks off
int powerup_toy_shown(u32 unit) {
    if (!g_powerups) return -1;
    int shown = -1;
    u32 longest = 0;
    for (const u32 place : EffectPlaces{record_of(unit)}) {
        const u32 ticks_left = effect::ticks_left(place);
        if (ticks_left > longest && powerup_sign_shows(ticks_left)) {
            longest = ticks_left;
            shown = effect::toy(place);
        }
    }
    return shown;
}
