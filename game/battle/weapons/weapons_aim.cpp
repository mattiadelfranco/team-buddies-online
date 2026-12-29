// weapons_aim.cpp - the rewrite, family OURS_WEAPONS: where in the world a weapon's shots come out, and what the boss's
// weapon does without a shot: it sucks in the unit it has hold of, sheep above all, and sparks as it loads.
//
// Each routine here stands for one of the game's (recomp/weapons.inc) and leaves the same memory.
#include "weapons.h"
#include <algorithm>
#include <cstdlib>

namespace weapons {
using namespace shots;

namespace {

const u32 TEXTS = ra(0x80046B14u);                // -> the level's texts, the address of each
constexpr u32 TEXT_SUCKED = 912;                  // in there: "SHEEP SUCKED"
const u32 MESSAGE = ra(0x800C049Cu);              // the text on the screen
const u32 BOSS_PICTURES_AT = ra(0x8011A3A0u);     // where in the world the boss's two flat pictures are, a position each
const u32 FROM_BOSS = ra(0x800C7A58u), TO_BOSS = ra(0x800C7A60u);   // the ways its sparks go, before it is turned

// ---- the game's routines used here, with what they take
const u32 ROUTINE_NEW_EFFECT = ra(0x80084314u);   // (): the record of a new effect, 0 when there are too many
const u32 ROUTINE_MAKE_SPARK = ra(0x80086F1Cu);   // (an effect, where, how it moves, its size): the effect
const u32 ROUTINE_PULL = ra(0x8005E780u);         // (a unit, to where, how hard)
const u32 ROUTINE_HEAL = ra(0x80075FD0u);         // (a thing, how much life it gets back)

constexpr u32 PLACE_BYTES = 8;                    // three numbers and two bytes that the game copies along
constexpr u32 GREY = 0x808080;
constexpr u32 SPARK_LOOK = 89;                    // the look after it is a second one

s32 chance(u32 most) { return (s32)(random_number() & most); }   // `most` is a power of two less one

// a way with something added to it by chance: to one side, upwards and ahead
Vector scattered(const Vector& way) {
    constexpr u32 MOST = 31;
    const s32 aside = chance(MOST), up = chance(MOST), ahead = chance(MOST);
    return {way.x + aside, way.y - up, way.z + ahead};
}

// out: the spark, 0 when there are too many effects
u32 show_spark(CPU* c, u32 place_at, const Vector& way) {
    constexpr u32 SMALLEST = 150, MOST_MORE = 63;
    const StackRoom room(c, PLACE_BYTES);
    write_vector(room.address(), way);
    mem_write16(room.address() + 6, 0);
    const u32 effect = call_game(c, ROUTINE_NEW_EFFECT);
    const u32 size = SMALLEST + (u32)chance(MOST_MORE);
    const u32 spark = call_game(c, ROUTINE_MAKE_SPARK, effect, place_at, room.address(), size);
    if (spark) seen_effect::primitive.set(spark, (u8)(seen_effect::primitive(spark) & ~seen_effect::SEE_THROUGH));
    return spark;
}

bool turns_on_mount(u32 the_vehicle, u32 the_weapon) {
    const u32 type = vehicle::type(the_vehicle);
    return (the_weapon == vehicle::weapon(the_vehicle) && vehicle_type::weapon_turns(type)) ||
           (the_weapon == vehicle::second_weapon(the_vehicle) && vehicle_type::second_weapon_turns(type));
}

}

// Finds where the next shot comes out: the middle of a barrel, tilted and turned as its owner aims.
// A unit holds the weapon by one of its parts, which is where its arms tilt it around; the game takes the number of the
// unit's second hand among its bones for the number of that part. On a vehicle the barrel is a part of the vehicle.
void place_muzzle(CPU* c, u32 the_weapon) {
    const u32 owner = weapon::owner(the_weapon);
    if (!owner) return;
    const bool on_vehicle = kind_of_thing(c, owner) == KIND_VEHICLE;
    const Parts parts = parts_of(weapon::model(on_vehicle ? owner : the_weapon));
    const Vector barrel = get(mesh_part::middle, part_at(parts, weapon::barrels(the_weapon, weapon::barrel(the_weapon))));

    Vector held_at = {0, 0, 0}, around = vector_at(owner + unit::POSITION);
    if (!on_vehicle) held_at = get(mesh_part::middle, part_at(parts, unit::striking_bones(owner, 1)));
    else if (turns_on_mount(owner, the_weapon)) around = get(vehicle::mount, owner);

    const Vector out = {(s16)(barrel.x - held_at.x), (s16)(barrel.y - held_at.y), (s16)(barrel.z - held_at.z)};
    weapon::muzzle_out.set(the_weapon, (u32)std::max(abs(out.x), abs(out.z)));
    const Vector tilted = turned(unit::aim_tilt, owner, out, {0, 0, 0});
    const Vector ahead = turned(unit::body_turn, owner, tilted, {0, 0, 0});
    const Vector from_owner = turned(unit::body_turn, owner, held_at, ahead);
    set(weapon::muzzle, the_weapon, {from_owner.x + around.x, from_owner.y + around.y, from_owner.z + around.z});
}

// The boss's weapon pulls the unit it has hold of to its muzzle, harder the longer it lasts. Once there
// the unit is gone, and the boss has some life back.
void pull_in(CPU* c, u32 the_weapon) {
    constexpr u32 HARDER_IN_A_STEP = 64, HARDEST = 4096, LIFE_BACK = 25, STEPS_OF_REST = 25;
    constexpr s32 NEAR_SQUARED = 0xFFFF;
    const u32 held = weapon::held_unit(the_weapon);
    if (!held) {
        if (number_of(the_weapon) == BOSS_WEAPON) stop_sound(the_weapon);
        return;
    }
    const u32 since = mem_read32(BATTLE_CLOCK) - weapon::held_since(the_weapon);
    const Vector unit_at = vector_at(held + unit::POSITION), muzzle = get(weapon::muzzle, the_weapon);
    const s32 x = apart(unit_at.x, muzzle.x), z = apart(unit_at.z, muzzle.z);
    if ((s32)((u32)(x * x) + (u32)(z * z)) > NEAR_SQUARED) {
        call_game(c, ROUTINE_PULL, held, weapon::muzzle.at(the_weapon, 0), std::min(since * HARDER_IN_A_STEP, HARDEST));
        return;
    }
    show_sucked_in(c, the_weapon);
    stop_sound(the_weapon);
    play_sound(sounds::LOADING, the_weapon);
    mem_write32(MESSAGE, mem_read32(mem_read32(TEXTS) + TEXT_SUCKED));
    call_game(c, ROUTINE_HEAL, weapon::owner(the_weapon), LIFE_BACK);
    weapon::pause.set(the_weapon, STEPS_OF_REST);
    type_of_thing(held).end(c, held, true);
}

// A unit was sucked in: sparks come out at the two places of the boss where its pictures are.
void show_sucked_in(CPU* c, u32 the_weapon) {
    constexpr u32 PICTURES = 2, SPARKS = 4;
    const Vector way = turned(unit::turned, weapon::owner(the_weapon), vector_at(FROM_BOSS), {0, 0, 0});
    for (u32 picture = 0; picture < PICTURES; picture++) {
        for (u32 i = 0; i < SPARKS; i++) {
            const u32 spark = show_spark(c, BOSS_PICTURES_AT + picture * position::SIZE, scattered(way));
            if (!spark) continue;
            seen_effect::look.set(spark, (u8)(SPARK_LOOK + chance(1)));
            seen_effect::colour.set(spark, GREY);
        }
    }
}

// The boss's weapon is about to be ready again: now and then sparks around its muzzle.
void show_ready(CPU* c, u32 the_weapon) {
    constexpr s32 RADIUS = 128;
    constexpr u32 SPARKS = 4, ANY_ANGLE = 4095;
    const Vector muzzle = get(weapon::muzzle, the_weapon);
    const bool now = random_number() & SPARKS;      // every second time
    const Vector way = turned(unit::turned, weapon::owner(the_weapon), vector_at(TO_BOSS), {0, 0, 0});
    if (!now) return;
    for (u32 i = 0; i < SPARKS; i++) {
        const s32 angle = chance(ANY_ANGLE), up = chance(ANY_ANGLE) * RADIUS >> 12;
        const StackRoom room(c, PLACE_BYTES);
        write_vector(room.address(), {muzzle.x + (RADIUS * sine(angle) >> 12), muzzle.y - up, muzzle.z + (RADIUS * cosine(angle) >> 12)});
        mem_write16(room.address() + 6, 0);
        const u32 spark = show_spark(c, room.address(), scattered(way));
        if (!spark) continue;
        seen_effect::look.set(spark, SPARK_LOOK);
        seen_effect::colour.set(spark, GREY);
        seen_effect::turn_speed.set(spark, 1);
    }
}

// ---------------------------------------------------------------- still called by their addresses (recomp/weapons.inc)
void place_muzzle(CPU* c) { place_muzzle(c, c->r[4]); }      // GAME 80106218
void pull_in(CPU* c) { pull_in(c, c->r[4]); }                // GAME 80106758
void show_sucked_in(CPU* c) { show_sucked_in(c, c->r[4]); }  // GAME 80106984
void show_ready(CPU* c) { show_ready(c, c->r[4]); }          // GAME 80106B44

}
