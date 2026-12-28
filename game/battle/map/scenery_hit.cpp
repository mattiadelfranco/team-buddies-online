// scenery_hit.cpp - the rewrite, family OURS_SCENERY: something hits a thing of the scenery: a shot, a vehicle that rams it, the
// ball of a Bomb Ball battle.
#include "game/battle/sounds/battle_sounds.h"
#include "scenery.h"
#include "game/battle/maths/calculations.h"

namespace scenery_ours {
namespace {

const u32 ROUTINE_FLASH = ra(0x80076790u);       // (a thing, 1, 1)
const u32 ROUTINE_WARM = ra(0x80076714u);        // (a thing, degrees, 0): halfway from its warmth to that
const u32 ROUTINE_SPARKS_OF_SHOT = ra(0x8008591Cu);   // (a kind of thing, a shot): what is seen of a shot on one of that kind

// Places in the table of a thing's routines that shots::Method does not have
constexpr auto SORT = (shots::Method)thing::SORT;
constexpr shots::Method LOSES_LIFE = (shots::Method)9;     // (how much)
constexpr shots::Method HARM_OF_SHOT = (shots::Method)13;  // a shot's: how much life it takes

void hurt(CPU* c, u32 one, s32 harm) { shots::call_method(c, thing::routines(one), LOSES_LIFE, one, (u32)harm); }
s32 harm_of(CPU* c, u32 the_shot) { return (s32)shots::call_method(c, shot::routines(the_shot), HARM_OF_SHOT, the_shot); }
bool is_unharmed(u32 one) { return is_of_type_with(one, scenery_type::UNHARMED); }

// The team sees in its corner of the screen that something happened to its base
void show_event(u32 one) {
    if (const u32 base = scenery::base(one)) pad::event_at.set(base, mem_read32(BATTLE_TIME));
}

u32 team_of_gunner(u32 the_vehicle) {
    const u32 gunner = vehicle::gunner(the_vehicle);
    return gunner ? unit::team(gunner) : 0;
}

// Whom it will count for if the thing breaks. What burns by itself still counts for who set fire to it
void note_attacker(CPU* c, u32 one, u32 owner) {
    if ((s32)mem_read32(TEMPERATURE) * A_DEGREE < thing::warmth(one)) return;
    const u32 kind = shots::kind_of_thing(c, owner);
    if (kind == KIND_UNIT) scenery::attacker.set(one, unit::team(owner));
    else if (kind == KIND_VEHICLE) scenery::attacker.set(one, team_of_gunner(owner));
}

// Some types only what is warmer or colder than the place can hurt
bool is_hurt_by(u32 one, s32 shot_temperature) {
    const u32 type_flags = scenery_type::flags(scenery::type(one));
    if (!(type_flags & scenery_type::HURT_BY_WARMTH)) return true;
    const s32 temperature = (s32)mem_read32(TEMPERATURE);
    return shot_temperature < temperature || (shot_temperature > temperature && type_flags & scenery_type::HURT_BY_HEAT);
}

// Another team, one that a player steers someone of, is told by a siren that its base is attacked
void start_siren(CPU* c, u32 the_base, u32 owner) {
    constexpr u32 SIREN = 0;
    constexpr s32 QUIETLY = 20;
    const u32 sort = shots::call_method(c, thing::routines(owner), SORT, owner);
    const u32 attacker = sort == thing::UNIT ? unit::team(owner) : sort == thing::VEHICLE ? team_of_gunner(owner) : 0;
    const u32 its_team = team_of_base(the_base);
    if (!attacker || !its_team || attacker == its_team || !team::steered(its_team)) return;
    const u32 number = team::number(its_team);
    if (mem_read16(siren_steps_at(number))) return;
    mem_write32(siren_sound_at(number), sounds::play(SIREN, the_base + thing::POSITION, QUIETLY));
    mem_write16(siren_steps_at(number), 1);
}

// -> how hard it was hit
s32 harm_by_shot(CPU* c, u32 one, u32 the_shot) {
    s32 harm = harm_of(c, the_shot);
    const s32 shot_temperature = shot_type::temperature(shot::type(the_shot));
    if (is_hurt_by(one, shot_temperature)) hurt(c, one, harm);
    if (shot_temperature != (s32)mem_read32(TEMPERATURE)) {
        shots::call_game(c, ROUTINE_WARM, one, (u32)shot_temperature, 0);
        harm = std::max(harm, shot_temperature / 16);
    }
    if (has(one, scenery::BASE)) {
        show_event(one);
        if (const u32 owner = shot::owner(the_shot)) start_siren(c, one, owner);
    }
    return harm;
}

// -> how hard it was hit
s32 hit_by_shot(CPU* c, u32 one, u32 the_shot) {
    constexpr u32 SHAKES_ALL = 20, SHAKES_ALL_TOO = 17;   // two types of unit whose shots set anything swinging
    const u32 owner = shot::owner(the_shot);
    s32 harm = 0;
    if (owner) note_attacker(c, one, owner);
    if (!has(one, scenery::BASE_SIGN)) {
        if (has(one, scenery::CHARGER)) warn_other_chargers(one);
        if (!is_unharmed(one)) harm = harm_by_shot(c, one, the_shot);
    }
    if (owner && shots::kind_of_thing(c, owner) == KIND_UNIT) {
        const u32 number = unit_type::number(unit::type(owner));
        const bool is_buddy = shots::call_method(c, thing::routines(owner), SORT, owner) == thing::UNIT;
        if (is_buddy && unit::goal_unit(owner) == one) unit::not_hit_steps.set(owner, 0);
        else if (number == SHAKES_ALL || number == SHAKES_ALL_TOO) harm = harm_of(c, the_shot);
    }
    shots::call_game(c, ROUTINE_SPARKS_OF_SHOT, shots::kind_of_thing(c, one), the_shot);
    return harm;
}

// -> how hard it was hit
s32 hit_by_vehicle(CPU* c, u32 one, u32 the_vehicle) {
    constexpr s32 HARD = 40;
    const u32 ramming = vehicle::ramming(the_vehicle);
    const s32 harm = ramming == vehicle::RAMS ? vehicle_type::ram_force(vehicle::type(the_vehicle))
                   : ramming == vehicle::RAMS_HARD ? HARD : 0;
    if (is_unharmed(one)) return harm;
    hurt(c, one, harm);
    if (has(one, scenery::BASE)) show_event(one);
    return harm;
}

void hit_by_ball(CPU* c, u32 one) {
    constexpr s32 HARM = 30;
    if (!is_unharmed(one)) hurt(c, one, HARM);
}

// It leans over, away from what hit it
void set_swinging(u32 one, const Vector& blow, s32 harm) {
    constexpr s32 FASTEST = 2048;
    const auto push = [&](u32 axis, s32 direction) {
        const s32 speed = (s16)(scenery::lean(one, axis) + direction * harm / 64);
        scenery::lean.set(one, axis, (s16)std::clamp(speed, -FASTEST, FASTEST));
    };
    set_flag(scenery::flags, one, scenery::SLOPING);
    push(0, blow.x);
    push(1, blow.z);
}

// A tree drops a leaf for each 16 of its life that the blow has taken
void shed_leaves(CPU* c, u32 one, const Vector& blow, s32 harm) {
    constexpr u32 LIFE_OF_A_LEAF = 16;
    const u32 its_body = one + thing::BODY, left = (u32)life_left(one);
    const s32 radius = physics::radius_of(its_body);
    const StackRoom room(c, 2 * position::SIZE);
    const u32 place = room.address(), speed = room.at(position::SIZE);
    write_vector(place, {thing::x(one) + (blow.x * radius >> 12), middle_height(its_body), thing::z(one) + (blow.z * radius >> 12)});
    write_vector(speed, blow);
    for (u32 leaf = left / LIFE_OF_A_LEAF; leaf < (left + (u32)harm) / LIFE_OF_A_LEAF; leaf++)
        shots::call_game(c, ROUTINE_SHOW, LEAVES, place, speed);
}

} // namespace

// ENG 80091130 (it, what hits it)
void is_hit(CPU* c) {
    const u32 one = c->r[4], what = c->r[5];
    if (life_left(one) <= 0 || has(one, scenery::NO_TARGET | scenery::ON_SHARED_MAP)) return;
    shots::call_game(c, ROUTINE_FLASH, one, 1, 1);
    start_moving(one);

    s32 harm = 0;
    const u32 kind = shots::kind_of_thing(c, what);
    if (kind == KIND_SHOT) harm = hit_by_shot(c, one, what);
    else if (kind == KIND_VEHICLE) harm = hit_by_vehicle(c, one, what);
    else if (kind == KIND_CRATE && crate::flags(what) & crate::BALL) hit_by_ball(c, one);

    if (life_left(one) <= 0) return break_down(c, one);
    if (harm <= 0 || has(one, scenery::STIFF)) return;
    const s32 way_x = thing::x(one) - thing::x(what), way_z = thing::z(one) - thing::z(what);
    const s32 angle = maths::angle_of(way_x, way_z);
    const Vector blow = {-shots::sine(angle), 0, -shots::cosine(angle)};
    set_swinging(one, blow, harm);
    if (!has(one, scenery::WRECKED) && is_of_type_with(one, scenery_type::SHEDS_LEAVES)) shed_leaves(c, one, blow, harm);
}

} // namespace scenery_ours
