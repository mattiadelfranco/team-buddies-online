// shots_test.cpp - test harness: the cases on which the routines of shots_*.cpp are compared with the game's own
// (routine_test.h). A battle often has no shot in the air, so each case makes one up: three places of the list of shots
// stand for the shot, for its type and for the places and directions a routine is given. All is put back after a case.
#include "game/battle/weapons/shot_routines.h"
#include "game/recompiled/region.h"
#include "game/battle/vehicles/vehicle_types.h"
#include "routine_test.h"
#include "game/battle/weapons/shots.h"

namespace {

constexpr s32 WHOLE_16_MIN = -32768, WHOLE_16_MAX = 32767;
constexpr s32 ONE = 4096;                          // one, for a direction or a share
constexpr u32 FIRST_VECTOR = 0, SECOND_VECTOR = 8, WRITTEN_VECTOR = 16;   // within the third place

u32 place_in_list(u32 number) { return mem_read32(ra(0x8011A690u)) + number * shot::SIZE; }
// the last three: the game takes places from the first on
u32 made_up_shot() { return place_in_list(shots_most() - 3); }
u32 made_up_type() { return place_in_list(shots_most() - 2); }
u32 made_up_vectors() { return place_in_list(shots_most() - 1); }
u32 made_up_model() { return made_up_vectors(); }

// Mostly what a battle has, often one of those the code decides by (nothing, next to nothing), now and then any that fits
s32 any_number(RoutineCase& test, s32 usual) {
    const u32 kind = test.random(8);
    if (kind == 0) return 0;
    if (kind == 1) return test.random_between(-20, 20);
    if (kind == 2) return test.random_between(WHOLE_16_MIN, WHOLE_16_MAX);
    return test.random_between(-usual, usual);
}

void set_vector(RoutineCase& test, u32 address, s32 usual) {
    for (u32 i = 0; i < 3; i++) test.set16(address + i * 2, (u32)any_number(test, usual));
}

void any_type(RoutineCase& test) {
    const u32 type = made_up_type();
    const u32 kind = test.pick({shot_type::RAY, shot_type::STRAIGHT, shot_type::FUSED, shot_type::SEEKER});
    test.set16(type + shot_type::kind.offset - 1, kind << 8);     // a byte, the second of two
    test.set16(type + shot_type::damage.offset, test.random(65536));
    for (const Field<u16>& field : {shot_type::top_speed, shot_type::speed_gain, shot_type::speed_loss, shot_type::bend,
                                    shot_type::reach, shot_type::push})
        test.set16(field.at(type), (u32)any_number(test, 1000));
}

void any_shot(RoutineCase& test) {
    any_type(test);
    const u32 the_shot = made_up_shot();
    test.argument(0, the_shot);
    test.set32(shot::type.at(the_shot), made_up_type());
    set_vector(test, shot::place.at(the_shot, 0), WHOLE_16_MAX);
    set_vector(test, shot::velocity.at(the_shot, 0), 1000);
    set_vector(test, shot::heading.at(the_shot, 0), ONE);
    test.set16(shot::speed.at(the_shot), (u32)any_number(test, 1000));
    test.set32(shot::body_flags.at(the_shot), test.chance(30) ? shot::FALLS : 0);
    test.set32(shot::range_left.at(the_shot), (u32)test.random_between(-2, 40));
    test.set16(shot::fuse_left.at(the_shot), (u32)test.random_between(-1, 3));
    test.set16(shot::thrust.at(the_shot), test.random(3));
    test.set32(shot::drag.at(the_shot), test.chance(20) ? 0 : test.random(ONE));
    test.set32(shot::state.at(the_shot), test.pick({0u, shot::HAS_RANGE, shot::UPGRADED, shot::HAS_RANGE | shot::UPGRADED}));
}

// The game bends the path of a shot without a heading by what is on its stack: ours does not follow it there
void shot_with_heading(RoutineCase& test) {
    any_shot(test);
    const u32 the_shot = made_up_shot();
    const u32 along = test.random(3);
    test.set16(shot::heading.at(the_shot, along), (u32)test.random_between(1, ONE) * (test.chance(50) ? 1 : -1));
}

// in: (unused), a vector in two registers, where the answer goes
void vector_in_registers(RoutineCase& test) {
    const u32 x = (u16)any_number(test, ONE), y = (u16)any_number(test, ONE), z = (u16)any_number(test, ONE);
    test.argument(1, x | y << 16);
    test.argument(2, z);
    test.argument(3, made_up_vectors() + WRITTEN_VECTOR);
}

// in: (unused), two directions, where the answer goes
void two_directions(RoutineCase& test) {
    set_vector(test, made_up_vectors() + FIRST_VECTOR, ONE);
    set_vector(test, made_up_vectors() + SECOND_VECTOR, ONE);
    test.argument(1, made_up_vectors() + FIRST_VECTOR);
    test.argument(2, made_up_vectors() + SECOND_VECTOR);
    test.argument(3, made_up_vectors() + WRITTEN_VECTOR);
}

// in: the shot, its direction, its speed
void shot_to_send_off(RoutineCase& test) {
    any_shot(test);
    set_vector(test, made_up_vectors() + FIRST_VECTOR, ONE);
    test.argument(1, made_up_vectors() + FIRST_VECTOR);
    test.argument(2, (u32)any_number(test, 1000));
}

// in: the shot, the place of what it hits, the push to add to
void shot_that_hits(RoutineCase& test) {
    any_shot(test);
    set_vector(test, made_up_vectors() + FIRST_VECTOR, WHOLE_16_MAX);
    set_vector(test, made_up_vectors() + SECOND_VECTOR, 1000);
    test.argument(1, made_up_vectors() + FIRST_VECTOR);
    test.argument(2, made_up_vectors() + SECOND_VECTOR);
}

// ---- how a shot begins and ends

// a Buddy of the battle, or no one
u32 any_shooter(RoutineCase& test) {
    const u32 buddy = TEAM_UNITS;
    return unit::type(buddy) && test.chance(70) ? buddy : 0;
}

// what stands in a place before a shot is made there: whatever the last one left
void any_place(RoutineCase& test) {
    any_shot(test);
    const u32 record = made_up_shot();
    for (const Field<u32>& field : {shot::model, shot::shape, shot::prey, shot::owner, shot::spares, shot::shooter, shot::trail})
        test.set32(field.at(record), test.random(65536));
    test.argument(1, test.random(2));
}

void shot_to_launch(RoutineCase& test) {
    any_shot(test);
    const u32 type = made_up_type();
    test.set16(shot_type::top_speed.at(type), 1 + test.random(1000));
    test.set16(shot_type::drag.at(type), test.random(2 * ONE));
    test.set16(shot_type::range.at(type), (u32)any_number(test, 4000));
    test.set16(shot_type::fuse.at(type), test.random(200));
    test.set32(shot_type::has_fuse.at(type), test.random(2));
    test.set16(shot_type::children.at(type), (u32)test.random_between(-1, 2));
    test.argument(1, type);
    test.argument(2, any_shooter(test));
}

// in: a type, who fires
void weapon_that_fires(RoutineCase& test) {
    shot_to_launch(test);
    test.argument(0, test.chance(10) ? 0 : made_up_type());
    test.argument(1, any_shooter(test));
}

// One the battle does not know of, so that nothing else points at it; with a model or without
void shot_to_end(RoutineCase& test) {
    any_shot(test);
    const u32 the_shot = made_up_shot(), model = made_up_model();
    test.set32(shot::thing.at(the_shot), shot::UNKNOWN);
    test.set32(shot::square.at(the_shot), 0);
    test.set32(shot::trail.at(the_shot), 0);
    test.set16(shot::number.at(the_shot), test.random(shots_most()));
    test.set32(shot::model.at(the_shot), test.chance(50) ? model : 0);
    test.set32(drawn_thing::figure.at(model), 0);
    test.set16(model + 8, test.random(4));         // its number in the list of what is drawn
    test.argument(1, test.random(4));
}

// in: the shot, what ended
void shot_that_forgets(RoutineCase& test) {
    any_shot(test);
    const u32 one = made_up_type(), another = made_up_vectors();
    for (const Field<u32>& field : {shot::prey, shot::owner, shot::spares, shot::shooter})
        test.set32(field.at(made_up_shot()), test.pick({one, another, 0u}));
    test.argument(1, one);
}

// ---- whom a blow, an explosion and a puddle touch

// one of those who walk in the battle, 0 when the ones tried are not there
u32 any_walker(RoutineCase& test) {
    constexpr u32 PLACES = 16, TRIES = 20;
    const u32 first = TEAM_UNITS;
    for (u32 i = 0; i < TRIES; i++) {
        const u32 one = first + test.random(PLACES) * unit::SIZE;
        if (unit::type(one) && unit::skeleton(one) && !(unit::state_flags(one) & unit::GONE)) return one;
    }
    return 0;
}

// the sectors of a map of the game's own size, side by side
constexpr u32 SECTORS_TO_SIDE = 8, SECTOR_BYTES = 108;
u32 sector_at(u32 number) { return ra(0x800B2A00u) + number * SECTOR_BYTES; }

// a vehicle, a crate, a piece of scenery ... that stands on the map, 0 for none of that kind
u32 any_thing(RoutineCase& test, ThingKind kind) {
    std::vector<u32> things;
    for (u32 i = 0; i < SECTORS_TO_SIDE * SECTORS_TO_SIDE; i++)
        for (u32 one = sector::first(sector_at(i), kind); one; one = thing::next_in_sector(one))
            things.push_back(one);
    return things.empty() ? 0 : test.pick(things);
}

// the ground at a place becomes water, for this case only
void put_water_at(RoutineCase& test, s32 x, s32 z) {
    constexpr u32 WATER = 3, SIDE = 128;              // a kind of ground for each quarter of a square, a byte
    const u32 kinds = mem_read32(ra(0x800BB3F8u));
    const u32 at = kinds + (u32)((z + (s32)MAP_HX) >> 8) * SIDE + (u32)((x + (s32)MAP_HX) >> 8);
    test.set16(at & ~1u, WATER << 8 | WATER);
}

// the made-up record touches this one: it is where its body is, or next to it
void put_against(RoutineCase& test, u32 one) {
    const u32 the_shot = made_up_shot(), body_of_it = one + thing::BODY;
    const u32 reach = 100 + test.random(600);
    const s32 middle[3] = {body::x(body_of_it), body::y(body_of_it), body::z(body_of_it)};
    for (u32 i = 0; i < 3; i++) {
        const u32 at = (u32)(middle[i] + test.random_between(-100, 100));
        test.set16(shot::place.at(the_shot, i), at);
        test.set16(shot::hits_at.at(the_shot, i), at);
    }
    test.set32(shot::shape.at(the_shot), shot::SPHERE);
    test.set16(shot::reach.at(the_shot), reach);
    test.set32(shot::reach_squared.at(the_shot), reach * reach);
    test.set32(shot::thing.at(the_shot), shot::UNKNOWN);
    test.set32(shot::square.at(the_shot), 0);
}

// in: a blow of one unit on another, HIT_THEM or not
void blow_of(RoutineCase& test, u32 routines) {
    any_shot(test);
    const u32 blow = made_up_shot(), striker = any_walker(test), struck = any_walker(test);
    if (!striker || !struck) return test.skip();
    const u32 other = any_thing(test, test.pick({KIND_CRATE, KIND_VEHICLE, KIND_SCENERY, KIND_SCENERY}));
    const bool on_other = other && test.chance(50);
    put_against(test, on_other ? other : struck);
    if (on_other && test.chance(60)) {             // wide, so that it touches others with it
        test.set32(shot::reach_squared.at(blow), 1000 * 1000);
        test.set16(shot::reach.at(blow), 1000);
    }
    if (test.chance(10)) test.set16(unit::x.at(striker), test.chance(50) ? MAP_HX - 4 : 4 - MAP_HX);   // it strikes off the map
    test.set32(shot::routines.at(blow), routines);
    test.set32(shot::owner.at(blow), striker);
    test.set32(shot::striking_bone.at(blow), unit::striking_bones(striker, test.random(4)));
    test.set16(shot::striking_move.at(blow), test.random(2));
    test.set32(shot::state.at(blow), test.pick({0u, shot::GOING, shot::GOING | shot::UPGRADED}));
    // the types of unit whose blows are special, and one of the usual ones
    if (test.chance(70))
        test.set32(unit_type::number.at(unit::type(striker)), test.pick({0u, 5u, 9u, 17u, 20u, 31u, 33u, 36u, 37u, 38u, 39u}));
    if (test.chance(50)) test.set32(unit::state_flags.at(struck), unit::state_flags(struck) | unit::STUNNED);
    if (test.chance(30)) test.set32(unit::held_by.at(struck), any_walker(test));
    if (test.chance(50)) test.set16(unit::frame_last.at(striker, test.random(2)), (u32)unit::frame(striker, 0));
    test.argument(1, test.chance(90) ? shots::HIT_THEM : test.random(3));
}
void any_blow(RoutineCase& test) { blow_of(test, ra(0x800C81E4u)); }
void any_third_blow(RoutineCase& test) { blow_of(test, ra(0x800C8084u)); }

// in: the blow, who strikes, a bone, which move
void blow_to_strike(RoutineCase& test) {
    any_blow(test);
    const u32 striker = any_walker(test);
    if (!striker) return test.skip();
    test.argument(1, striker);
    test.argument(2, unit::striking_bones(striker, test.random(4)));
    test.argument(3, test.random(2));
}

// in: the blow, a unit it strikes sparks from
void blow_on_thing(RoutineCase& test) {
    any_blow(test);
    test.argument(1, any_walker(test));
}

// in: an explosion among the units, HIT_THEM or not
void any_blast(RoutineCase& test) {
    any_blow(test);
    const u32 blast = made_up_shot();
    test.set32(shot::routines.at(blast), ra(0x800C833Cu));
    test.set32(shot::owner.at(blast), any_shooter(test));
    test.set32(shot::shooter.at(blast), 0);
    test.set32(shot::spares.at(blast), test.chance(30) ? any_walker(test) : 0);
    test.set16(shot_type::temperature.at(made_up_type()), (u32)any_number(test, 100));
}

// a puddle on the ground or above it, new, burning or at its end
void any_puddle(RoutineCase& test) {
    any_blast(test);
    const u32 puddle = made_up_shot(), type = made_up_type();
    test.set32(shot::routines.at(puddle), ra(0x800C8294u));
    test.set16(shot_type::reach.at(type), 50 + test.random(500));
    test.set16(shot_type::fuse.at(type), 1 + test.random(200));
    test.set16(shot::age.at(puddle), test.random(220));
    test.set32(shot::trail.at(puddle), test.chance(50) ? made_up_vectors() : 0);
    test.set16(shot::place.at(puddle, 1), (u32)test.random_between(-600, 200));   // up is negative
    if (test.chance(50)) {                         // anywhere on the map: water too
        const s32 side = 60 * 256;
        test.set16(shot::place.at(puddle, 0), (u32)test.random_between(-side, side));
        test.set16(shot::place.at(puddle, 2), (u32)test.random_between(-side, side));
    }
    if (test.chance(30)) {
        const s32 x = test.random_between(-8000, 8000), z = test.random_between(-8000, 8000);
        test.set16(shot::place.at(puddle, 0), (u32)x);
        test.set16(shot::place.at(puddle, 2), (u32)z);
        test.set16(shot::place.at(puddle, 1), 2000);   // under the ground, so that it is down
        put_water_at(test, x, z);
    }
    for (u32 i = 0; i < 3; i++) test.set16(shot::velocity.at(puddle, i), (u32)any_number(test, 60));
}

// ---- what a shot seeks, and the ground

// A shot that seeks, near someone: fired by a unit, from a vehicle or by no one
void any_seeker(RoutineCase& test) {
    any_shot(test);
    const u32 the_shot = made_up_shot(), type = made_up_type();
    const u32 near = test.chance(70) ? any_walker(test) : any_thing(test, test.pick({KIND_CRATE, KIND_VEHICLE, KIND_SCENERY}));
    if (!near) return test.skip();
    const s32 away = test.pick({50, 500, 3000});
    for (u32 i = 0; i < 3; i++) {
        const s32 middle = (s16)mem_read16(near + thing::BODY + body::POSITION + i * 2);
        test.set16(shot::place.at(the_shot, i), (u32)(middle + (test.chance(5) ? 0 : test.random_between(-away, away))));
    }
    if (MAP_BIG && test.chance(30)) {              // from the far end of a big map: more than 16 bits away
        const u32 axis = test.pick({0u, 2u});
        const s32 middle = (s16)mem_read16(near + thing::BODY + body::POSITION + axis * 2), edge = (s32)MAP_HX - 100;
        test.set16(shot::place.at(the_shot, axis), (u32)(middle > 0 ? -edge : edge));
    }
    const u32 vehicle_of_it = any_thing(test, KIND_VEHICLE);
    test.set32(shot::owner.at(the_shot), test.pick({any_walker(test), any_walker(test), vehicle_of_it, 0u}));
    test.set32(shot::shooter.at(the_shot), test.chance(50) ? any_walker(test) : 0);
    if (vehicle_of_it && test.chance(60)) test.set32(vehicle::gunner.at(vehicle_of_it), any_walker(test));
    test.set32(shot::thing.at(the_shot), shot::UNKNOWN);
    test.set32(shot_type::number.at(type), test.chance(30) ? 77 : test.random(82));
    test.set32(shot_type::beam.at(type), test.chance(30));
    test.set32(shot_type::seeks_aside.at(type), test.chance(30));
    test.set16(shot_type::seek_distance.at(type), test.pick({300u, 2000u, 6000u, 30000u}));
    test.set16(shot_type::seek_cone.at(type), test.random(ONE / 2));
    if (const u32 one = any_walker(test)) {
        if (test.chance(40)) test.set32(unit_type::number.at(unit::type(one)), test.pick({34u, 52u}));
        if (test.chance(20)) test.set16(unit::hurt.at(one), (u32)unit::life(one));
    }
}

// in: the shot, the first of a list or the sector, the best so far, where its score is
void best_so_far(RoutineCase& test, u32 where) {
    constexpr u32 WORST = 0x7FFFFFFF;
    const u32 score_at = made_up_vectors();
    test.argument(1, where);
    test.argument(2, test.chance(70) ? 0 : any_walker(test));
    test.argument(3, score_at);
    test.set32(score_at, test.chance(70) ? WORST : test.random(8000));
}
void list_to_search(RoutineCase& test) {
    any_seeker(test);
    const u32 kind = test.pick({KIND_UNIT, KIND_UNIT, KIND_CRATE, KIND_VEHICLE, KIND_SCENERY});
    u32 first = 0;
    for (u32 tries = 0; tries < 20 && !first; tries++)
        first = sector::first(sector_at(test.random(SECTORS_TO_SIDE * SECTORS_TO_SIDE)), kind);
    best_so_far(test, first);
}
void sector_to_search(RoutineCase& test) {
    any_seeker(test);
    best_so_far(test, sector_at(test.random(SECTORS_TO_SIDE * SECTORS_TO_SIDE)));
}

// A vehicle where the battle has none on the map: what the shots ask of one, and nothing else
u32 made_up_vehicle(RoutineCase& test) {
    constexpr u32 PLACES = 3, TYPE = 512;                // it is longer than a shot; its type lies within it
    const u32 vehicle_at = place_in_list(shots_most() - 3 - PLACES);
    test.set32(thing::routines.at(vehicle_at), vehicles_ours::types().front()->mark);
    test.set32(vehicle::type.at(vehicle_at), vehicle_at + TYPE);
    test.set32(vehicle::gunner.at(vehicle_at), 0);
    set_vector(test, vehicle_at + thing::BODY + body::POSITION, WHOLE_16_MAX);
    for (u32 i = 0; i < 9; i++) {
        test.set16(unit::aim_tilt.at(vehicle_at, i), (u32)any_number(test, ONE));
        test.set16(unit::body_turn.at(vehicle_at, i), (u32)any_number(test, ONE));
        test.set32(vehicle::seats.at(vehicle_at, i), 0);
    }
    return vehicle_at;
}
u32 any_vehicle(RoutineCase& test) {
    const u32 real = any_thing(test, KIND_VEHICLE);
    return real ? real : made_up_vehicle(test);
}

// A shot in the air, just in the ground or deep in it, of each kind
void shot_at_ground(RoutineCase& test) {
    any_shot(test);
    const u32 the_shot = made_up_shot(), type = made_up_type();
    const s32 side = 60 * 256;
    test.set16(shot::place.at(the_shot, 0), (u32)test.random_between(-side, side));
    test.set16(shot::place.at(the_shot, 1), (u32)test.random_between(-900, 900));   // up is negative
    test.set16(shot::place.at(the_shot, 2), (u32)test.random_between(-side, side));
    test.set16(shot::velocity.at(the_shot, 1), (u32)test.random_between(-20, 1200));
    if (test.chance(20)) {                         // straight down
        test.set16(shot::velocity.at(the_shot, 0), 0);
        test.set16(shot::velocity.at(the_shot, 2), 0);
        if (test.chance(30)) test.set16(shot::velocity.at(the_shot, 1), 0);
    }
    test.set16(shot::thrust.at(the_shot), test.random(1000));
    test.set16(shot::spin.at(the_shot), test.random(65536));
    test.set16(shot_type::bounce.at(type), test.chance(40) ? 0 : test.random(ONE));
    test.set32(shot_type::flags.at(type), test.random(8));
    test.set32(shot::state.at(the_shot), test.random(32));
    test.set32(shot::body_flags.at(the_shot), test.pick({0u, shot::FALLS, shot::UNKNOWN_200, 0x40000u}));
}

// ---- a shot in the air

// turned any way, on the map or at its edge, slow or fast, in range or out of it
void any_flying(RoutineCase& test) {
    any_seeker(test);
    const u32 the_shot = made_up_shot(), type = made_up_type();
    for (u32 i = 0; i < 9; i++) test.set16(shot::turned.at(the_shot, i), (u32)any_number(test, ONE));
    if (test.chance(30)) {                         // straight up or down, or level along z
        const bool level = test.chance(50);
        test.set16(shot::heading.at(the_shot, 0), 0);
        test.set16(shot::heading.at(the_shot, level ? 1 : 2), 0);
        test.set16(shot::heading.at(the_shot, level ? 2 : 1), (u32)(test.chance(50) ? ONE : -ONE));
        if (test.chance(50)) test.set16(shot::turned.at(the_shot, 1), 0), test.set16(shot::turned.at(the_shot, 7), 0);
    }
    if (test.chance(20)) {
        const s32 rim = 60 * 256 + test.random_between(0, 1200);
        test.set16(shot::place.at(the_shot, test.pick({0u, 2u})), (u32)(test.chance(50) ? rim : -rim));
    }
    test.set32(shot::body_flags.at(the_shot), test.pick({0u, 0u, shot::FALLS, shot::ON_GROUND}));
    test.set32(shot::state.at(the_shot), test.random(32));
    test.set32(shot::trail.at(the_shot), 0);
    test.set16(shot::spin.at(the_shot), test.random(65536));
    test.set16(shot::choose_again.at(the_shot), (u32)test.random_between(-1, 3));
    test.set32(shot_type::flags.at(type), test.random(64));
    test.set16(shot_type::gravity.at(type), test.random(3000));
    test.set16(shot_type::lightness.at(type), (u32)any_number(test, 6000));
    test.set32(shot_type::keeps_level.at(type), test.chance(30));
    test.set16(shot_type::bounce.at(type), test.chance(50) ? 0 : test.random(ONE));
    test.set16(shot_type::choose_every.at(type), test.random(20));
    test.set32(shot::spares.at(the_shot), 0);
}

// one with something to go for, near or far, ahead or behind, or with nothing
void shot_that_seeks(RoutineCase& test) {
    any_flying(test);
    const u32 the_shot = made_up_shot(), prey = test.chance(80) ? any_walker(test) : 0;
    test.set32(shot::prey.at(the_shot), prey);
    test.set32(shot::range_left.at(the_shot), test.chance(90) ? 1000 : 0);
    test.set16(shot_type::reach.at(made_up_type()), test.pick({0u, 60u, 200u, 1500u}));
    test.set16(shot_type::bend.at(made_up_type()), test.random(400));
    if (!prey || !test.chance(40)) return;
    // right at it or right away from it, along an axis
    const u32 axis = test.pick({0u, 2u});
    for (u32 i = 0; i < 3; i++) {
        const s32 middle = (s16)mem_read16(prey + thing::BODY + body::POSITION + i * 2);
        test.set16(shot::place.at(the_shot, i), (u32)(middle - (i == axis ? 2000 : 0)));
        test.set16(shot::heading.at(the_shot, i), (u32)(i == axis ? (test.chance(50) ? ONE : -ONE) : test.pick({0, 0, 700})));
    }
}

// A whole step of a shot, with all that may end it. It has no shape to touch things with but its sphere
void shot_with_step(RoutineCase& test) {
    if (test.chance(50)) shot_that_seeks(test);
    else any_flying(test);
    const u32 the_shot = made_up_shot(), type = made_up_type();
    test.set32(shot::routines.at(the_shot), ra(0x800C7F44u));
    test.set32(shot::shape.at(the_shot), shot::SPHERE);
    const u32 reach = 20 + test.random(300);
    test.set16(shot::reach.at(the_shot), reach);
    test.set32(shot::reach_squared.at(the_shot), reach * reach);
    for (u32 i = 0; i < 3; i++) test.set16(shot::hits_at.at(the_shot, i), (u32)shot::place(the_shot, i));
    test.set32(shot::square.at(the_shot), 0);
    test.set32(shot::model.at(the_shot), 0);
    test.set16(shot::weapon.at(the_shot), test.random(89));
    test.set32(shot_type::number.at(type), test.pick({7u, 9u, 18u, 19u, 23u, 42u, 45u, 61u, 63u, 70u, test.random(82)}));
    test.set16(shot_type::children.at(type), (u32)-1);
    const u32 kind = test.pick({shot_type::RAY, shot_type::STRAIGHT, shot_type::STRAIGHT, shot_type::FUSED, shot_type::SEEKER,
                                shot_type::CLUSTER});
    test.set16(type + shot_type::kind.offset - 1, kind << 8);
    test.set16(shot_type::damage.at(type), test.pick({5u, 20u, 40u}));
    test.set32(shot_type::beam.at(type), test.chance(5));
    test.set32(shot::state.at(the_shot), test.random(32) | (test.chance(80) ? shot::GOING : 0));
    test.set32(shot::trail.at(the_shot), test.chance(40) ? made_up_vectors() : 0);
}

// ---- a shot that leaves its weapon, that bursts, and the rays

// what someone in the battle has in its hands, 0 when the ones tried have nothing
u32 any_held_weapon(RoutineCase& test) {
    for (u32 tries = 0; tries < 20; tries++) {
        const u32 one = any_walker(test);
        if (one && unit::in_hand(one)) return unit::in_hand(one);
    }
    return 0;
}

void any_number_of_shot(RoutineCase& test, std::initializer_list<u32> special) {
    test.set32(shot_type::number.at(made_up_type()), test.chance(80) ? test.pick(special) : test.random(82));
}

// in: the shot, the angle it leaves at to one side. Fired on foot, from a seat or by a vehicle's own weapon
void shot_that_leaves(RoutineCase& test) {
    shot_that_seeks(test);
    const u32 the_shot = made_up_shot(), type = made_up_type();
    const u32 held = any_held_weapon(test), walker = any_walker(test), ride = any_vehicle(test);
    if (!held || !walker) return test.skip();
    const bool by_vehicle = ride && test.chance(35);
    const u32 who = by_vehicle ? ride : walker;
    test.set32(shot::owner.at(the_shot), who);
    test.set32(unit::in_hand.at(who), held);
    test.set16(unit::pace.at(who), (u32)any_number(test, 600));
    if (ride) {
        test.set16(unit::pace.at(ride), (u32)any_number(test, 600));
        test.set32(vehicle::weapon.at(ride), test.pick({held, 0u}));
        test.set32(vehicle::second_weapon.at(ride), test.pick({held, 0u}));
        test.set32(vehicle_type::weapon_turns.at(vehicle::type(ride)), test.random(2));
        test.set32(vehicle_type::second_weapon_turns.at(vehicle::type(ride)), test.random(2));
        test.set16(vehicle::weapon_facing.at(ride), test.random(65536));
        for (u32 seat = 0; seat < 9; seat++) test.set16(vehicle::seat_facing.at(ride, seat), test.random(65536));
    }
    if (!by_vehicle && ride && test.chance(40)) {
        test.set32(unit::vehicle.at(who), ride);
        if (test.chance(80)) test.set32(vehicle::seats.at(ride, test.random(9)), who);
    }
    const u32 weapon_numbers = weapon::type(held);
    test.set16(weapon::number.at(weapon_numbers), test.random(89));
    test.set32(weapon_type::tilt.at(weapon_numbers), (u32)test.random_between(-600, 600));
    test.set16(weapon_type::shot_speed.at(weapon_numbers), (u32)any_number(test, 800));
    any_number_of_shot(test, {0u, 1u, 14u, 19u, 23u, 42u, 56u, 61u, 64u, 77u, 3u});
    const u32 kind = test.pick({shot_type::RAY, shot_type::STRAIGHT, shot_type::SEEKER});
    test.set16(type + shot_type::kind.offset - 1, kind << 8);
    test.set32(shot_type::beam.at(type), test.chance(15));
    test.set16(shot_type::range.at(type), test.random(6000));
    test.set32(shot::state.at(the_shot), test.random(64));
    test.argument(1, test.chance(50) ? 0 : (u32)test.random_between(-500, 500));
}

// one over the ground or in it, that bursts into a few, many or none
void shot_that_bursts(RoutineCase& test) {
    any_flying(test);
    const u32 the_shot = made_up_shot(), type = made_up_type(), child_type = place_in_list(shots_most() - 4), ROW = 5;
    test.set32(ra(0x8011A698u) + ROW * 4, child_type);
    test.set16(shot_type::child.at(type), test.chance(90) ? ROW : (u32)-1);
    test.set16(shot_type::children.at(type), test.pick({0u, 1u, 2u, 3u, 5u, 8u}));
    test.set16(type + shot_type::kind.offset - 1, (test.chance(60) ? shot_type::CLUSTER : shot_type::STRAIGHT) << 8);
    test.set32(shot_type::number.at(child_type), test.chance(20) ? 83 : test.random(82));
    test.set16(child_type + shot_type::kind.offset - 1, (test.chance(30) ? shot_type::PUDDLE : shot_type::STRAIGHT) << 8);
    test.set16(shot_type::damage.at(child_type), 10);
    test.set16(shot_type::top_speed.at(child_type), 1 + test.random(700));
    test.set16(shot_type::speed_gain.at(child_type), test.random(50));
    test.set16(shot_type::drag.at(child_type), test.random(400));
    test.set16(shot_type::range.at(child_type), test.chance(30) ? 0 : test.random(3000));
    test.set16(shot_type::reach.at(child_type), 50 + test.random(400));
    test.set16(shot_type::fuse.at(child_type), 1 + test.random(100));
    test.set32(shot_type::has_fuse.at(child_type), test.random(2));
    test.set32(shot_type::flags.at(child_type), 0);
    test.set16(shot_type::children.at(child_type), 0);
    test.set32(shot_type::beam.at(child_type), test.chance(10));
    test.set32(shot_type::seeks_aside.at(child_type), test.chance(20));
    test.set16(shot_type::temperature.at(child_type), (u32)test.random_between(-20, 20));
    test.set16(shot::angles.at(the_shot, 0) + 2, test.random(65536));
    test.set32(shot::owner.at(the_shot), any_shooter(test));
    if (test.chance(60)) test.set16(shot::place.at(the_shot, 1), (u32)test.random_between(-3000, 0));
}

// a ray that finds something to strike, or nothing, now or never yet
void any_ray(RoutineCase& test) {
    any_seeker(test);
    const u32 ray = made_up_shot(), type = made_up_type(), range = 500 + test.random(5000);
    test.set16(type + shot_type::kind.offset - 1, shot_type::RAY << 8);
    test.set16(shot_type::damage.at(type), 10);
    any_number_of_shot(test, {8u, 11u, 40u, 68u, 76u});
    test.set16(shot_type::range.at(type), range);
    test.set32(shot::range_left.at(ray), test.chance(60) ? range : test.random(range));
    if (test.chance(30)) test.set16(shot_type::seek_distance.at(type), 0);   // it finds nothing
    if (!shot::owner(ray)) test.set32(shot::owner.at(ray), any_walker(test));
    if (test.chance(20)) test.set16(shot::place.at(ray, test.pick({0u, 2u})), (u32)(test.chance(50) ? MAP_HX - 100 : 100 - MAP_HX));
    const u32 rider = any_walker(test), ride = any_vehicle(test);
    if (rider && ride && test.chance(40)) test.set32(unit::vehicle.at(rider), ride);
}

// a beam at someone, at a thing in its way, or at nothing
void any_beam(RoutineCase& test) {
    any_seeker(test);
    const u32 beam = made_up_shot(), type = made_up_type(), held = any_held_weapon(test), who = any_walker(test);
    if (!held || !who) return test.skip();
    test.set32(shot::owner.at(beam), who);
    test.set32(unit::in_hand.at(who), held);
    test.set32(unit::target.at(who), test.chance(60) ? any_walker(test) : 0);
    test.set32(shot::spares.at(beam), test.chance(30) ? any_walker(test) : 0);
    test.set16(shot::weapon.at(beam), test.random(89));
    test.set16(shot_type::range.at(type), test.random(8000));
    test.set16(shot_type::damage.at(type), 10);
    any_number_of_shot(test, {5u, 62u, 10u, 12u, 37u, 48u, 36u, 77u, 8u});
    if (test.chance(50)) test.set16(shot::heading.at(beam, 1), (u32)test.random_between(-200, 200));
}

// a shot against someone or something, that was above it a step ago or not
void shot_that_touches(RoutineCase& test) {
    any_flying(test);
    const u32 the_shot = made_up_shot(), type = made_up_type(), walker = any_walker(test);
    const u32 other = any_thing(test, test.pick({KIND_CRATE, KIND_VEHICLE, KIND_VEHICLE, KIND_SCENERY}));
    const u32 struck = other && test.chance(60) ? other : walker;
    if (!struck) return test.skip();
    put_against(test, struck);
    test.set16(shot::last_place.at(the_shot, 1), (u32)test.random_between(-1500, 300));
    test.set16(shot::age.at(the_shot), test.random(60));
    test.set32(shot::owner.at(the_shot), test.pick({struck, walker, any_walker(test), 0u}));
    test.set32(shot::spares.at(the_shot), test.chance(30) ? struck : 0);
    if (walker && other && test.chance(20)) test.set32(unit::vehicle.at(walker), other);
    test.set16(shot_type::reach.at(type), test.chance(50) ? test.random(65) : test.random(600));
    test.set16(shot_type::damage.at(type), 10);
}

// what the battle has at this step
void nothing_to_prepare(RoutineCase&) {}

const RoutineTests tests("shots", {
    {"damage", ra(0x80108500u), shots::damage, ANSWERS, any_shot},
    {"burn_fuse", ra(0x80108BE8u), shots::burn_fuse, ANSWERS, any_shot},
    {"direction", ra(0x80109938u), shots::direction, NO_ANSWER, vector_in_registers},
    {"slow_by_drag", ra(0x80109CC0u), shots::slow_by_drag, NO_ANSWER, any_shot},
    {"gain_speed", ra(0x8010A050u), shots::gain_speed, NO_ANSWER, any_shot},
    {"lose_speed", ra(0x8010A140u), shots::lose_speed, NO_ANSWER, any_shot},
    {"follow_velocity", ra(0x8010A1D4u), shots::follow_velocity, NO_ANSWER, any_shot},
    {"stop", ra(0x8010A6D8u), shots::stop, NO_ANSWER, any_shot},
    {"angles_to_look_along", ra(0x8010A73Cu), shots::angles_to_look_along, NO_ANSWER, vector_in_registers},
    {"bend_path", ra(0x8010A8CCu), shots::bend_path, NO_ANSWER, shot_with_heading},
    {"square_to_both", ra(0x8010AB3Cu), shots::square_to_both, ANSWERS, two_directions},
    {"send_off", ra(0x8010C12Cu), shots::send_off, NO_ANSWER, shot_to_send_off},
    {"add_push", ra(0x8010C194u), shots::add_push, NO_ANSWER, shot_that_hits},
    {"take_place", ra(0x80106E34u), shots::take_place, ANSWERS, nothing_to_prepare},
    {"make_and_launch", ra(0x80106EA0u), shots::make_and_launch, ANSWERS, weapon_that_fires},
    {"step_all", ra(0x80106F58u), shots::step_all, NO_ANSWER, nothing_to_prepare},
    {"give_place_back", ra(0x80107024u), shots::give_place_back, NO_ANSWER, shot_to_end},
    {"make", ra(0x8010779Cu), shots::make, ANSWERS, any_place},
    {"make_unused", ra(0x801077FCu), shots::make_unused, ANSWERS, any_place},
    {"end", ra(0x80107868u), shots::end, NO_ANSWER, shot_to_end},
    {"tell_kind", ra(0x80107930u), shots::tell_kind, ANSWERS, any_shot},
    {"is_no_blow", ra(0x8010C114u), shots::is_no_blow, ANSWERS, any_shot},
    {"tell_sort", ra(0x80107938u), shots::tell_sort, ANSWERS, any_shot},
    {"launch", ra(0x80107988u), shots::launch, ANSWERS, shot_to_launch},
    {"forget", ra(0x80109C40u), shots::forget, NO_ANSWER, shot_that_forgets},
    {"leave_battle", ra(0x8010A030u), shots::leave_battle, NO_ANSWER, shot_to_end},
    {"end_blow", ra(0x8010D230u), shots::end_blow, NO_ANSWER, shot_to_end},
    {"make_blow", ra(0x8010D284u), shots::make_blow, ANSWERS, any_place},
    {"end_second_blow", ra(0x8010DC90u), shots::end_second_blow, NO_ANSWER, shot_to_end},
    {"make_second_blow", ra(0x8010DCE4u), shots::make_second_blow, ANSWERS, any_place},
    {"end_third_blow", ra(0x8010DD20u), shots::end_third_blow, NO_ANSWER, shot_to_end},
    {"make_third_blow", ra(0x8010DD74u), shots::make_third_blow, ANSWERS, any_place},
    {"end_blast", ra(0x8010DF10u), shots::end_blast, NO_ANSWER, shot_to_end},
    {"make_blast", ra(0x8010DF64u), shots::make_blast, ANSWERS, any_place},
    {"forget_striker", ra(0x8010DBCCu), shots::forget_striker, NO_ANSWER, shot_that_forgets},
    {"launch_blast", ra(0x8010DFE0u), shots::launch_blast, ANSWERS, shot_to_launch},
    {"end_puddle", ra(0x8010E104u), shots::end_puddle, NO_ANSWER, shot_to_end},
    {"make_puddle", ra(0x8010E1A0u), shots::make_puddle, ANSWERS, any_place},
    {"launch_puddle", ra(0x8010E1E0u), shots::launch_puddle, ANSWERS, shot_to_launch},
    {"blow_damage", ra(0x8010D2F4u), shots::blow_damage, ANSWERS, any_blow},
    {"strike", ra(0x8010D334u), shots::strike, NO_ANSWER, blow_to_strike},
    {"first_place", ra(0x8010D39Cu), shots::first_place, NO_ANSWER, any_blow},
    {"step_blow", ra(0x8010D5A0u), shots::step_blow, ANSWERS, any_blow},
    {"move_blow", ra(0x8010D704u), shots::move_blow, NO_ANSWER, any_blow},
    {"sort_of_blow", ra(0x8010D8F0u), shots::sort_of_blow, ANSWERS, any_blow},
    {"blow_touches", ra(0x8010D8F8u), shots::blow_touches, ANSWERS, any_blow},
    {"spark", ra(0x8010DC0Cu), shots::spark, NO_ANSWER, blow_on_thing},
    {"sort_of_second_blow", ra(0x8010DD18u), shots::sort_of_second_blow, ANSWERS, any_blow},
    {"third_blow_touches", ra(0x8010DDA8u), shots::third_blow_touches, ANSWERS, any_third_blow},
    {"sort_of_third_blow", ra(0x8010DF08u), shots::sort_of_third_blow, ANSWERS, any_blow},
    {"step_blast", ra(0x8010E010u), shots::step_blast, ANSWERS, any_blast},
    {"blast_touches", ra(0x8010E04Cu), shots::blast_touches, ANSWERS, any_blast},
    {"step_puddle", ra(0x8010E298u), shots::step_puddle, ANSWERS, any_puddle},
    {"best_in_list", ra(0x801085F8u), shots::best_in_list, ANSWERS, list_to_search},
    {"best_in_sector", ra(0x80108AB0u), shots::best_in_sector, ANSWERS, sector_to_search},
    {"find_prey", ra(0x80108B4Cu), shots::find_prey, ANSWERS, any_seeker},
    {"meet_ground", ra(0x80108C54u), shots::meet_ground, NO_ANSWER, shot_at_ground},
    {"seek", ra(0x801091C0u), shots::seek, NO_ANSWER, shot_that_seeks},
    {"stay_on_map", ra(0x80109E78u), shots::stay_on_map, ANSWERS, any_flying},
    {"move", ra(0x8010A264u), shots::move, NO_ANSWER, any_flying},
    {"place_body", ra(0x8010B7E0u), shots::place_body, NO_ANSWER, any_flying},
    {"leave_fire", ra(0x8010C2E4u), shots::leave_fire, NO_ANSWER, any_flying},
    {"step", ra(0x80107B3Cu), shots::step, ANSWERS, shot_with_step},
    {"leave_weapon", ra(0x8010B81Cu), shots::leave_weapon, NO_ANSWER, shot_that_leaves},
    {"burst", ra(0x8010CBE8u), shots::burst, NO_ANSWER, shot_that_bursts},
    {"step_ray", ra(0x8010AC74u), shots::step_ray, ANSWERS, any_ray},
    {"strike_at_once", ra(0x8010C390u), shots::strike_at_once, NO_ANSWER, any_beam},
    {"shot_touches", ra(0x8010B484u), shots::shot_touches, ANSWERS, shot_that_touches},
});

}
