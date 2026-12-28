// ai_questions.cpp - what the computer's Buddies ask themselves about the world (ai.h, ai_senses.cpp).
//
// Each question answers with a number, which its sense turns into points. They look at the battle and change nothing,
// but for four: enemy_there forgets an enemy that can't be seen any more, pain_lately lets the pain fade, is_captain
// makes a captain where there is none, and luck takes one of the game's random numbers.
// A distance is always the distance on the ground, squared: that spares the game a root.
// What a field means was read from who writes it. Where that is not clear its name says only where it is ("half_304").
#include "ai.h"
#include <vector>

namespace ai {
namespace {

namespace routine {
// the game's routines the questions call: what each takes, and what it answers
constexpr u32 HEALTH_PERCENT = ra(0x80076914u);     // thing: its health, in hundredths of all it can have
constexpr u32 BASE_UNDER_CRATE = ra(0x800E91B0u);   // crate: the base whose pad it lies on, 0 none
constexpr u32 AREAS_AT = ra(0x800EC824u);           // place, where to list them: how many areas it lies in
constexpr u32 TREASURED_UNIT = ra(0x8007A74Cu);     // team: the unit it has to bring home or to guard, 0 none
constexpr u32 BODY_LOAD = ra(0x8006EC58u);          // body, 1: a number the physics keeps for what lies on it
constexpr u32 BODIES_AROUND = ra(0x8006C948u);      // body, where to list them: how many bodies are near it
constexpr u32 BODY_CROWDING = ra(0x8006E73Cu);      // body: how much is around it
constexpr u32 AREA_LETS_IN = ra(0x800ECE48u);       // area, type of unit: 1 if that type may be in it
constexpr u32 SEAT_OF = ra(0x800F3170u);            // vehicle, unit: the seat it is in, -1 none
constexpr u32 VEHICLE_CARRIES = ra(0x80102EC8u);    // vehicle: what it carries of its own, 0 nothing
constexpr u32 EMPTY_SEATS = ra(0x800F5B70u);        // vehicle: how many
constexpr u32 ENEMY_CAN_BE_HIT = ra(0x800CDF60u);   // mind: whether it could hit its enemy from here
constexpr u32 PAD_CRATES = ra(0x800E9CA0u);         // base: how many crates lie on its pad
constexpr u32 NEAREST_UNIT_OF = ra(0x8007A490u);    // unit, teams, their list, kind: the nearest unit of those teams
constexpr u32 FIRST_UNIT = ra(0x800E3960u);         // the first unit of the battle, 0 none
constexpr u32 NEXT_UNIT = ra(0x800E3E54u);          // unit: the one after it, the first again after the last
constexpr u32 FREE_CRATES = ra(0x800E4F14u);        // how many crates lie on no pad and in no hands
constexpr u32 NEAREST_CRATE_ZONE = ra(0x800E4DC8u); // where to write its place, place: the nearest with crates in it
constexpr u32 SPECIAL_CRATE = ra(0x800EA8A8u);      // the battle's special crate, 0 none
constexpr u32 MISSING_CRATE = ra(0x80079260u);      // team: where on the pad the next crate goes, -1 no such place
constexpr u32 BASE_PLACE = ra(0x800E939Cu);         // base, where to write it, which part of it
constexpr u32 PAD_SPECIAL_CRATE = ra(0x800E9C14u);  // base: 1 if a special crate lies on its pad
constexpr u32 SCENERY_LEFT = ra(0x80093158u);       // mark: how many things of the scenery with it still stand
constexpr u32 RANDOM = ra(0x80020984u);             // one of the game's random numbers
// team, thing: 1 if the thing is of one of the teams against it; for a vehicle its driver counts, for what was built its
// builder
constexpr u32 UNIT_OF_ENEMIES = ra(0x80079874u);
constexpr u32 VEHICLE_OF_ENEMIES = ra(0x8007990Cu);
constexpr u32 BUILT_OF_ENEMIES = ra(0x8007993Cu);
constexpr u32 UNIT_OF_ALLIES = ra(0x800799C0u);     // the same for its allies
constexpr u32 VEHICLE_OF_ALLIES = ra(0x80079A58u);
constexpr u32 BUILT_OF_ALLIES = ra(0x80079A88u);
constexpr u32 UNIT_OF_TEAM = ra(0x80079B0Cu);       // ... and for the team itself
constexpr u32 VEHICLE_OF_TEAM = ra(0x80079B6Cu);
constexpr u32 BUILT_OF_TEAM = ra(0x80079B9Cu);
}

// the game's data they look at
constexpr u32 COLD_LIMIT = ra(0x800B57C8u);         // below this warmth, in 64ths, the cold slows a unit down
constexpr u32 COLD_SCALE = ra(0x800B5800u);         // how much each degree below counts, in 4096ths of the whole
constexpr u32 BASES_ARE_SAFE = ra(0x8004D8DCu);     // not 0 in the battles where a base can't be lost
constexpr u32 MISSION = ra(0x8004D8CEu);            // u16, its number
constexpr u32 WORD_80119C10 = ra(0x80119C10u);
constexpr u32 NO_POINT = ra(0x8010E674u);           // the place that means "no place in mind"

// who asks, for the length of one question
struct Asker {
    CPU* const c;
    const u32 mind; // 0 while the tables are read, when no question looks at it
    u32 unit() const { return mind::unit(mind); }
    u32 team() const { return unit::team(unit()); }
    u32 base() const { return team::pad(team()); } // its team's base, known by the pad beside it; 0 none
    u32 vehicle() const { return unit::vehicle(unit()); }
    u32 place() const { return unit() + unit::POSITION; }
};

// a number, or nothing: 0 points, whatever the sense's line says
struct Answer {
    bool given;
    u32 number;
    Answer(u32 n) : given(true), number(n) {}
    static Answer nothing() {
        Answer answer(0);
        answer.given = false;
        return answer;
    }
};

const u32 LONG_AGO = 0x7FFFFFFF;   // the time since what never happened
const u32 PERCENT = 100;

// ------------------------------------------------------------------ what several questions need
u32 time_since(u32 when) { return now() - when; }
u32 sort_of(const Asker& me, u32 what) { return method(me.c, what, thing::routines.offset, thing::SORT); }
u32 kind_of(const Asker& me, u32 what) { return method(me.c, what, thing::routines.offset, thing::KIND); }

// whether a thing can be seen by a unit; by 0, by anyone at all
bool can_be_seen(const Asker& me, u32 what, u32 by) {
    return method(me.c, what, thing::routines.offset, thing::HIDDEN_FROM, by) == 0;
}

// ENG 80076914: the health of a thing, in hundredths of all it can have
u32 health_percent(const Asker& me, u32 of_thing) { return call(me.c, routine::HEALTH_PERCENT, of_thing); }

// GAME 800E91B0: the base whose building pad a crate lies on, 0 none
u32 base_under(const Asker& me, u32 crate) { return call(me.c, routine::BASE_UNDER_CRATE, crate); }

// where a unit measures distances to an enemy or a friend from
u32 middle_of(u32 buddy) {
    const u32 its_body = buddy + unit::BODY;
    const u32 shape = body::shape(its_body);
    return its_body + (shape == body::BOX || shape == body::PILLAR ? body::middle_x.offset : body::POSITION);
}

// the control over itself a unit has lost, in hundredths of the 120 steps the longest stun takes
u32 stun_percent(u32 buddy) {
    const s32 LONGEST = 120;
    const u32 FRACTION_BITS = 12;
    const u32 quarter_percent = unit::stunned(buddy) * (PERCENT / 4);
    return (u32)((s32)(quarter_percent << (FRACTION_BITS + 2)) / LONGEST >> FRACTION_BITS);
}

const s32 COLDEST = -6400;
const s32 HOTTEST = 3200;

// how cold a unit is past the point where the cold slows it down, in hundredths; 0 for one that is not
u32 frozen_percent(u32 buddy) {
    const u32 slowed_below = mem_read32(COLD_LIMIT) << 6;
    const u32 a_degree = mem_read32(COLD_SCALE); // how much each degree counts, in 4096ths of the whole
    const s32 warmth = unit::warmth(buddy) < COLDEST ? COLDEST : unit::warmth(buddy);
    const s32 past = (s32)((u32)warmth - slowed_below);
    if (past >= 0) return 0;
    return (u32)((s32)((u32)past * (a_degree * PERCENT)) >> 12);
}

// how warm a unit is, in hundredths of the way from the coldest to the hottest
u32 warmth_percent(u32 buddy) {
    const s32 warmth = unit::warmth(buddy);
    if (warmth < COLDEST) return 0;
    if (warmth >= HOTTEST) return PERCENT;
    return (u32)((warmth - COLDEST) * (s32)PERCENT / (HOTTEST - COLDEST));
}

// what a unit would shoot with: its vehicle's gun when it is the gunner, else the weapon in its hands; 0 none
u32 weapon_at_hand(u32 buddy) {
    const u32 its_vehicle = unit::vehicle(buddy);
    const bool gunner = its_vehicle && vehicle::gunner(its_vehicle) == buddy;
    if (gunner && vehicle::weapon(its_vehicle)) return vehicle::weapon(its_vehicle);
    return unit::in_hand(buddy);
}

// The areas a place lies in (GAME 800EC824), the last one first, for as long as visit(area) says true. The game keeps
// room for 2 of them and would write over its own stack in a place with more; here there is room for all there can be.
template <class Visit> void each_area_at(const Asker& me, u32 at, Visit visit) {
    const StackRoom areas(me.c, 64);
    for (u32 left = call(me.c, routine::AREAS_AT, at, areas.address()); left != 0; left--)
        if (!visit(word_at(areas.address(), left - 1))) return;
}

template <class Counts> u32 count_members(u32 of_team, Counts counts) {
    u32 count = 0;
    each_member(of_team, [&](u32 member) {
        if (counts(member)) count++;
        return true;
    });
    return count;
}

// ENG 8007A74C: the unit a team has to bring home or to guard, in the battles that have one; 0 none
u32 treasured_unit(const Asker& me) { return call(me.c, routine::TREASURED_UNIT, me.team()); }

// ------------------------------------------------------------------ about itself
// GAME 800C9CFC
Answer ammo(const Asker& me) { return unit::ammo(me.unit()); }

// GAME 800C9D28
Answer health(const Asker& me) {
    const u32 buddy = me.unit();
    return (u32)(s32)(s16)(unit::life(buddy) - unit::hurt(buddy));
}

// GAME 800CA124
Answer time_since_hurt(const Asker& me) {
    const u32 when = mind::hurt_at(me.mind);
    return when ? Answer(time_since(when)) : Answer::nothing();
}

// GAME 800CA634
Answer pain_lately(const Asker& me) { return pain_now(me.mind); }

// GAME 800CA15C
Answer word_564(const Asker& me) { return unit::word_564(me.unit()); }

// GAME 800CB010: how stunned it is, once no one sees it
Answer stunned_unseen(const Asker& me) {
    const u32 buddy = me.unit();
    return can_be_seen(me, buddy, 0) ? 0 : stun_percent(buddy);
}

// GAME 800CB148
Answer frozen(const Asker& me) { return frozen_percent(me.unit()); }

// GAME 800CBB7C
Answer warmth(const Asker& me) { return warmth_percent(me.unit()); }

// GAME 800CA9D8 and 800CAA0C: two of its pad's buttons
Answer presses_button_5(const Asker& me) { return unit::buttons_held(me.unit()) >> 5 & 1; }
Answer presses_button_6(const Asker& me) { return unit::buttons_held(me.unit()) >> 6 & 1; }

// GAME 800CBBFC
Answer ground_kind(const Asker& me) { return unit::ground(me.unit()) & 31; }

// GAME 800CBB1C
Answer half_848(const Asker& me) { return unit::gait_number(me.unit()); }

// ENG 8006EC58: a number the physics keeps for a body, for the whole of it (0) or for what lies on it (1)
u32 load_on(const Asker& me, u32 body) {
    const u32 WHAT_LIES_ON_IT = 1;
    return call(me.c, routine::BODY_LOAD, body, WHAT_LIES_ON_IT);
}

// GAME 800CA054
Answer load(const Asker& me) { return load_on(me, unit::physics(me.unit())); }

// GAME 800CA090: the same of all the bodies near its own (ENG 8006C948 lists them)
Answer load_around(const Asker& me) {
    const StackRoom bodies(me.c, 64);
    const u32 count = call(me.c, routine::BODIES_AROUND, unit::physics(me.unit()), bodies.address());
    u32 sum = 0;
    for (u32 i = 0; i < count; i++) sum += load_on(me, word_at(bodies.address(), i));
    return sum;
}

// GAME 800CBCB4 (ENG 8006E73C): how much is around its body
Answer crowding(const Asker& me) { return call(me.c, routine::BODY_CROWDING, unit::physics(me.unit())); }

// GAME 800CA6A4: whether it is its team's captain. In a team without one, the first that asks becomes it.
Answer is_captain(const Asker& me) {
    if (!team::captain(me.team())) team::captain.set(me.team(), me.unit());
    return team::captain(me.team()) == me.unit();
}

// GAME 800CBD84: 100 when it stands in an area that lets its type in (GAME 800ECE48)
Answer in_area_for_its_type(const Asker& me) {
    const u32 type = unit_type::number(unit::type(me.unit()));
    bool found = false;
    each_area_at(me, me.place(), [&](u32 around) {
        found = call(me.c, routine::AREA_LETS_IN, around, type) != 0;
        return !found;
    });
    return found ? PERCENT : 0;
}

// ------------------------------------------------------------------ about its weapon
// GAME 800CA668: which weapon it has. big_pad_weapon: a big one the port adds, as the weapon it is made from.
Answer weapon_number(const Asker& me) {
    const u32 held = unit::in_hand(me.unit());
    return held ? big_pad_weapon(weapon::game_number(held)) : 0;
}

// GAME 800C9FF0: whether it can shoot. With bare hands it always can.
Answer has_ammo_for_a_shot(const Asker& me) {
    const u32 held = unit::in_hand(me.unit());
    return !held || unit::ammo(me.unit()) >= weapon_type::ammo_a_shot(weapon::type(held));
}

// the shots a weapon lets go in a second, no more than one burst
u32 shots_a_second(u32 kind) {
    const u32 STEPS_A_SECOND = 25;
    const u32 burst = weapon_type::burst(kind);
    const u32 pause = burst == 1 ? weapon_type::between_shots(kind) : weapon_type::between_bursts(kind);
    const u32 shots = pause ? STEPS_A_SECOND / pause : STEPS_A_SECOND;
    return burst != 1 && burst < shots ? burst : shots;
}

// GAME 800C9D64: the damage it can do in a second
Answer damage_a_second(const Asker& me) {
    const u32 PUNCHES_A_SECOND = 3;
    const u32 held = unit::in_hand(me.unit());
    if (!held) return unit_type::blow_damage(unit::type(me.unit())) * PUNCHES_A_SECOND;
    const u32 kind = weapon::type(held);
    return shot_type::damage(weapon_type::shot(kind)) * shots_a_second(kind);
}

// GAME 800CB950
Answer weapon_value(const Asker& me) {
    const u32 at_hand = weapon_at_hand(me.unit());
    return at_hand ? weapon_type::value(weapon::type(at_hand)) : 0;
}

// GAME 800CB9C4
Answer weapon_best_distance(const Asker& me) {
    const u32 at_hand = weapon_at_hand(me.unit());
    return at_hand ? weapon_type::best_distance(weapon::type(at_hand)) : 0;
}

// ------------------------------------------------------------------ about the vehicle it is in
// GAME 800CA3B0: how many crates its vehicle carries; on foot, 1 when it carries something itself
Answer crates_carried(const Asker& me) {
    const u32 its_vehicle = me.vehicle();
    return its_vehicle ? vehicle::crates(its_vehicle) : unit::carries(me.unit()) != 0;
}

// GAME 800CA400: 0 on foot, 1 it drives, 2 it is carried
Answer drives(const Asker& me) {
    const u32 its_vehicle = me.vehicle();
    if (!its_vehicle) return 0;
    return vehicle::driver(its_vehicle) == me.unit() ? 1 : 2;
}

// GAME 800CB8C0: 0 on foot, 1 it sits where the gun is (GAME 800F3170 gives its seat), 2 it does not
Answer sits_at_the_gun(const Asker& me) {
    const u32 its_vehicle = me.vehicle();
    if (!its_vehicle) return 0;
    const u32 kind = vehicle::type(its_vehicle);
    if (vehicle_type::shot_sound(kind) < 0) return 2;
    const s32 seat = (s32)call(me.c, routine::SEAT_OF, its_vehicle, me.unit());
    return seat == vehicle_type::gunner_seat(kind) ? 1 : 2;
}

// GAME 800CBA68: how many more crates its vehicle has room for, and 10 more for who does not drive it; 98 for one that
// carries none, 99 on foot
Answer room_for_crates(const Asker& me) {
    const u32 ON_FOOT = 99, CARRIES_NONE = 98, FOR_PASSENGERS = 10;
    const u32 its_vehicle = me.vehicle();
    if (!its_vehicle) return ON_FOOT;
    const u32 most = vehicle_type::most_crates(vehicle::type(its_vehicle));
    if (!most) return CARRIES_NONE;
    const u32 left = most - vehicle::crates(its_vehicle);
    return vehicle::driver(its_vehicle) == me.unit() ? left : left + FOR_PASSENGERS;
}

// GAME 800CBAD8
Answer vehicle_species(const Asker& me) {
    const u32 its_vehicle = me.vehicle();
    return its_vehicle ? vehicle_type::species(vehicle::type(its_vehicle)) : 0;
}

// GAME 800CBCF0: who else is in its vehicle, the first it finds: 0 no one, 1 the driver, 2 the gunner, 3 a passenger
Answer vehicle_company(const Asker& me) {
    const u32 its_vehicle = me.vehicle();
    if (!its_vehicle) return 0;
    for (u32 seat = 0; seat < vehicle::seats.count; seat++) {
        const u32 other = vehicle::seats(its_vehicle, seat);
        if (!other || other == me.unit()) continue;
        if (other == vehicle::driver(its_vehicle)) return 1;
        return other == vehicle::gunner(its_vehicle) ? 2 : 3;
    }
    return 0;
}

// GAME 800CBE58: the time its vehicle has left, for one that does not last
Answer vehicle_time_left(const Asker& me) {
    const u32 its_vehicle = me.vehicle();
    const bool timed = its_vehicle && (vehicle::flags(its_vehicle) & vehicle::TIMED);
    return timed ? vehicle::time_left(its_vehicle) : LONG_AGO;
}

// GAME 800CC080
Answer vehicle_health_percent(const Asker& me) {
    const u32 its_vehicle = me.vehicle();
    return its_vehicle ? health_percent(me, its_vehicle) : 0;
}

// GAME 800CC280
Answer vehicle_armed(const Asker& me) {
    const u32 its_vehicle = me.vehicle();
    return its_vehicle && unit::in_hand(its_vehicle);
}

// GAME 800CC2C4: 100 when its vehicle carries something of its own (GAME 80102EC8)
Answer vehicle_carries(const Asker& me) {
    const u32 its_vehicle = me.vehicle();
    return its_vehicle && call(me.c, routine::VEHICLE_CARRIES, its_vehicle) ? PERCENT : 0;
}

// ------------------------------------------------------------------ about the vehicle it would like to have
// GAME 800CB6C8
Answer wanted_vehicle_there(const Asker& me) { return mind::vehicle(me.mind) != 0; }

// GAME 800CAE14
Answer wanted_vehicle_distance(const Asker& me) {
    const u32 wanted = mind::vehicle(me.mind);
    return wanted ? distance_squared(me.place(), wanted + unit::POSITION) : 0;
}

// GAME 800CAE58: it has no driver, and room for one
Answer wanted_vehicle_undriven(const Asker& me) {
    const u32 wanted = mind::vehicle(me.mind);
    return wanted && !vehicle::driver(wanted) && vehicle_type::seats(vehicle::type(wanted)) != 0;
}

// GAME 800CAEAC (GAME 800F5B70 counts)
Answer wanted_vehicle_empty_seats(const Asker& me) {
    const u32 wanted = mind::vehicle(me.mind);
    return wanted ? call(me.c, routine::EMPTY_SEATS, wanted) : 0;
}

// GAME 800CB86C: how fast it goes, in tiles a second
Answer wanted_vehicle_speed(const Asker& me) {
    const s32 STEPS_A_SECOND = 25;
    const u32 TILE_BITS = 9; // a tile is 512
    const u32 wanted = mind::vehicle(me.mind);
    return wanted ? (u32)(vehicle_type::speed(vehicle::type(wanted)) * STEPS_A_SECOND >> TILE_BITS) : 0;
}

// GAME 800CC320
Answer wanted_vehicle_species(const Asker& me) {
    const u32 wanted = mind::vehicle(me.mind);
    return wanted ? vehicle_type::species(vehicle::type(wanted)) : 0;
}

// GAME 800CC35C
Answer wanted_vehicle_stands_still(const Asker& me) {
    const u32 wanted = mind::vehicle(me.mind);
    return wanted && vehicle::pace(wanted) == 0;
}

// ------------------------------------------------------------------ about its enemy
// whether there is no point in going on with this enemy: knocked down, or hidden from this unit
bool enemy_lost(const Asker& me, u32 enemy) {
    const u32 kind = kind_of(me, enemy);
    if (kind != KIND_UNIT && kind != KIND_VEHICLE) return false;
    if (kind == KIND_UNIT && unit::knocked_down(enemy) != 0) return true;
    return !can_be_seen(me, enemy, me.unit());
}

// GAME 800CA1C4: whether it has an enemy; one that can't be seen any more is forgotten here
Answer enemy_there(const Asker& me) {
    const u32 enemy = mind::enemy(me.mind);
    if (!enemy) return 0;
    if (!enemy_lost(me, enemy)) return 1;
    enemy_forget(me.c, me.mind);
    return 0;
}

// GAME 800C9E60
Answer enemy_distance(const Asker& me) {
    const u32 enemy = mind::enemy(me.mind);
    return enemy ? distance_squared(middle_of(me.unit()), enemy + unit::POSITION) : Answer::nothing();
}

// GAME 800CAA40
Answer enemy_sort(const Asker& me) {
    const u32 enemy = mind::enemy(me.mind);
    return enemy ? sort_of(me, enemy) : 0;
}

// GAME 800CA6FC
Answer enemy_health_percent(const Asker& me) {
    const u32 enemy = mind::enemy(me.mind);
    return enemy ? health_percent(me, enemy) : 0;
}

// GAME 800CAD88
Answer enemy_is_a_player(const Asker& me) {
    const u32 enemy = mind::enemy(me.mind);
    return enemy && sort_of(me, enemy) == thing::UNIT && unit::control(enemy) == unit::BY_PLAYER;
}

// GAME 800CA2AC: its enemy is a turret with the word at 564 set
Answer enemy_is_a_turret_564(const Asker& me) {
    const u32 enemy = mind::enemy(me.mind);
    const bool turret = enemy && sort_of(me, enemy) == thing::VEHICLE && vehicle::species(enemy) == vehicle::TURRET;
    return turret && vehicle::word_564(enemy) != 0;
}

// GAME 800CB378 (GAME 800CDF60): whether it could hit its enemy from where it is
Answer enemy_can_be_hit(const Asker& me) {
    return mind::enemy(me.mind) ? call(me.c, routine::ENEMY_CAN_BE_HIT, me.mind) : 0;
}

// GAME 800CAEF8: how stunned its enemy is, once it is out of sight. A ghost does not care.
Answer enemy_stunned_unseen(const Asker& me) {
    const u32 enemy = mind::enemy(me.mind);
    if (sort_of(me, me.unit()) == thing::GHOST || !enemy) return 0;
    const u32 kind = kind_of(me, enemy);
    if (kind != KIND_UNIT && kind != KIND_VEHICLE) return 0;
    return can_be_seen(me, enemy, me.unit()) ? 0 : stun_percent(enemy);
}

// GAME 800CB0B8
Answer enemy_frozen(const Asker& me) {
    const u32 enemy = mind::enemy(me.mind);
    return enemy ? frozen_percent(enemy) : 0;
}

// GAME 800CBC28
Answer enemy_warmth(const Asker& me) {
    const u32 enemy = mind::enemy(me.mind);
    return enemy ? warmth_percent(enemy) : 0;
}

// GAME 800CB550: the crates on the pad of its enemy's team, or on the pad it attacks
Answer enemy_pad_crates(const Asker& me) {
    const u32 enemy = mind::enemy(me.mind);
    const u32 kind = enemy ? sort_of(me, enemy) : 0;
    u32 its_base = 0;
    if (kind == thing::UNIT) its_base = team::pad(unit::team(enemy));
    if (kind == thing::PAD) its_base = enemy;
    return its_base ? call(me.c, routine::PAD_CRATES, its_base) : 0;
}

// The game's routines that say whether its enemy belongs to some teams: one for units, one for vehicles (their driver
// counts), one for what a unit has built.
struct Belongs { u32 of_unit, of_vehicle, of_built; };
Answer enemy_belongs(const Asker& me, const Belongs& to) {
    const u32 enemy = mind::enemy(me.mind);
    switch (enemy ? sort_of(me, enemy) : 0) {
    case thing::UNIT:
    case thing::GHOST:
    case thing::ANIMAL: return call(me.c, to.of_unit, me.team(), enemy);
    case thing::VEHICLE: return call(me.c, to.of_vehicle, me.team(), enemy);
    case thing::BUILT: return call(me.c, to.of_built, me.team(), enemy);
    default: return 0;
    }
}

// GAME 800CAAA0, 800CAB98, 800CAC90
Answer enemy_of_an_enemy_team(const Asker& me) {
    return enemy_belongs(me, {routine::UNIT_OF_ENEMIES, routine::VEHICLE_OF_ENEMIES, routine::BUILT_OF_ENEMIES});
}
Answer enemy_of_an_allied_team(const Asker& me) {
    return enemy_belongs(me, {routine::UNIT_OF_ALLIES, routine::VEHICLE_OF_ALLIES, routine::BUILT_OF_ALLIES});
}
Answer enemy_of_own_team(const Asker& me) {
    return enemy_belongs(me, {routine::UNIT_OF_TEAM, routine::VEHICLE_OF_TEAM, routine::BUILT_OF_TEAM});
}

// GAME 800C9F54 (ENG 8007A490): the nearest unit of the teams against its own
Answer nearest_enemy_distance(const Asker& me) {
    const u32 ANY_KIND = ~0u;
    const u32 its_team = me.team();
    const u32 enemies = its_team + team::ENEMIES;
    const u32 in_use = its_team + team::ENEMY_LIST;
    const u32 nearest = call(me.c, routine::NEAREST_UNIT_OF, me.unit(), enemies, in_use, ANY_KIND);
    return nearest ? distance_squared(middle_of(me.unit()), nearest + unit::POSITION) : 0;
}

// GAME 800CA188
Answer attacker_distance(const Asker& me) {
    const u32 attacker = mind::attacker(me.mind);
    return attacker ? distance_squared(me.place(), attacker + unit::POSITION) : Answer::nothing();
}

// GAME 800CBF54: whether the story's big enemy is in the battle (GAME 800E3960 the first unit, 800E3E54 the next, round)
Answer boss_about(const Asker& me) {
    const u32 first = call(me.c, routine::FIRST_UNIT);
    if (!first) return 0;
    u32 buddy = first;
    do {
        if (unit_type::number(unit::type(buddy)) == unit_type::BOSS) return 1;
        buddy = call(me.c, routine::NEXT_UNIT, buddy);
    } while (buddy != first);
    return 0;
}

// ------------------------------------------------------------------ about the friend it goes with
// GAME 800CB680
Answer friend_there(const Asker& me) { return mind::friend_unit(me.mind) != 0; }

// GAME 800CA970
Answer friend_distance(const Asker& me) {
    const u32 its_friend = mind::friend_unit(me.mind);
    return its_friend ? distance_squared(middle_of(me.unit()), its_friend + unit::POSITION) : 0;
}

// GAME 800CA89C
Answer friend_health_percent(const Asker& me) {
    const u32 its_friend = mind::friend_unit(me.mind);
    return its_friend ? health_percent(me, its_friend) : 0;
}

// GAME 800C9AE8 and, the same again, 800CA8E8
Answer friend_weapon_number(const Asker& me) {
    const u32 its_friend = mind::friend_unit(me.mind);
    const u32 held = its_friend ? unit::in_hand(its_friend) : 0;
    return held ? weapon::game_number(held) : 0;
}

// GAME 800CC0D0: who has caught its friend and holds it up: 0 no one, 1 this unit, 2 one of its team, 3 another
Answer friend_held_by(const Asker& me) {
    const u32 its_friend = mind::friend_unit(me.mind);
    const u32 holder = its_friend ? unit::held_by(its_friend) : 0;
    if (!holder) return 0;
    if (holder == me.unit()) return 1;
    return unit::team(holder) == me.team() ? 2 : 3;
}

// ------------------------------------------------------------------ about crates and what comes out of them
// GAME 800CB65C
Answer crate_there(const Asker& me) { return mind::crate(me.mind) != 0; }

// GAME 800CA508: one in someone's hands counts as none
Answer crate_distance(const Asker& me) {
    const u32 its_crate = mind::crate(me.mind);
    return its_crate && !crate::holder(its_crate) ? distance_squared(me.place(), its_crate + unit::POSITION) : 0;
}

// GAME 800CB42C: what can be done with its crate: 0 it has none, 1 a plain one it can take, 4 a pile or a megacrate;
// 5 and 6 the same two, from another team's pad; 2 it still moves, 3 someone has it
Answer crate_situation(const Asker& me) {
    const u32 its_crate = mind::crate(me.mind);
    if (!its_crate) return 0;
    if (crate::vehicle(its_crate) || crate::holder(its_crate)) return 3;
    if (crate::flags(its_crate) & crate::PARACHUTE) return 2;
    if (crate::state(its_crate) & crate::LOOSE) return 2;
    const u32 on_base = base_under(me, its_crate);
    const bool single = crate::sides(its_crate) == crate::SINGLE;
    if (on_base && on_base != me.base()) return single ? 5 : 6;
    return single ? 1 : 4;
}

// GAME 800CB758: 0 it has none, 1 a red one, 2 a blue one, 3 a black one
Answer crate_colour(const Asker& me) {
    const u32 its_crate = mind::crate(me.mind);
    if (!its_crate) return 0;
    if (crate::flags(its_crate) & crate::BLACK) return 3;
    return crate::flags(its_crate) & crate::BLUE ? 2 : 1;
}

// GAME 800CB62C (GAME 800E4F14 counts): the crates that lie about, on no pad and in no hands
Answer free_crates(const Asker& me) { return call(me.c, routine::FREE_CRATES); }

// GAME 800CBF04 (GAME 800E4DC8): the crates of the nearest zone where some have fallen
Answer crates_in_nearest_zone(const Asker& me) {
    const StackRoom found_at(me.c, 16);
    const u32 nearest = call(me.c, routine::NEAREST_CRATE_ZONE, found_at.address(), me.place());
    return nearest ? zone::waiting(nearest, 0) + zone::waiting(nearest, 1) : 0;
}

// GAME 800CBFE4 (GAME 800EA8A8 finds it): the time until the battle's special crate goes, in thousandths of a second
Answer special_crate_time_left(const Asker& me) {
    const u32 A_STEP = 40;
    const u32 special = call(me.c, routine::SPECIAL_CRATE);
    const bool timed = special && (special_crate::flags(special) & special_crate::TIMED);
    return timed ? special_crate::steps_left(special) * A_STEP : LONG_AGO;
}

// GAME 800CB848
Answer item_there(const Asker& me) { return mind::item(me.mind) != 0; }

// GAME 800CA92C
Answer item_distance(const Asker& me) {
    const u32 its_item = mind::item(me.mind);
    return its_item ? distance_squared(me.place(), its_item + unit::POSITION) : 0;
}

// ------------------------------------------------------------------ about its team
// GAME 800CA44C: the item its team builds. big_pad_known: one of the port's big pad, as the one it is made from.
Answer team_building(const Asker& me) { return big_pad_known(team::build_item(me.team())); }

// GAME 800CA480: how many they are. team_known: a team larger than the game's own, as the tables know it.
Answer team_members(const Asker& me) { return team_known(game_list::used(team::members.at(me.team()))); }

// GAME 800CA4B4 (ENG 80079260): the team has something to build and its pad has not what it takes
Answer team_lacks_crates(const Asker& me) {
    const u32 NOT_FOUND = ~0u;
    const u32 its_team = me.team();
    return team::build_item(its_team) != 0 && call(me.c, routine::MISSING_CRATE, its_team) == NOT_FOUND;
}

// GAME 800CB3F8
Answer team_builds_freely(const Asker& me) { return team::free_build(me.team()); }

// GAME 800CB1D0: how many of the team, itself too, are at what it is at
Answer team_members_of_its_attitude(const Asker& me) {
    const u32 its_attitude = mind::attitude_given(me.mind);
    return count_members(me.team(), [&](u32 member) { return mind::attitude_given(member + unit::MIND) == its_attitude; });
}

// GAME 800CB2C4
Answer team_players(const Asker& me) {
    return count_members(me.team(), [](u32 member) { return unit::control(member) == unit::BY_PLAYER; });
}

// GAME 800CC150: the unit the team has to bring home is home, or there is none
Answer treasured_unit_home(const Asker& me) {
    const u32 treasured = treasured_unit(me);
    if (!treasured) return 1;
    const u32 its_team = team::number(me.team());
    bool home = false;
    each_area_at(me, treasured + unit::POSITION, [&](u32 around) {
        home = area::kind(around) == area::TEAM_HOME && (u32)(s32)area::team(around) == its_team;
        return !home;
    });
    return home;
}

// GAME 800CC204: who holds that unit up: 0 no one, 1 this unit, 2 another
Answer treasured_unit_held_by(const Asker& me) {
    const u32 treasured = treasured_unit(me);
    const u32 holder = treasured ? unit::held_by(treasured) : 0;
    if (!holder) return 0;
    return holder == me.unit() ? 1 : 2;
}

// ------------------------------------------------------------------ about its base
// GAME 800C9EE0 (GAME 800E939C gives the base's place). A team without a base measures from the corner of the map.
Answer base_distance(const Asker& me) {
    const u32 THE_DOOR = 4;
    const StackRoom base_place(me.c, position::SIZE);
    const u32 at = base_place.address();
    position::first_half.set(at, 0);
    position::second_half.set(at, 0);
    const u32 its_base = me.base();
    if (its_base) call(me.c, routine::BASE_PLACE, its_base, at, THE_DOOR);
    return distance_squared(me.place(), at);
}

// GAME 800CA748: the health of its base's house; whole in the battles where bases can't be lost
Answer base_health_percent(const Asker& me) {
    if (mem_read32(BASES_ARE_SAFE)) return PERCENT;
    const u32 its_base = me.base();
    const u32 house = its_base ? pad::base_thing(its_base) : 0;
    return house ? health_percent(me, house) : 0;
}

// GAME 800CA808
Answer time_since_crate_on_base(const Asker& me) {
    const u32 its_base = me.base();
    return its_base ? time_since(pad::last_put(its_base)) : 0;
}

// GAME 800CA860
Answer base_half_304(const Asker& me) { return pad::half_304(me.base()); }

// GAME 800CB264
Answer time_since_base_event(const Asker& me) {
    const u32 its_base = me.base();
    const u32 when = its_base ? pad::event_at(its_base) : 0;
    return when ? Answer(time_since(when)) : Answer::nothing();
}

// GAME 800CB714 (GAME 800E9C14): whether a special crate lies on its base's pad
Answer base_pad_has_a_special_crate(const Asker& me) { return call(me.c, routine::PAD_SPECIAL_CRATE, me.base()); }

// ------------------------------------------------------------------ about the places and things it has in mind
// GAME 800CB820
Answer point_distance(const Asker& me) { return distance_squared(me.mind + mind::POINT, me.place()); }

// GAME 800CA33C: within six tiles
Answer point_near(const Asker& me) {
    const u32 TILE = 512;
    const u32 NEAR = 6 * TILE;
    const u32 point = me.mind + mind::POINT;
    const s32 across = (s16)(position::x(point) - position::x(me.place()));
    const s32 along = (s16)(position::z(point) - position::z(me.place()));
    return (u32)(across * across) + (u32)(along * along) < NEAR * NEAR;
}

// GAME 800CBB48: the point that stands for none is known by its height
Answer point_there(const Asker& me) {
    return position::y(me.mind + mind::POINT) != position::y(NO_POINT);
}

// GAME 800CBEA8
Answer area_is_its_teams(const Asker& me) {
    const u32 its_area = mind::area(me.mind);
    return its_area && (u32)(s32)area::team(its_area) == team::number(me.team());
}

// GAME 800CB7B4
Answer thing_244_there(const Asker& me) { return mind::thing_244(me.mind) != 0; }

// GAME 800CB6A4
Answer thing_248_there(const Asker& me) { return mind::thing_248(me.mind) != 0; }

// GAME 800CB7D8
Answer thing_248_distance(const Asker& me) {
    const u32 target = mind::thing_248(me.mind);
    return target ? distance_squared(target + unit::POSITION, me.place()) : 0;
}

// GAME 800CB354
Answer its_attitude(const Asker& me) { return mind::attitude_given(me.mind); }

// ------------------------------------------------------------------ about time, the battle and luck
Answer time_since_or_long_ago(u32 when) { return when ? time_since(when) : LONG_AGO; }

// GAME 800CA55C, 800CA5A4, 800CA5EC
Answer time_since_28(const Asker& me) { return time_since_or_long_ago(mind::time_28(me.mind)); }
Answer time_since_32(const Asker& me) { return time_since_or_long_ago(mind::time_32(me.mind)); }
Answer time_since_36(const Asker& me) { return time_since_or_long_ago(mind::time_36(me.mind)); }

// GAME 800CA7D0: how long the battle has lasted, in seconds
Answer battle_seconds(const Asker&) { return now() / 1000; }

// GAME 800CB3D0
Answer mission_number(const Asker&) { return mem_read16(MISSION); }

// GAME 800CB6EC
Answer word_80119C10(const Asker&) { return mem_read32(WORD_80119C10); }

// GAME 800CC04C (ENG 80093158): how many things of the scenery with this mark still stand
Answer marked_scenery_left(const Asker& me) {
    const u32 MARK = 0x2000;
    return call(me.c, routine::SCENERY_LEFT, MARK);
}

// GAME 800CBA38 (EXE 800209DC): one of the game's random numbers, 0 to 255
Answer luck(const Asker& me) { return call(me.c, routine::RANDOM) & 0xFF; }

// ------------------------------------------------------------------ which of the game's routines asks what
struct Question {
    u32 routine;
    Answer (*ask)(const Asker& me);
};
constexpr Question k_questions[] = {
    {ra(0x800C9AE8u), friend_weapon_number},
    {ra(0x800C9CFCu), ammo},
    {ra(0x800C9D28u), health},
    {ra(0x800C9D64u), damage_a_second},
    {ra(0x800C9E60u), enemy_distance},
    {ra(0x800C9EE0u), base_distance},
    {ra(0x800C9F54u), nearest_enemy_distance},
    {ra(0x800C9FF0u), has_ammo_for_a_shot},
    {ra(0x800CA054u), load},
    {ra(0x800CA090u), load_around},
    {ra(0x800CA124u), time_since_hurt},
    {ra(0x800CA15Cu), word_564},
    {ra(0x800CA188u), attacker_distance},
    {ra(0x800CA1C4u), enemy_there},
    {ra(0x800CA2ACu), enemy_is_a_turret_564},
    {ra(0x800CA33Cu), point_near},
    {ra(0x800CA3B0u), crates_carried},
    {ra(0x800CA400u), drives},
    {ra(0x800CA44Cu), team_building},
    {ra(0x800CA480u), team_members},
    {ra(0x800CA4B4u), team_lacks_crates},
    {ra(0x800CA508u), crate_distance},
    {ra(0x800CA55Cu), time_since_28},
    {ra(0x800CA5A4u), time_since_32},
    {ra(0x800CA5ECu), time_since_36},
    {ra(0x800CA634u), pain_lately},
    {ra(0x800CA668u), weapon_number},
    {ra(0x800CA6A4u), is_captain},
    {ra(0x800CA6FCu), enemy_health_percent},
    {ra(0x800CA748u), base_health_percent},
    {ra(0x800CA7D0u), battle_seconds},
    {ra(0x800CA808u), time_since_crate_on_base},
    {ra(0x800CA860u), base_half_304},
    {ra(0x800CA89Cu), friend_health_percent},
    {ra(0x800CA8E8u), friend_weapon_number},
    {ra(0x800CA92Cu), item_distance},
    {ra(0x800CA970u), friend_distance},
    {ra(0x800CA9D8u), presses_button_5},
    {ra(0x800CAA0Cu), presses_button_6},
    {ra(0x800CAA40u), enemy_sort},
    {ra(0x800CAAA0u), enemy_of_an_enemy_team},
    {ra(0x800CAB98u), enemy_of_an_allied_team},
    {ra(0x800CAC90u), enemy_of_own_team},
    {ra(0x800CAD88u), enemy_is_a_player},
    {ra(0x800CAE14u), wanted_vehicle_distance},
    {ra(0x800CAE58u), wanted_vehicle_undriven},
    {ra(0x800CAEACu), wanted_vehicle_empty_seats},
    {ra(0x800CAEF8u), enemy_stunned_unseen},
    {ra(0x800CB010u), stunned_unseen},
    {ra(0x800CB0B8u), enemy_frozen},
    {ra(0x800CB148u), frozen},
    {ra(0x800CB1D0u), team_members_of_its_attitude},
    {ra(0x800CB264u), time_since_base_event},
    {ra(0x800CB2C4u), team_players},
    {ra(0x800CB354u), its_attitude},
    {ra(0x800CB378u), enemy_can_be_hit},
    {ra(0x800CB3D0u), mission_number},
    {ra(0x800CB3F8u), team_builds_freely},
    {ra(0x800CB42Cu), crate_situation},
    {ra(0x800CB550u), enemy_pad_crates},
    {ra(0x800CB62Cu), free_crates},
    {ra(0x800CB65Cu), crate_there},
    {ra(0x800CB680u), friend_there},
    {ra(0x800CB6A4u), thing_248_there},
    {ra(0x800CB6C8u), wanted_vehicle_there},
    {ra(0x800CB6ECu), word_80119C10},
    {ra(0x800CB714u), base_pad_has_a_special_crate},
    {ra(0x800CB758u), crate_colour},
    {ra(0x800CB7B4u), thing_244_there},
    {ra(0x800CB7D8u), thing_248_distance},
    {ra(0x800CB820u), point_distance},
    {ra(0x800CB848u), item_there},
    {ra(0x800CB86Cu), wanted_vehicle_speed},
    {ra(0x800CB8C0u), sits_at_the_gun},
    {ra(0x800CB950u), weapon_value},
    {ra(0x800CB9C4u), weapon_best_distance},
    {ra(0x800CBA38u), luck},
    {ra(0x800CBA68u), room_for_crates},
    {ra(0x800CBAD8u), vehicle_species},
    {ra(0x800CBB1Cu), half_848},
    {ra(0x800CBB48u), point_there},
    {ra(0x800CBB7Cu), warmth},
    {ra(0x800CBBFCu), ground_kind},
    {ra(0x800CBC28u), enemy_warmth},
    {ra(0x800CBCB4u), crowding},
    {ra(0x800CBCF0u), vehicle_company},
    {ra(0x800CBD84u), in_area_for_its_type},
    {ra(0x800CBE58u), vehicle_time_left},
    {ra(0x800CBEA8u), area_is_its_teams},
    {ra(0x800CBF04u), crates_in_nearest_zone},
    {ra(0x800CBF54u), boss_about},
    {ra(0x800CBFE4u), special_crate_time_left},
    {ra(0x800CC04Cu), marked_scenery_left},
    {ra(0x800CC080u), vehicle_health_percent},
    {ra(0x800CC0D0u), friend_held_by},
    {ra(0x800CC150u), treasured_unit_home},
    {ra(0x800CC204u), treasured_unit_held_by},
    {ra(0x800CC280u), vehicle_armed},
    {ra(0x800CC2C4u), vehicle_carries},
    {ra(0x800CC320u), wanted_vehicle_species},
    {ra(0x800CC35Cu), wanted_vehicle_stands_still},
};

// Finds a question by the game's routine. All of them stand in one stretch of the game's code, so a table with a place
// for each of its instructions gives the answer at once: this is asked thousands of times a second.
constexpr u32 CODE_START = ra(0x800C9AD8u);
constexpr u32 CODE_END = ra(0x800CCA4Cu);
class QuestionFinder {
public:
    QuestionFinder() : by_instruction((CODE_END - CODE_START) / 4) {
        for (const Question& question : k_questions) by_instruction[(question.routine - CODE_START) / 4] = &question;
    }
    const Question* find(u32 routine) const {
        const bool inside = routine >= CODE_START && routine < CODE_END;
        return inside ? by_instruction[(routine - CODE_START) / 4] : nullptr;
    }
private:
    std::vector<const Question*> by_instruction;
};
const QuestionFinder g_questions;

} // namespace

bool question_ask(CPU* c, u32 routine, u32 of_sense, u32 of_mind, u32& points) {
    const Question* question = g_questions.find(routine);
    if (!question) return false;
    const Answer answer = question->ask(Asker{c, of_mind});
    points = answer.given ? points_for(of_sense, answer.number) : 0;
    return true;
}

} // namespace ai
