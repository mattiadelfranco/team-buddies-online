// ai_questions.cpp - what the computer's Buddies ask themselves about the world (ai.h, ai_senses.cpp).
//
// Each question answers with a number, which its sense turns into points. They look at the battle and change nothing,
// but for four: enemy_there forgets an enemy that can't be seen any more, pain_lately lets the pain fade, is_captain
// makes a captain where there is none, and luck takes one of the game's random numbers.
// A distance is always the distance on the ground, squared: that spares the game a root.
// What a field means was read from who writes it. Where that is not clear its name says only where it is ("half_304").
#include "ai.h"
#include "ai_mines.h"
#include "game/battle/maths/random_numbers.h"
#include "game/battle/crates/crates.h"
#include "game/battle/crates/special_crates.h"
#include "game/battle/input/input_routines.h"
#include "game/battle/memory/unit_places.h"
#include "game/battle/physics/bodies.h"
#include "game/battle/physics/physics.h"
#include "game/battle/rules/rules.h"
#include "game/battle/teams/teams.h"
#include "game/battle/vehicles/vehicles.h"
#include <iterator>
#include <vector>

namespace ai {
namespace {

// the game's data they look at
constexpr u32 COLD_LIMIT = ra(0x800B57C8u);         // below this warmth, in 64ths, the cold slows a unit down
constexpr u32 COLD_SCALE = ra(0x800B5800u);         // how much each degree below counts, in 4096ths of the whole
constexpr u32 BASES_ARE_SAFE = ra(0x8004D8DCu);     // not 0 in the battles where a base can't be lost
constexpr u32 MISSION = ra(0x8004D8CEu);            // u16, its number
constexpr u32 WORD_80119C10 = ra(0x80119C10u);

// who asks, for the length of one question
struct Asker {
    CPU* const c;
    const u32 mind; // 0 while the tables are read, when no question looks at it
    const TooNear too_near;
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
u32 sort_of(const Asker& me, u32 what) { return ai::sort_of(me.c, what); }
u32 kind_of(const Asker& me, u32 what) { return ::kind_of(me.c, what); }

// whether a unit or a vehicle can be seen by a unit; by 0, by anyone at all
bool can_be_seen(u32 what, u32 by) {
    return !type_of_armed(what).hidden_from(what, by, false);
}

// ENG 80076914: the health of a thing, in hundredths of all it can have
u32 health_percent(u32 of_thing) { return (u32)bodies::percent_of_life(of_thing); }

// GAME 800E91B0: the base whose building pad a crate lies on, 0 none
u32 base_under(u32 crate) { return crates::pad_of(crate); }

// how near a unit that sneaks is to being invisible, in hundredths of the 120 steps that takes
u32 hidden_percent(u32 buddy) {
    const s32 LONGEST = 120;
    const u32 FRACTION_BITS = 12;
    const u32 quarter_percent = unit::unseen_steps(buddy) * (PERCENT / 4);
    return (u32)((s32)(quarter_percent << (FRACTION_BITS + 2)) / LONGEST >> FRACTION_BITS);
}

const s32 COLDEST = -6400;
const s32 HOTTEST = 3200;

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

// The areas a place lies in (GAME 800EC824), the last one first, for as long as visit(area) says true
template <class Visit> void each_area_at(u32 at, Visit visit) {
    const std::vector<u32> areas = rules::zones_at(at);
    for (size_t left = areas.size(); left != 0; left--)
        if (!visit(areas[left - 1])) return;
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
u32 treasured_unit(const Asker& me) { return teams::first_of_its_group(me.team()); }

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
    return can_be_seen(buddy, 0) ? 0 : hidden_percent(buddy);
}

// GAME 800CB148
Answer frozen(const Asker& me) { return frozen_percent(me.unit()); }

// GAME 800CBB7C
Answer warmth(const Asker& me) { return warmth_percent(me.unit()); }

// GAME 800CA9D8 and 800CAA0C: two of its pad's buttons
Answer presses_button_5(const Asker& me) { return unit::buttons_held(me.unit()) >> 5 & 1; }
Answer presses_button_6(const Asker& me) { return unit::buttons_held(me.unit()) >> 6 & 1; }

// Ours: an order that its player gives with the pointer waits for it (pointer_orders.cpp), 1 for one of the team, 2 for all
Answer pointer_order_waits(const Asker& me) { return pointer_orders::waits_for(me.unit()); }

// GAME 800CBBFC
Answer ground_kind(const Asker& me) { return unit::ground(me.unit()) & 31; }

// GAME 800CBB1C
Answer half_848(const Asker& me) { return unit::gait_number(me.unit()); }

u32 crates_in(u32 the_sector) { return sector::count(the_sector, KIND_CRATE); }

// GAME 800CA054: how many crates are in its sector of the map
Answer crates_near(const Asker& me) { return crates_in(thing::sector(me.unit())); }

// GAME 800CA090: the same, with the sectors next to it
Answer crates_around(const Asker& me) {
    const physics::Sectors around = physics::sectors_around(thing::sector(me.unit()));
    u32 sum = 0;
    for (u32 i = 0; i < around.count; i++) sum += crates_in(around.at[i]);
    return sum;
}

// GAME 800CBCB4: how much scenery is around it, of that which counts
Answer scenery_around(const Asker& me) { return physics::counted_scenery_around(thing::sector(me.unit())); }

// GAME 800CA6A4: whether it is its team's captain. In a team without one, the first that asks becomes it.
Answer is_captain(const Asker& me) {
    if (!team::captain(me.team())) team::captain.set(me.team(), me.unit());
    return team::captain(me.team()) == me.unit();
}

// GAME 800CBD84: 100 when it stands in an area that lets its type in (GAME 800ECE48)
Answer in_area_for_its_type(const Asker& me) {
    const u32 type = unit_type::number(unit::type(me.unit()));
    bool found = false;
    each_area_at(me.place(), [&](u32 around) {
        found = rules::looks_for_type(around, (u16)type) != 0;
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
    const u32 pause = burst == 1 ? weapon_type::between_bursts(kind) : weapon_type::between_shots(kind);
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

// Ours, for land mines (ai_mines.h)
Answer mine_to_lay(const Asker& me) { return mines::has_time_to_lay(me.c, me.unit()); }
Answer danger_with_mines(const Asker& me) { return mines::danger_for(me.c, me.unit()); }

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
    if (vehicle_type::gun_part(kind) < 0) return 2;
    const s32 seat = (s32)vehicles_ours::seat_of(its_vehicle, me.unit());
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

// Ours: a driver has what it was to fetch, 1: the crate it is after is in its vehicle or is no more, or the vehicle has no room
// for another. 0 with no crate in it, and for who does not drive. The game took any crate in the vehicle for that, so that a
// driver went home with the first one it ran into, and never with two that it was told one after the other
Answer has_loaded_its_crate(const Asker& me) {
    const u32 its_vehicle = me.vehicle();
    if (!its_vehicle || vehicle::driver(its_vehicle) != me.unit() || !vehicle::crates(its_vehicle)) return 0;
    const u32 after = mind::crate(me.mind);
    if (!after || crate::vehicle(after) == its_vehicle) return 1;
    return vehicle::crates(its_vehicle) >= vehicle_type::most_crates(vehicle::type(its_vehicle));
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
    return its_vehicle ? health_percent(its_vehicle) : 0;
}

// GAME 800CC280
Answer vehicle_armed(const Asker& me) {
    const u32 its_vehicle = me.vehicle();
    return its_vehicle && unit::in_hand(its_vehicle);
}

// GAME 800CC2C4: 100 when its vehicle has caught someone, which only the story's boss can. The game asks it of any vehicle, and
// this does too: the record of another one is shorter, and what is read then is of whatever comes after it
Answer vehicle_carries(const Asker& me) {
    const u32 its_vehicle = me.vehicle();
    return its_vehicle && boss::caught(its_vehicle) ? PERCENT : 0;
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
    return wanted ? vehicles_ours::empty_seats(wanted) : 0;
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
    if (kind == KIND_UNIT && unit::swollen(enemy) != 0) return true;
    return !can_be_seen(enemy, me.unit());
}

// GAME 800CA1C4: whether it has an enemy; one that can't be seen any more is forgotten here
Answer enemy_there(const Asker& me) {
    const u32 enemy = mind::enemy(me.mind);
    if (!enemy) return 0;
    if (!enemy_lost(me, enemy)) return 1;
    enemy_forget(me.mind);
    return 0;
}

// GAME 800C9E60
Answer enemy_distance(const Asker& me) {
    const u32 enemy = mind::enemy(me.mind);
    return enemy ? distance_squared(measured_from(me.unit()), enemy + unit::POSITION) : Answer::nothing();
}

// GAME 800CAA40
Answer enemy_sort(const Asker& me) {
    const u32 enemy = mind::enemy(me.mind);
    return enemy ? sort_of(me, enemy) : 0;
}

// GAME 800CA6FC
Answer enemy_health_percent(const Asker& me) {
    const u32 enemy = mind::enemy(me.mind);
    return enemy ? health_percent(enemy) : 0;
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
    return turret && vehicle::unmanned(enemy) != 0;
}

// GAME 800CB378 (GAME 800CDF60): whether it could hit its enemy from where it is
Answer enemy_can_be_hit(const Asker& me) {
    const u32 ALL_OF_ITS_REACH = 0;
    return mind::enemy(me.mind) ? can_hit(me.mind, ALL_OF_ITS_REACH, me.too_near) : 0;
}

// GAME 800CAEF8: how stunned its enemy is, once it is out of sight. A ghost does not care.
Answer enemy_stunned_unseen(const Asker& me) {
    const u32 enemy = mind::enemy(me.mind);
    if (sort_of(me, me.unit()) == thing::GHOST || !enemy) return 0;
    const u32 kind = kind_of(me, enemy);
    if (kind != KIND_UNIT && kind != KIND_VEHICLE) return 0;
    return can_be_seen(enemy, me.unit()) ? 0 : hidden_percent(enemy);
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
    return its_base ? crates::squares_taken(its_base) : 0;
}

// What says whether its enemy belongs to some teams: one for units, one for vehicles (their driver
// counts), one for what a unit has built.
struct Belongs { bool (*of_unit)(u32 a_team, u32 unit), (*of_vehicle)(u32 a_team, u32 a_vehicle), (*of_built)(u32 a_team, u32 thing); };
Answer enemy_belongs(const Asker& me, const Belongs& to) {
    const u32 enemy = mind::enemy(me.mind);
    switch (enemy ? sort_of(me, enemy) : 0) {
    case thing::UNIT:
    case thing::GHOST:
    case thing::ANIMAL: return to.of_unit(me.team(), enemy);
    case thing::VEHICLE: return to.of_vehicle(me.team(), enemy);
    case thing::BUILT: return to.of_built(me.team(), enemy);
    default: return 0;
    }
}

// GAME 800CAAA0, 800CAB98, 800CAC90
Answer enemy_of_an_enemy_team(const Asker& me) {
    return enemy_belongs(me, {teams::unit_is_enemy, teams::vehicle_is_enemy, teams::base_is_enemy});
}
Answer enemy_of_an_allied_team(const Asker& me) {
    return enemy_belongs(me, {teams::unit_is_ally, teams::vehicle_is_ally, teams::base_is_ally});
}
Answer enemy_of_own_team(const Asker& me) {
    return enemy_belongs(me, {teams::has_unit, teams::has_vehicle, teams::has_base});
}

// GAME 800C9F54 (ENG 8007A490): the nearest unit of the teams against its own
Answer nearest_enemy_distance(const Asker& me) {
    const u32 its_team = me.team();
    const u32 enemies = its_team + team::ENEMIES;
    const u32 in_use = its_team + team::ENEMY_LIST;
    const u32 nearest = nearest_of_teams(me.c, me.unit(), enemies, in_use, ANY_SORT);
    return nearest ? distance_squared(measured_from(me.unit()), nearest + unit::POSITION) : 0;
}

// GAME 800CA188
Answer attacker_distance(const Asker& me) {
    const u32 attacker = mind::attacker(me.mind);
    return attacker ? distance_squared(me.place(), attacker + unit::POSITION) : Answer::nothing();
}

// GAME 800CBF54: whether the story's big enemy is in the battle (GAME 800E3960 the first unit, 800E3E54 the next, round)
Answer boss_about(const Asker& me) {
    const u32 first = first_of(placed_unit_places());
    if (!first) return 0;
    u32 buddy = first;
    do {
        if (unit_type::number(unit::type(buddy)) == unit_type::BOSS) return 1;
        buddy = next_of(placed_unit_places(), buddy);
    } while (buddy != first);
    return 0;
}

// ------------------------------------------------------------------ about the friend it goes with
// GAME 800CB680
Answer friend_there(const Asker& me) { return mind::friend_unit(me.mind) != 0; }

// GAME 800CA970
Answer friend_distance(const Asker& me) {
    const u32 its_friend = mind::friend_unit(me.mind);
    return its_friend ? distance_squared(measured_from(me.unit()), its_friend + unit::POSITION) : 0;
}

// GAME 800CA89C
Answer friend_health_percent(const Asker& me) {
    const u32 its_friend = mind::friend_unit(me.mind);
    return its_friend ? health_percent(its_friend) : 0;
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
    const u32 on_base = base_under(its_crate);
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
Answer free_crates(const Asker& me) { return crates::count_loose(); }

// GAME 800CBF04 (GAME 800E4DC8): the crates of the nearest zone where some have fallen
Answer crates_in_nearest_zone(const Asker& me) {
    const StackRoom found_at(me.c, 16);
    const u32 nearest = crates::nearest_zone(found_at.address(), me.place());
    return nearest ? zone::waiting(nearest, 0) + zone::waiting(nearest, 1) : 0;
}

// GAME 800CBFE4 (GAME 800EA8A8 finds it): the time until the battle's special crate goes, in thousandths of a second
Answer special_crate_time_left(const Asker& me) {
    const u32 A_STEP = 40;
    const u32 special = special_crates::first();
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

// GAME 800CA480: how many they are, to know whether it is alone or who goes with whom: the tables know no more than four
Answer team_members(const Asker& me) {
    const u32 MOST_KNOWN = 4;
    return std::min(game_list::used(team::members.at(me.team())), MOST_KNOWN);
}

// How much of the team is there, of the most it can have in this battle: what is worth building goes by this, so that six of twelve
// think as two of four
Answer team_fullness(const Asker& me) { return game_list::used(team::members.at(me.team())) * PERCENT / (u32)g_team_max; }

// How many of the team have nothing to shoot with and could take a weapon
Answer team_unarmed_percent(const Asker& me) {
    const u32 its_team = me.team(), all = game_list::used(team::members.at(its_team));
    const u32 unarmed = count_members(its_team, [](u32 member) { return !weapon_at_hand(member) && unit_changes_weapons(member); });
    return all ? unarmed * PERCENT / all : 0;
}

// How many of the team have building for their attitude, whatever they are at right now
Answer team_builders_percent(const Asker& me) {
    const u32 BUILDS = 57;                          // the state whose number that attitude is
    const u32 its_team = me.team(), all = game_list::used(team::members.at(its_team));
    const u32 builders = count_members(its_team, [&](u32 member) { return mind::attitude_given(member + unit::MIND) == BUILDS; });
    return all ? builders * PERCENT / all : 0;
}

// GAME 800CA4B4 (ENG 80079260): the team has something to build and its pad has not what it takes
Answer team_lacks_crates(const Asker& me) {
    const u32 NOT_FOUND = ~0u;
    const u32 its_team = me.team();
    return team::build_item(its_team) != 0 && missing_square(its_team) == NOT_FOUND;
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
    each_area_at(treasured + unit::POSITION, [&](u32 around) {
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
    if (its_base) crates::square_middle(its_base, at, THE_DOOR);
    return distance_squared(me.place(), at);
}

// GAME 800CA748: the health of its base's house; whole in the battles where bases can't be lost
Answer base_health_percent(const Asker& me) {
    if (mem_read32(BASES_ARE_SAFE)) return PERCENT;
    const u32 its_base = me.base();
    const u32 house = its_base ? pad::base_thing(its_base) : 0;
    return house ? health_percent(house) : 0;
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
Answer base_pad_has_a_special_crate(const Asker& me) { return crates::blue_on_pad(me.base()); }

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
    return has_point(me.mind);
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
    return scenery_ours::count_with(MARK);
}

// GAME 800CBA38 (EXE 800209DC): one of the game's random numbers, 0 to 255
Answer luck(const Asker&) { return maths::random_number() & 0xFF; }

// ------------------------------------------------------------------ which number asks what
struct Question {
    u32 number; // as values/senses.txt has it
    Answer (*ask)(const Asker& me);
};
constexpr Question k_questions[] = {
    {1, ammo},
    {2, health},
    {3, damage_a_second},
    {4, enemy_distance},
    {9, base_distance},
    {10, nearest_enemy_distance},
    {11, has_ammo_for_a_shot},
    {13, crates_near},
    {14, crates_around},
    {15, time_since_hurt},
    {16, word_564},
    {17, attacker_distance},
    {18, enemy_there},
    {19, enemy_is_a_turret_564},
    {20, crates_carried},
    {21, drives},
    {22, team_building},
    {23, team_lacks_crates},
    {24, team_members},
    {25, time_since_28},
    {26, time_since_32},
    {27, pain_lately},
    {28, time_since_36},
    {29, point_near},
    {30, crate_distance},
    {31, is_captain},
    {32, weapon_number},
    {33, enemy_health_percent},
    {34, base_health_percent},
    {35, battle_seconds},
    {36, time_since_crate_on_base},
    {37, base_half_304},
    {38, friend_health_percent},
    {39, friend_weapon_number},
    {40, friend_weapon_number},
    {41, item_distance},
    {42, presses_button_5},
    {43, presses_button_6},
    {44, enemy_sort},
    {45, enemy_of_an_enemy_team},
    {46, enemy_of_an_allied_team},
    {47, enemy_of_own_team},
    {48, enemy_is_a_player},
    {49, friend_distance},
    {50, wanted_vehicle_undriven},
    {51, wanted_vehicle_empty_seats},
    {52, wanted_vehicle_distance},
    {53, stunned_unseen},
    {54, enemy_stunned_unseen},
    {55, frozen},
    {56, enemy_frozen},
    {57, team_members_of_its_attitude},
    {58, time_since_base_event},
    {59, team_players},
    {60, its_attitude},
    {61, enemy_can_be_hit},
    {62, mission_number},
    {63, team_builds_freely},
    {64, free_crates},
    {65, crate_situation},
    {66, enemy_pad_crates},
    {67, crate_there},
    {68, friend_there},
    {69, thing_248_there},
    {70, wanted_vehicle_there},
    {71, word_80119C10},
    {72, base_pad_has_a_special_crate},
    {73, weapon_value},
    {74, weapon_best_distance},
    {75, luck},
    {76, crate_colour},
    {77, thing_244_there},
    {78, thing_248_distance},
    {79, point_distance},
    {80, item_there},
    {81, wanted_vehicle_speed},
    {82, sits_at_the_gun},
    {83, room_for_crates},
    {84, vehicle_species},
    {85, half_848},
    {86, point_there},
    {87, warmth},
    {88, ground_kind},
    {89, enemy_warmth},
    {90, scenery_around},
    {91, vehicle_company},
    {92, in_area_for_its_type},
    {93, vehicle_time_left},
    {94, area_is_its_teams},
    {95, crates_in_nearest_zone},
    {96, boss_about},
    {97, special_crate_time_left},
    {98, marked_scenery_left},
    {99, vehicle_health_percent},
    {100, friend_held_by},
    {101, treasured_unit_home},
    {102, treasured_unit_held_by},
    {103, vehicle_armed},
    {104, vehicle_carries},
    {105, wanted_vehicle_species},
    {106, wanted_vehicle_stands_still},
    // ours
    {107, team_fullness},
    {108, team_unarmed_percent},
    {109, team_builders_percent},
    {110, pointer_order_waits},
    {111, has_loaded_its_crate},
    {112, mine_to_lay},
    {113, danger_with_mines},
};

// A place for each number: this is asked thousands of times a second
class QuestionFinder {
public:
    QuestionFinder() {
        for (const Question& question : k_questions) by_number[question.number] = &question;
    }
    const Question* find(u32 number) const { return number < std::size(by_number) ? by_number[number] : nullptr; }
private:
    const Question* by_number[114] = {};
};
const QuestionFinder g_questions;

} // namespace

// Where a unit measures distances to an enemy or a friend from: the front of its body when that has one, or else the middle
u32 measured_from(u32 buddy) {
    const u32 its_body = buddy + unit::BODY;
    const u32 shape = body::shape(its_body);
    const bool has_front = shape == body::BOX || shape == body::PILLAR;
    return its_body + (has_front ? body::FRONT : body::POSITION);
}

// how cold a unit is past the point where the cold slows it down, in hundredths; 0 for one that is not
u32 frozen_percent(u32 buddy) {
    const u32 slowed_below = mem_read32(COLD_LIMIT) << 6;
    const u32 a_degree = mem_read32(COLD_SCALE); // how much each degree counts, in 4096ths of the whole
    const s32 warmth = unit::warmth(buddy) < COLDEST ? COLDEST : unit::warmth(buddy);
    const s32 past = (s32)((u32)warmth - slowed_below);
    if (past >= 0) return 0;
    return (u32)((s32)((u32)past * (a_degree * PERCENT)) >> 12);
}

bool question_ask(CPU* c, u32 number, u32 of_sense, u32 of_mind, TooNear too_near, u32& points) {
    const Question* question = g_questions.find(number);
    if (!question) return false;
    const Answer answer = question->ask(Asker{c, of_mind, too_near});
    points = answer.given ? points_for(of_sense, answer.number) : 0;
    return true;
}

} // namespace ai

// Ours, for the orders given with the pointer: what senses 98 and 85 ask of a mind (weapon_value, has_ammo_for_a_shot). One
// that has neither drops an order to attack a vehicle, a base or scenery at once (values/minds.txt, state 8)
bool ai_unit_has_a_shot(u32 buddy) {
    const u32 at_hand = ai::weapon_at_hand(buddy), held = unit::in_hand(buddy);
    if (!at_hand || !weapon_type::value(weapon::type(at_hand))) return false;
    return !held || unit::ammo(buddy) >= weapon_type::ammo_a_shot(weapon::type(held));
}
