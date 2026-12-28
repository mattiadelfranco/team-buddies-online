// scenery_hangar.cpp - the rewrite, family OURS_SCENERY: the hangar, a base that builds units of its own. Crates come down
// through its shutter, and when it has a pile of eight its door opens and two units come out, one for each of the level's last
// two groups. Four turrets on it guard it: until they are wrecked nothing hurts it, and the holes they leave smoke and spit
// puddles of fire. And at a beacon a unit comes back into the battle.
#include "hangar.h"
#include "scenery.h"
#include "game/battle/vehicles/vehicles.h"

namespace scenery_ours {
namespace {

const u32 NAME_SHUTTER = ra(0x80053E34u), NAME_DOOR = ra(0x80053E3Cu), NAME_ATTACH_TURRET = ra(0x80053E44u);   // on the disc

const u32 ROUTINE_CRATE_ON_PAD = ra(0x800E942Cu); // (a pad, a square): the crate there, 0 none
const u32 ROUTINE_NEW_PLACED_UNIT = ra(0x80071440u); // (a type) -> a new unit of the level's own
const u32 ROUTINE_EQUIP = ra(0x8005B490u);       // (a unit): what its type comes with
const u32 ROUTINE_SET_TEAM = ra(0x8005469Cu);    // (a unit, a team): it is that team's, and stands on its pad
const u32 ROUTINE_ADD_MEMBER = ra(0x80078D34u);  // (a team, a unit)
const u32 STATE_TABLES = ra(0x80119968u);        // for each type of mind, -> its states
const u32 ROUTINE_TAKE_SHOT = ra(0x80106E34u);   // (): a free place in the list of shots, 0 none
const u32 ROUTINE_MAKE_PUDDLE = ra(0x8010E1A0u); // (that place, 1): a shot of the kind that lies on the ground
const u32 PUDDLE_OF_FIRE = ra(0x8011A7B8u);      // -> its type (shot_type)
const u32 ROUTINE_MAKE_BOLT = ra(0x80087574u);   // (a small effect, from where, to where, its width, how it looks, 1)
const u32 ROUTINE_MOVE_BODY = ra(0x80080EF4u);   // (a body, where its middle comes)

constexpr s32 UNITS_OF_A_GROUP = 4;              // it builds no more for a group with so many
constexpr u32 RECIPE = 11, CRATES_OF_A_UNIT = 8; // what comes down, and how many crates that is
constexpr u32 TURRET = 79;                       // the vehicle that guards it
constexpr s32 NEARLY_BROKEN = 50;                // life left: then it works faster

// ---------------------------------------------------------------- the parts of its model
// Calls `what` with each part whose name begins so, its number and the letter that follows
template <class Do> void for_each_part_called(u32 one, u32 name, u32 letters, Do what) {
    const u32 its_mesh = mesh_of(one), first = mesh::parts(its_mesh);
    for (u32 number = 0; number < (u16)mesh::part_count(its_mesh); number++) {
        const u32 part = first + number * mesh_part::SIZE, its_name = part + mesh_part::NAME;
        u32 same = 0;
        while (same < letters && mem_read8(its_name + same) == mem_read8(name + same)) same++;
        if (same == letters) what(part, number);
    }
}

// The name ends in 1 or 2: which of the two it is
void note_part(const Fields<u8>& which, u32 one, u32 digit_at, u32 number) {
    const u32 index = mem_read8(digit_at) - '1';
    if (index < which.count) which.set(one, index, (u8)number);
}

// ---------------------------------------------------------------- the crates that come down
bool needs_units() {
    return (s32)team::alive(team_of_hangar(1)) < UNITS_OF_A_GROUP || (s32)team::alive(team_of_hangar(2)) < UNITS_OF_A_GROUP;
}
bool has_pile(CPU* c, u32 one) { return shots::call_game(c, ROUTINE_CRATES_ON_PAD, scenery::base(one)) >= CRATES_OF_A_UNIT; }

void order_pile(CPU* c, u32 one) {
    constexpr u32 STEPS_BETWEEN = 26;
    constexpr s16 HIGH_UP = -8192, SPEED = 1920;
    if (mem_read32(BATTLE_CLOCK) - scenery::last_pile(one) < STEPS_BETWEEN) return;
    if (has_pile(c, one) || !needs_units()) return;
    const u32 pile = shots::call_game(c, ROUTINE_DROP_PILE, scenery::base(one), RECIPE, 1);
    if (!pile) return;
    lists::start_to_watch(one, pile);
    scenery::falling_pile.set(one, pile);
    crate::y.set(pile, HIGH_UP);
    crate::speed_y.set(pile, SPEED);
    set_flag(crate::flags, pile, crate::MEETS_ONLY_CRATES);
}

// -> whether it is near enough for the shutter to be open
bool guide_pile(CPU* c, u32 one) {
    constexpr s32 FASTEST = 7680, FASTEST_NEARLY_BROKEN = 15360;
    constexpr s32 IS_IN = 256, IS_NEAR = 2048;
    const u32 pile = scenery::falling_pile(one);
    const s32 fastest = life_left(one) < NEARLY_BROKEN ? FASTEST_NEARLY_BROKEN : FASTEST;
    if (crate::speed_y(pile) > fastest) crate::speed_y.set(pile, (s16)fastest);
    const s32 above = thing::y(one) - crate::y(pile);
    if (above < IS_IN) {
        lists::watch_once_less(one, pile);
        scenery::falling_pile.set(one, 0);
        scenery::last_pile.set(one, (u16)mem_read32(BATTLE_CLOCK));
    }
    return above <= IS_NEAR;
}

// ---------------------------------------------------------------- its shutter and its door
constexpr u32 MOVES_IN_A_STEP = 50, SHUTTER_OPEN = 256, DOOR_OPEN = 512;
u16 closed_a_little(u32 open) { return (u16)(open > MOVES_IN_A_STEP ? open - MOVES_IN_A_STEP : 0); }

void move_shutter(u32 one, bool opens) {
    const u32 open = scenery::shutter_open(one);
    scenery::shutter_open.set(one, opens ? (u16)std::min(open + MOVES_IN_A_STEP, SHUTTER_OPEN) : closed_a_little(open));
}

void move_door(u32 one, bool opens) {
    const u32 open = scenery::door_open(one);
    scenery::door_open.set(one, opens && open < DOOR_OPEN ? (u16)(open + MOVES_IN_A_STEP) : closed_a_little(open));
}

// ---------------------------------------------------------------- the units that come out
// How far it is from its middle to its front, and as far again as that is of 256
Vector way_out(u32 one) {
    const s32 facing = thing::facing(one), front = body::box_depth(one + thing::BODY) + 256;
    return {(s16)(shots::sine(facing) * front >> 13), 0, (s16)(shots::cosine(facing) * front >> 13)};
}

void make_twice_as_big(u32 its_body) {
    const u32 radius = (u32)(2 * physics::radius_of(its_body)) & 0xFFFF;
    body::radius.set(its_body, (u16)radius);
    body::pillar_height.set(its_body, (u16)(2 * body::pillar_height(its_body)));
    body::radius_squared.set(its_body, radius * radius);
}

void send_out_unit(CPU* c, u32 one, u32 group, const Vector& ahead, s32 aside) {
    const u32 type = random_number(c) & 1 ? unit_type::MECH_GATLING : unit_type::MECH_LASER;
    const u32 guard = new_guard(c, type, group);
    thing::x.set(guard, (s16)(body::x(one + thing::BODY) + ahead.x * 3 / 2 + aside));
    thing::z.set(guard, (s16)(body::z(one + thing::BODY) + ahead.z * 3 / 2 + aside));
    thing::y.set(guard, ground_height(c, one + thing::POSITION));
    join_group(c, guard, group);
    make_twice_as_big(guard + thing::BODY);
}

void send_out_units(CPU* c, u32 one) {
    constexpr u32 DOOR_BLAST = 10;               // a ready-made effect,
    constexpr s32 SPREAD = 3;                    // and how far it spreads each way
    constexpr s32 APART = 500;
    const Vector ahead = way_out(one), middle = physics::middle_of(one + thing::BODY);
    {
        const StackRoom room(c, 2 * position::SIZE);
        const u32 place = room.address(), box = room.at(position::SIZE);
        copy_place(place, one + thing::BODY + body::POSITION);
        write_vector(place, {middle.x + ahead.x, middle.y, middle.z + ahead.z});
        write_vector(box, {SPREAD, SPREAD, SPREAD});
        shots::call_game(c, ROUTINE_SHOW, DOOR_BLAST, place, box);
    }
    team::captain.set(team_of_hangar(1), 0);
    team::build_item.set(team_of_hangar(1), RECIPE);
    if (const u32 used_up = shots::call_game(c, ROUTINE_CRATE_ON_PAD, scenery::base(one), 0))
        set_flag(crate::flags, used_up, crate::OVER);
    for (u32 from_the_end = 2; from_the_end; from_the_end--) {
        const u32 group = team_of_hangar(from_the_end);
        if ((s32)team::alive(group) < UNITS_OF_A_GROUP) send_out_unit(c, one, group, ahead, from_the_end == 2 ? APART : 0);
    }
}

// ---------------------------------------------------------------- the holes where its turrets were
void smoke_from_hole(CPU* c, u32 hole) {
    constexpr s32 SIZE = 64;
    constexpr u8 PICTURE = 3;
    constexpr u32 RED = 192, RED_LOSS = 48;
    for (const u32 kind : {effects::EVERY_WAY, effects::SPLASH})
        effects::make_cloud_at(effects::take_effect(c), hole, 0, {kind, SIZE, PICTURE, RED, RED_LOSS});
}

// A puddle of fire that lands beyond the hole, as seen from the middle, and a bolt that shows where from
void spit_fire(CPU* c, u32 one, u32 hole) {
    constexpr u32 BOLT_WIDTH = 150, BOLT_LOOK = 4;
    constexpr s16 PACE = 4;
    const u32 place = shots::call_game(c, ROUTINE_TAKE_SHOT), puddle = shots::call_game(c, ROUTINE_MAKE_PUDDLE, place, 1);
    if (!puddle) return;
    shots::call_method(c, shot::routines(puddle), shots::LAUNCH, puddle, mem_read32(PUDDLE_OF_FIRE));

    const Vector from = shots::vector_at(hole);
    const s32 out_x = shots::apart(from.x, thing::x(one)), out_z = shots::apart(from.z, thing::z(one));
    const s32 share = (s32)(random_number(c) & 0xFF) + shots::ONE / 4;
    const StackRoom room(c, position::SIZE);
    const u32 lands = room.address();
    write_vector(lands, {from.x + (out_x * share >> 12), 0, from.z + (out_z * share >> 12)});
    position::y.set(lands, ground_height(c, lands));
    shots::call_game(c, ROUTINE_MAKE_BOLT, {effects::take_small_effect(c), hole, lands, BOLT_WIDTH, BOLT_LOOK, 1});

    copy_place(shot::place.at(puddle, 0), lands);
    shots::set(shot::velocity, puddle, {0, PACE, 0});
    shot::speed.set(puddle, PACE);
    shot::heading.set(puddle, 1, (s16)shots::ONE);
    shots::call_game(c, ROUTINE_MOVE_BODY, puddle + thing::BODY, puddle + thing::POSITION);
    shot::spares.set(puddle, one);
    lists::start_to_watch(puddle, one);
}

void step_holes(CPU* c, u32 one) {
    constexpr u32 SMOKES_ABOVE = 200, SPITS_ABOVE = 252;   // of 255
    const auto draw = [c] { return random_number(c) & 0xFF; };
    for (u32 i = 0; i < mem_read32(HOLE_COUNT); i++) {
        const StackRoom room(c, position::SIZE);
        const u32 hole = HOLES + i * position::SIZE;
        draw();                                  // the game draws two it does not look at
        draw();
        copy_place(room.address(), hole);        // the effects get a copy
        if (draw() > SMOKES_ABOVE) smoke_from_hole(c, room.address());
        if (draw() > SPITS_ABOVE) spit_fire(c, one, hole);
    }
}

// ---------------------------------------------------------------- a unit beside a beacon
// How far from the beacon's middle there is room for it
s32 room_for(u32 its_body) {
    if (body::shape(its_body) == body::PILLAR) return physics::radius_of(its_body) + 256;
    return std::max(body::box_width(its_body), body::box_depth(its_body)) * 3 / 2;
}

s32 angle_between(CPU* c, u32 from, u32 to) {
    const Vector way = physics::way_between(shots::vector_at(from + thing::POSITION), shots::vector_at(to + thing::POSITION));
    return (s32)shots::call_game(c, ROUTINE_ANGLE_OF, (u32)way.x, (u32)way.z);
}

void show_light(CPU* c, u32 one) {
    constexpr u32 LOOK = 2, SIZE = 2000;
    effects::make_burst_at(effects::take_small_effect(c), LOOK, one + thing::BODY + body::POSITION, SIZE, 0);
}

void put_wheels_under(u32 the_vehicle) {
    const s32 facing = thing::facing(the_vehicle);
    const u32 type = vehicle::type(the_vehicle);
    const Vector place = shots::vector_at(the_vehicle + thing::POSITION);
    for (u32 wheel = 0; wheel < vehicle_type::wheels(type); wheel++) {
        const Vector way = shots::turned_around(shots::vector_at(vehicle_type::wheel_at(type, wheel)), facing);
        write_vector(vehicle::wheel_place(the_vehicle, wheel), {place.x + way.x, place.y + way.y, place.z + way.z});
    }
}

} // namespace

// The game took the level's last groups whether it has so many or not: with fewer it came to a team of the players
u32 team_of_hangar(u32 from_the_end) {
    return team_at(std::max(mem_read32(GROUP_COUNT) - from_the_end, FIRST_GROUP));
}

u32 new_guard(CPU* c, u32 type, u32 group) {
    const u32 guard = shots::call_game(c, ROUTINE_NEW_PLACED_UNIT, type);
    call_own(c, guard, own_routine::NEW_PICTURE);
    shots::call_game(c, ROUTINE_EQUIP, guard);
    const u32 its_mind = guard + unit::MIND, mind_type = unit_type::number(unit::type(guard));
    mind::type.set(its_mind, (u16)mind_type);
    mind::state_row.set(its_mind, mem_read32(STATE_TABLES + 4 * mind_type));
    shots::call_game(c, ROUTINE_SET_TEAM, guard, group);
    return guard;
}

void join_group(CPU* c, u32 guard, u32 group) {
    shots::call_game(c, ROUTINE_ADD_MEMBER, group, guard);
    set_control(c, guard, unit::BY_COMPUTER);
    unit::colour.set(guard, 0);
}

// ENG 80092150 (it)
void begin_hangar(u32 one) {
    constexpr u32 SHUTTER_LETTERS = 7, DOOR_LETTERS = 4;   // of a name, then comes one more and the digit
    mem_write32(HOLE_COUNT, 0);
    mem_write32(HANGAR_AT, one);
    set_flag(scenery::flags, one, scenery::BASE | scenery::HANGAR | scenery::STIFF);
    set_flag(scenery_type::flags, scenery::type(one), scenery_type::UNHARMED);
    for_each_part_called(one, NAME_SHUTTER, SHUTTER_LETTERS, [&](u32 part, u32 number) {
        note_part(scenery::shutter_parts, one, part + mesh_part::NAME + SHUTTER_LETTERS + 1, number);
    });
    for_each_part_called(one, NAME_DOOR, DOOR_LETTERS, [&](u32 part, u32 number) {
        note_part(scenery::door_parts, one, part + mesh_part::NAME + DOOR_LETTERS + 1, number);
    });
    start_moving(one);
}

void becomes_hangar(CPU* c) { begin_hangar(c->r[4]); }

// ENG 8009226C (it): turrets come where its model has places for them, each looking outwards
void mount_turrets(CPU* c) {
    constexpr u32 LETTERS = 13;                  // of the parts' name
    const u32 one = c->r[4];
    const s32 facing = thing::facing(one);
    for_each_part_called(one, NAME_ATTACH_TURRET, LETTERS, [&](u32 part, u32) {
        const u32 its_turret = shots::call_game(c, ROUTINE_NEW_VEHICLE, TURRET, one + thing::POSITION);
        if (!its_turret) return;
        turret::team.set(its_turret, (s16)place_of_team(team_of_hangar(1)));
        const Vector at = shots::get(mesh_part::middle, part);
        const s32 sine = shots::sine(facing), cosine = shots::cosine(facing);
        thing::x.set(its_turret, (s16)(thing::x(its_turret) + ((at.x * cosine - at.z * sine) >> 12)));
        thing::z.set(its_turret, (s16)(thing::z(its_turret) + ((at.x * sine + at.z * cosine) >> 12)));
        thing::y.set(its_turret, (s16)(thing::y(its_turret) + at.y));
        const u32 outwards = (facing + shots::call_game(c, ROUTINE_ANGLE_OF, (u32)at.x, (u32)at.z)) & 0xFFF;
        const u32 angles = its_turret + thing::ANGLES;
        write_vector(angles, {0, (s32)outwards, 0});
        thing::heading.set(its_turret, (u16)outwards);
        shots::call_game(c, ROUTINE_MATRIX_OF_ANGLES, angles, thing::turned.at(its_turret, 0));
    });
}

// ENG 80092978 (it, a turret of it that is a wreck now): with the last one it can be hurt
void leave_hole(CPU* c) {
    const u32 one = c->r[4], wreck = c->r[5], number = mem_read32(HOLE_COUNT);
    if (number >= MOST_HOLES) return;
    copy_place(HOLES + number * position::SIZE, wreck + thing::POSITION);
    mem_write32(HOLE_COUNT, number + 1);
    if (number + 1 == MOST_HOLES) clear_flag(scenery_type::flags, scenery::type(one), scenery_type::UNHARMED);
}

// ENG 80092418 (it), and ENG 800929D4 for its holes
void step_hangar(CPU* c, u32 one) {
    if (life_left(one) < NEARLY_BROKEN && scenery::last_pile(one))
        scenery::last_pile.set(one, (u16)(scenery::last_pile(one) - 1));   // the next pile comes sooner

    bool pile_is_near = false;
    if (scenery::falling_pile(one)) pile_is_near = guide_pile(c, one);
    else order_pile(c, one);
    move_shutter(one, pile_is_near);
    move_door(one, has_pile(c, one));
    if (has_pile(c, one) && scenery::door_open(one) >= DOOR_OPEN) send_out_units(c, one);
    step_holes(c, one);
}

void hangar_steps(CPU* c) { step_hangar(c, c->r[4]); }
void holes_step(CPU* c) { step_holes(c, c->r[4]); }

// ENG 800931C8 (it, a unit): the unit, and what it rides, comes to stand by it, on the side it comes from
void bring_beside(CPU* c) {
    constexpr u16 BLINKS_FOR = 75;
    const u32 one = c->r[4], rider = c->r[5], ridden = unit::vehicle(rider), who = ridden ? ridden : rider;
    const s32 side = angle_between(c, one, who);
    show_light(c, who);
    if (has(one, scenery::BLINKS)) {
        scenery::blink_steps.set(one, BLINKS_FOR);
        start_moving(one);
    }
    const s32 away = room_for(who + thing::BODY);
    thing::x.set(who, (s16)(thing::x(one) + (away * shots::sine(side) >> 12)));
    thing::z.set(who, (s16)(thing::z(one) + (away * shots::cosine(side) >> 12)));
    thing::y.set(who, ground_height(c, who + thing::POSITION));
    if (ridden) {
        copy_place(rider + thing::POSITION, ridden + thing::POSITION);
        shots::call_game(c, ROUTINE_BODY_FOLLOWS, rider);
    }
    shots::call_game(c, ROUTINE_BODY_FOLLOWS, who);

    if (const u32 goal = unit::goal_unit(rider))  // it looks at whom it is after
        write_vector(who + thing::ANGLES, {0, angle_between(c, who, goal), 0});
    if (shots::kind_of_thing(c, who) == KIND_VEHICLE) {
        copy_place(rider + thing::ANGLES, who + thing::ANGLES);
        if (vehicle_type::species(vehicle::type(who)) == vehicle::TRACKS) put_wheels_under(who);
    }
    show_light(c, who);
}

} // namespace scenery_ours

std::vector<u32> unit_types_of_hangar() {
    if (!mem_read32(scenery_ours::HANGAR_AT)) return {};
    return {unit_type::MECH_GATLING, unit_type::MECH_LASER, unit_type::MECH_BOSS};
}

std::vector<u32> vehicles_of_hangar() {
    if (!mem_read32(scenery_ours::HANGAR_AT)) return {};
    return {scenery_ours::TURRET};
}
