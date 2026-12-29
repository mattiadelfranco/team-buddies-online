// vehicles_boss.cpp - the rewrite, family OURS_VEHICLES: vehicle 81, the boss of a mission of the story, a walker with a
// crew: how it begins and ends, how the crew gets in and is thrown out, its leaps, whom it catches, and its legs.
//
// It moves as a hovercraft and has legs that are only drawn, like the walker (vehicles_legs.cpp). While it stands empty it now
// and then draws its crew in from wherever they are; a hard hit, or the end of its life, throws them out again. It leaps on
// a unit to catch it and throws it away after its next leap. In a zone of the mission that heals it gets its life back, and
// only where there is none left can it be ended. Whatever happens to it, the first of its crew says something about that.
//
// Each routine here stands for one of the game's (recomp/vehicles_ours.inc) and leaves the same memory.
#include "game/battle/sounds/battle_sounds.h"
#include "vehicles.h"
#include "game/battle/maths/calculations.h"
#include <algorithm>
#include <cstdlib>

namespace vehicles_ours {
using shots::apart;
using shots::cosine;
using shots::ONE;
using shots::sine;
using shots::StackRoom;
using shots::Vector;
using shots::vector_at;
using shots::write_vector;

namespace {

const u32 BOSS_ROUTINES = ra(0x800C7414u);
const u32 MIDDLE_OF_BODY = ra(0x800C73FCu);       // the way from its place to there, a position
const u32 THROWN_FROM = ra(0x800C7404u);          // the way from its place to whom it throws, before it is turned
const u32 THROWN_BY = ra(0x800C740Cu);            // and how fast that one goes, and where to
const u32 PARTS_THAT_MOVE = ra(0x801198A0u);      // which parts of the legs each move is of, a bit each, u32
const u32 POSES_AT = ra(0x8011A51Cu);             // -> the file of its poses
const u32 UNIT_TYPES = ra(0x80119B00u);           // -> the numbers of each type of unit (unit_type)
const u32 CLOCK = ra(0x800BDF9Cu);                // milliseconds
const u32 SCENERY_LIST = ra(0x800BB40Cu), SCENERY_COUNT = ra(0x800BE000u);   // -> the first of the level's scenery; s16
const u32 HEARD_FROM = ra(0x800BD168u);           // -> a thing where what is said is heard from, 0: from who says it

// what the crew has to say of it: in the battle, not in its record
const u32 SCENERY_LEFT = ra(0x801198CCu);         // s16: how much of the scenery it is about there was a step ago
const u32 HAS_GREETED = ra(0x801198D0u);          // 1: the first words were said
const u32 QUIET_STEPS = ra(0x801198D4u);          // so many steps from now nothing is said of the crew getting in

// ---- the game's routines used here, with what they take
const u32 ROUTINE_MAKE_HOVER = ra(0x800FDAB8u);   // (a record, a number, a place): `make_hover`
const u32 ROUTINE_END_HOVER = ra(0x800FDB08u);    // (a vehicle, 0): `end_hover`
const u32 ROUTINE_LEAVE_BATTLE = ra(0x800F31A8u); // (a vehicle): `leave_battle`
const u32 ROUTINE_FORGET = ra(0x800F30F8u);       // (a vehicle, a thing): `forget`
const u32 ROUTINE_STEP_MOVING = ra(0x800F784Cu);  // (a vehicle): `step_moving`
const u32 ROUTINE_DROP_CRATES = ra(0x800F5808u);  // (a vehicle): `drop_crates`
const u32 ROUTINE_CREW_THROWN_OUT = ra(0x80101328u), ROUTINE_FLING_CREW = ra(0x801015A8u);     // (the boss): these below
const u32 ROUTINE_MEND = ra(0x801028B0u), ROUTINE_STEP_LEAP = ra(0x80102168u), ROUTINE_THROW_CAUGHT = ra(0x80102A50u);
const u32 ROUTINE_CREW_GETS_IN = ra(0x80101124u); // -> whether all are in
const u32 ROUTINE_ANNOUNCE = ra(0x80102ED4u), ROUTINE_STEP_LEGS = ra(0x80101BC4u), ROUTINE_LEAP = ra(0x80101F7Cu);
const u32 ROUTINE_WHO_TELLS = ra(0x80102EF0u), ROUTINE_TELL = ra(0x80102F48u);      // (the boss, a sound)
const u32 ROUTINE_BODY_MIDDLE = ra(0x8007E978u);  // (a body, the way from its thing's place to its middle)
const u32 ROUTINE_BODY_RADIUS = ra(0x80081428u);  // (a body)
const u32 ROUTINE_FIRST_UNIT = ra(0x800E38E8u), ROUTINE_NEXT_UNIT = ra(0x800E3D7Cu);       // of all Buddies, round and round
const u32 ROUTINE_CARRIES = ra(0x800546F8u);      // (a unit): 1 if it carries a crate
const u32 ROUTINE_GRAB = ra(0x8005B35Cu);         // (a unit, another): that is the one it holds up now, 0 none
const u32 ROUTINE_PULL = ra(0x8005E780u);         // (a unit, to where, how hard)
const u32 ROUTINE_GET_IN = ra(0x80057CC0u), ROUTINE_GET_OUT = ra(0x80057D94u);      // (a unit, a vehicle, a seat); (a unit)
const u32 ROUTINE_UNIT_STEP = ra(0x80056AB4u);    // (a unit)
const u32 ROUTINE_CLEAR_MIND = ra(0x800CCED8u);   // (a mind, 1: its paths too)
const u32 ROUTINE_SET_STATE = ra(0x800CCD58u);    // (a mind, a state, how strongly)
const u32 ROUTINE_PAIN = ra(0x800CD910u);         // (a mind): how much it feels now
const u32 ROUTINE_ADD_AMMUNITION = ra(0x80077BD4u); // (a thing, how much)
const u32 ROUTINE_HEAL = ra(0x80075FD0u);         // (a thing, how much life it gets back)
const u32 ROUTINE_ROLL_OVER = ra(0x800787D4u);    // (what rolls, a unit)
const u32 ROUTINE_END_LAUNCH = ra(0x80076970u);   // (a thing): it is no longer on its way through the air, if it was
const u32 ROUTINE_LINK = ra(0x800725A4u), ROUTINE_UNLINK = ra(0x80074B50u); // (a thing, another): it is to hear when that ends
const u32 ROUTINE_FIRST_SENSOR = ra(0x800EBC84u), ROUTINE_NEXT_SENSOR = ra(0x800EBCE8u);   // (where it notes how far it is, a mode)
const u32 ROUTINE_SENSES_TYPE = ra(0x800ECE48u);  // (a sensor, a type of unit): whether it is for that type
const u32 ROUTINE_ZONES_AT = ra(0x800EC824u);     // (a place, where to list them): how many of the rules' zones it is in
const u32 ROUTINE_POSE = ra(0x800ADD90u);         // (a file of poses, a frame, where the parts are, which of them)
const u32 ROUTINE_SCALE = ra(0x800B130Cu);        // (a 3 x 3 matrix, how much of each axis)
const u32 ROUTINE_GROUND_HEIGHT = ra(0x800A91BCu); // (a place): the ground's height there

constexpr u32 CREW = 52;                          // the type of unit its crew is of
constexpr u16 CREW_WAITS = 250;                   // steps until it calls its crew again
// It swells as it begins to draw its crew in, and gets smaller until they jump in from wherever they are: milliseconds
constexpr u32 SWELLS_FROM = 400, ALL_JUMP_IN_AFTER = 2500;

enum Leap : u32 { ON_GROUND = 0, IN_THE_AIR = 1, HAS_LANDED = 2 };   // boss::leaping
constexpr s32 WHOLE_LEAP = 1024;

// What is said, as the numbers of sounds
enum Words : u32 { FIRST_WORDS = 61, CREW_GETS_IN = 62, CREW_IS_OUT = 63, NOTHING_MENDS_IT = 66, IT_IS_GONE = 67, SCENERY_IS_LOST = 68 };
void tell(CPU* c, u32 the_boss, Words words) { call_game(c, ROUTINE_TELL, the_boss, words); }

s32 life_left(u32 the_boss) { return (s16)(vehicle::life(the_boss) - thing::hurt(the_boss)); }
u32 now() { return mem_read32(CLOCK); }
// for how long it has drawn its crew in
u32 drawing_for(u32 the_boss) { return now() - boss::draws_since(the_boss); }

u32 body_of(u32 one) { return one + thing::BODY; }
void set_shape(u32 the_unit, u32 shape) { body::shape.set(body_of(the_unit), shape); }

// Its crew: all units but those a player steers
template <class Do> void each_of_crew(CPU* c, Do&& what) {
    const u32 first = call_game(c, ROUTINE_FIRST_UNIT);
    u32 one = first;
    do {
        if (unit::control(one) != unit::BY_PLAYER) what(one);
        one = call_game(c, ROUTINE_NEXT_UNIT, one);
    } while (one != first);
}

// The computer makes up its mind again
void think_again(CPU* c, u32 the_unit) {
    constexpr u32 FIRST_STATE = 0, HOW_STRONGLY = 75;
    const u32 its_mind = the_unit + unit::MIND;
    call_game(c, ROUTINE_CLEAR_MIND, its_mind, 1);
    call_game(c, ROUTINE_SET_STATE, its_mind, FIRST_STATE, HOW_STRONGLY);
}

// The crew flies off in a circle, each a ninth of a round from the one before
void fling(u32 the_unit, u32 which, s32 speed) {
    constexpr u32 NINTH = 455;
    constexpr s32 UPWARDS = -500;
    const s32 angle = (s32)(which * NINTH);
    unit::thrown_y.set(the_unit, (u16)UPWARDS);
    unit::thrown_x.set(the_unit, (u16)(sine(angle) * speed >> 12));
    unit::thrown_z.set(the_unit, (u16)(cosine(angle) * speed >> 12));
}

// ---------------------------------------------------------------- whom it has caught
void catch_prey(u32 the_boss) {
    const u32 prey = boss::prey(the_boss);
    boss::caught.set(the_boss, prey);
    shots::clear_flag(unit::body_flags, prey, unit::SHOWN);
    shots::set_flag(unit::body_flags, prey, unit::SPUN);
}

void lose_prey(CPU* c, u32 the_boss) {
    if (!boss::prey(the_boss)) return;
    call_game(c, ROUTINE_UNLINK, the_boss, boss::prey(the_boss));
    boss::prey.set(the_boss, 0);
}

bool is_over(u32 the_boss, u32 prey) { return body::y(body_of(the_boss)) < thing::y(prey); }     // up is negative

// ---------------------------------------------------------------- the parts of step_leap()
void land(CPU* c, u32 the_boss) {
    constexpr u32 FALLS_BY = 100;
    boss::leaping.set(the_boss, HAS_LANDED);
    if (vehicle::wheels_down(the_boss)) {
        shots::clear_flag(vehicle::body_flags, the_boss, unit::IN_AIR);
        const u32 prey = boss::prey(the_boss);
        if (!prey || !is_over(the_boss, prey)) return lose_prey(c, the_boss);
        catch_prey(the_boss);                    // it still hears when that one ends
        boss::prey.set(the_boss, 0);
        return;
    }
    // not yet: all the points it stands on but the first go down
    for (u32 wheel = 1; wheel < vehicle::wheels(the_boss); wheel++) {
        const u32 place = vehicle::wheel_place(the_boss, wheel), height = place + 2;
        mem_write16(height, (u16)(mem_read16(height) + FALLS_BY));
        const s32 ground = (s32)call_game(c, ROUTINE_GROUND_HEIGHT, place);
        if ((s16)mem_read16(height) >= ground) mem_write16(height, (u16)call_game(c, ROUTINE_GROUND_HEIGHT, place));
    }
    vehicle::moves.set(the_boss, vehicle::JUST_WOKEN);
}

// Between two places, and high above both in the middle of the leap
Vector place_in_leap(const Vector& from, const Vector& to, s32 done, s32 height) {
    constexpr s32 RISES_UNTIL = WHOLE_LEAP / 4, FALLS_FROM = WHOLE_LEAP - RISES_UNTIL;
    const s32 left = WHOLE_LEAP - done;
    const auto between = [&](s32 a, s32 b) { return (s16)((a * left + b * done) / WHOLE_LEAP); };
    // the height takes the shares twice, so it is nearer to 0 half way
    const s32 y = (from.y * left / WHOLE_LEAP * left + to.y * done / WHOLE_LEAP * done) / WHOLE_LEAP;
    const s32 above = done < RISES_UNTIL ? (s32)((u32)(done * height) >> 8) : done < FALLS_FROM ? height : (s32)((u32)(left * height) >> 8);
    return {between(from.x, to.x), (s16)(y - above), between(from.z, to.z)};
}

// Its wheels where they are under it, all as high as the highest of them has to be to stay over the ground.
// `place` is then as high as they are
void put_wheels(CPU* c, u32 the_boss, u32 place) {
    constexpr s32 NONE = 0x7FFFFFFF;
    const u32 type = vehicle::type(the_boss), wheels = vehicle_type::wheels(type);
    const Vector middle = vector_at(place);
    s32 highest = NONE;
    for (u32 wheel = 0; wheel < wheels; wheel++) {
        const u32 its_place = vehicle::wheel_place(the_boss, wheel);
        write_vector(its_place, shots::turned(vehicle::turn, the_boss, vector_at(vehicle_type::wheel_at(type, wheel)), middle));
        if ((s32)call_game(c, ROUTINE_GROUND_HEIGHT, its_place) >= vector_at(its_place).y) continue;
        const s16 ground = (s16)call_game(c, ROUTINE_GROUND_HEIGHT, its_place);
        mem_write16(its_place + 2, (u16)ground);
        highest = std::min<s32>(highest, ground);
    }
    if (highest == NONE) return;
    for (u32 wheel = 0; wheel < wheels; wheel++) mem_write16(vehicle::wheel_place(the_boss, wheel) + 2, (u16)highest);
    mem_write16(place + 2, (u16)highest);
}

// Its axes, turned a little in each step, become square to each other again
void square_up_turn(u32 the_boss) {
    constexpr u32 ROW_BYTES = 6;
    const u32 its_turn = vehicle::turn.at(the_boss, 0);
    const maths::Matrix turn = {{vector_at(its_turn), vector_at(its_turn + ROW_BYTES), vector_at(its_turn + 2 * ROW_BYTES)}};
    const maths::Matrix squared = maths::squared_up(turn);
    for (u32 i = 0; i < 3; i++) write_vector(its_turn + i * ROW_BYTES, squared.rows[i]);
}

void fly_on(CPU* c, u32 the_boss) {
    constexpr s32 LOWEST_LEAP = 4096, HIGHEST_LEAP = 8192, CEILING = -4480, OVER_GROUND = 64;
    const s32 done = std::min<s32>((s16)(boss::leap_done(the_boss) + boss::leap_step(the_boss)), WHOLE_LEAP);
    boss::leap_done.set(the_boss, (s16)done);
    const Vector from = shots::get(boss::leaps_from, the_boss), to = shots::get(boss::leaps_to, the_boss);
    const s32 height = std::clamp(std::max(std::abs(from.x - to.x), std::abs(from.z - to.z)), LOWEST_LEAP, HIGHEST_LEAP);
    const u32 prey = boss::prey(the_boss);           // it lands where that one is by now
    const StackRoom room(c, position::SIZE);
    const u32 place = room.address();
    clear_position(place);
    write_vector(place, place_in_leap(from, prey ? vector_at(prey + unit::POSITION) : to, done, height));
    mem_write16(place + 2, (u16)std::max<s32>(vector_at(place).y, CEILING));
    if (vector_at(place).y >= (s32)call_game(c, ROUTINE_GROUND_HEIGHT, place))
        mem_write16(place + 2, (u16)(call_game(c, ROUTINE_GROUND_HEIGHT, place) - OVER_GROUND));
    square_up_turn(the_boss);
    put_wheels(c, the_boss, place);
    copy_place(the_boss + vehicle::POSITION, place);
    copy_place(vehicle::middle.at(the_boss, 0), place);
    vehicle::moves.set(the_boss, vehicle::JUST_WOKEN);
}

// Its next leap begins where it is; whom it was after gets caught without one when it is close by
void stay_on_ground(CPU* c, u32 the_boss) {
    copy_place(boss::leaps_from.at(the_boss, 0), the_boss + vehicle::POSITION);
    const u32 prey = boss::prey(the_boss), its_body = body_of(the_boss);
    if (!prey) return;
    const s32 x = apart(thing::x(prey), body::x(its_body)), z = apart(thing::z(prey), body::z(its_body));
    const s32 radius = (s32)call_game(c, ROUTINE_BODY_RADIUS, its_body);
    if (x * x + z * z < radius * radius && is_over(the_boss, prey)) catch_prey(the_boss);
    lose_prey(c, the_boss);
}

// ---------------------------------------------------------------- the parts of mend()
// Whether the mission still has a zone that heals its crew
bool is_there_a_healing_zone(CPU* c) {
    const StackRoom room(c, 4);
    const u32 at = room.address();
    for (u32 one = call_game(c, ROUTINE_FIRST_SENSOR, at, sensor::HEALTH_ZONE); one; one = call_game(c, ROUTINE_NEXT_SENSOR, at, sensor::HEALTH_ZONE))
        if (call_game(c, ROUTINE_SENSES_TYPE, one, CREW)) return sensor::on(one) != 0;       // the first one decides
    return false;
}

// The first that it stands in, 0 none
u32 healing_zone_here(CPU* c, u32 the_boss) {
    const StackRoom room(c, 2 * 4);              // the list goes on in the port's own place (mode_limits.inc)
    const u32 count = call_game(c, ROUTINE_ZONES_AT, the_boss + vehicle::POSITION, room.address());
    for (u32 i = 0; i < count; i++) {
        const u32 one = mem_read32(zone_here_place(room.address(), 4 * i));
        if (sensor::mode(one) == sensor::HEALTH_ZONE && call_game(c, ROUTINE_SENSES_TYPE, one, CREW)) return one;
    }
    return 0;
}

// ---------------------------------------------------------------- the parts of step_boss()
// The chargers of the mission: a word is said about each that is lost
void watch_scenery(CPU* c, u32 the_boss) {
    const s32 count = (s16)mem_read16(SCENERY_COUNT);
    s32 left = 0;
    for (s32 i = 0; i < count; i++) {
        const u32 one = mem_read32(SCENERY_LIST) + (u32)i * scenery::SIZE;
        left += (scenery::flags(one) & scenery::CHARGER) && watcher::number(one) != watcher::NO_NUMBER;
    }
    if (left && left < (s16)mem_read16(SCENERY_LEFT)) tell(c, the_boss, SCENERY_IS_LOST);
    mem_write16(SCENERY_LEFT, (u16)left);
}

void say_first_words(CPU* c, u32 the_boss) {
    if (mem_read32(HAS_GREETED)) return;
    tell(c, the_boss, FIRST_WORDS);
    mem_write32(HAS_GREETED, 1);
}

// out of life: it blows up in a while, if nothing can mend it, and its crew is out at once
void lose_its_life(CPU* c, u32 the_boss) {
    constexpr u16 SMOKES_FOR = 75;
    if (!boss::can_be_mended(the_boss) && !(vehicle::flags(the_boss) & vehicle::TIMED)) {
        vehicle::flags.set(the_boss, vehicle::flags(the_boss) | vehicle::TIMED);
        vehicle::time_left.set(the_boss, SMOKES_FOR);
    }
    if (boss::has_crew(the_boss)) call_game(c, ROUTINE_CREW_THROWN_OUT, the_boss);
}

void throw_crew_out_in_pain(CPU* c, u32 the_boss) {
    constexpr s32 TOO_MUCH_PAIN = 51;
    const u32 driver = vehicle::driver(the_boss);
    if (!boss::has_crew(the_boss) || !driver) return;
    if ((s32)call_game(c, ROUTINE_PAIN, driver + unit::MIND) >= TOO_MUCH_PAIN) call_game(c, ROUTINE_CREW_THROWN_OUT, the_boss);
}

// Empty, it waits; then says that it wants its crew back, and draws them in until all are there
void call_crew(CPU* c, u32 the_boss) {
    if (boss::has_crew(the_boss) || vehicle::flags(the_boss) & vehicle::TIMED) return;
    const s16 waits = boss::crew_waits(the_boss);
    if (waits < 0) {
        if (call_game(c, ROUTINE_CREW_GETS_IN, the_boss)) boss::crew_waits.set(the_boss, CREW_WAITS);
        return;
    }
    if (waits == 0) {
        call_game(c, ROUTINE_ANNOUNCE, the_boss);
        boss::draws_since.set(the_boss, now());
    }
    boss::crew_waits.set(the_boss, waits - 1);
}

// ---------------------------------------------------------------- the parts of steer_legs()
bool throws(u32 the_boss) { return LEGS_OF_BOSS.moves(the_boss, walker::KICKING_LEG) == walker::KICK_3; }

void begin_to_throw(u32 the_boss) {
    if (boss::caught(the_boss) && boss::leaping(the_boss) == ON_GROUND && !boss::goes_for_prey(the_boss))
        LEGS_OF_BOSS.begin(the_boss, walker::KICKING_LEG, walker::KICK_3, STANDS_AGAIN, FORWARDS);
}

// ---------------------------------------------------------------- the parts of step_legs_of_boss()
u32 poses_of(u32 the_boss) { return the_boss + boss::LEG_FRAMES; }

// its first part looks where its own weapons do
void turn_to_goal(u32 the_boss) {
    const u32 poses = poses_of(the_boss);
    for (u32 axis = 0; axis < 3; axis++) {
        const auto number = [&](u32 row) { return bone::turn.at(poses, 3 * row + axis); };
        const Vector v = {(s16)mem_read16(number(0)), (s16)mem_read16(number(1)), (s16)mem_read16(number(2))};
        const Vector turned = shots::turned_around(v, vehicle::weapon_facing(the_boss));
        mem_write16(number(0), (u16)turned.x);
        mem_write16(number(1), (u16)turned.y);
        mem_write16(number(2), (u16)turned.z);
    }
}

void swell(CPU* c, u32 the_boss) {
    if (boss::has_crew(the_boss) || boss::crew_waits(the_boss) > 0) return;
    const u32 since = drawing_for(the_boss);
    if (since <= SWELLS_FROM) return;
    const StackRoom room(c, position::SIZE);
    const s32 wide = (s32)(ALL_JUMP_IN_AFTER - since) * 4 + ONE;
    write_vector(room.address(), {wide, ONE, wide});
    call_game(c, ROUTINE_SCALE, poses_of(the_boss), room.address());
}

}  // namespace

// ------------------------------------------------------------------ how it begins and ends
// GAME 80100E68. in: the record, its number, a place. out: the record
u32 make_boss(CPU* c) {
    constexpr u16 RADIUS = 356, HEIGHT = 1024, QUIET_FOR = 300;
    constexpr u32 DRAWS_THEM_IN = 0;             // the number of its third weapon
    const u32 the_boss = c->r[4], its_body = body_of(the_boss);
    call_game(c, ROUTINE_MAKE_HOVER, the_boss, c->r[5], c->r[6]);
    vehicle::routines.set(the_boss, BOSS_ROUTINES);
    for (const walker::Part part : {walker::LEGS, walker::KICKING_LEG}) LEGS_OF_BOSS.moves.set(the_boss, part, walker::STANDS);
    make_round(its_body, body::PILLAR, RADIUS);
    body::pillar_height.set(its_body, HEIGHT);
    call_game(c, ROUTINE_BODY_MIDDLE, its_body, MIDDLE_OF_BODY);
    LEGS_OF_BOSS.begin(the_boss, walker::LEGS, walker::CROUCHES, GOES_ON, FORWARDS);
    set_grip(the_boss, {ONE, ONE, NEVER_SLIDES, NEVER_SLIDES});
    boss::flung_steps.set(the_boss, -1);
    boss::crew_waits.set(the_boss, 1);
    boss::can_be_mended.set(the_boss, 1);
    for (const Field<u32>& nothing_yet : {boss::has_crew, boss::is_mended, boss::goes_for_prey, boss::caught, boss::prey, boss::leaping})
        nothing_yet.set(the_boss, 0);
    boss::life_store.set(the_boss, 0);
    boss::leap_done.set(the_boss, 0);
    for (u32 seat = 0; seat < vehicle_type::seats(vehicle::type(the_boss)); seat++) vehicle::seats.set(the_boss, seat, 0);
    mem_write32(BOSS_WEAPON_AT, new_weapon(c, the_boss, DRAWS_THEM_IN));
    mem_write32(QUIET_STEPS, QUIET_FOR);
    return the_boss;
}

// GAME 80101030 (END). in: the vehicle, shots::FREE_ITS_PLACE or 0
void end_boss(CPU* c) {
    const u32 the_boss = c->r[4];
    vehicle::routines.set(the_boss, BOSS_ROUTINES);
    if (const u32 teller = call_game(c, ROUTINE_WHO_TELLS, the_boss))
        if (unit::said(teller)) sounds::stop(unit::said(teller));
    tell(c, the_boss, IT_IS_GONE);
    if (const u32 caught = boss::caught(the_boss)) {
        call_game(c, ROUTINE_ROLL_OVER, the_boss, caught);
        shots::clear_flag(unit::body_flags, caught, unit::IN_AIR | unit::SPUN);
        call_game(c, ROUTINE_END_LAUNCH, caught);
        shots::set_flag(unit::body_flags, caught, unit::SHOWN);
    }
    call_game(c, ROUTINE_LEAVE_BATTLE, the_boss);
    end_as(c, BOSS_ROUTINES, ROUTINE_END_HOVER);
}

// GAME 80101F34 (FORGET). in: the vehicle, a thing that is no more
void boss_forgets(CPU* c) {
    const u32 the_boss = c->r[4], gone = c->r[5];
    if (boss::caught(the_boss) == gone) boss::caught.set(the_boss, 0);
    if (boss::prey(the_boss) == gone) boss::prey.set(the_boss, 0);
    call_game(c, ROUTINE_FORGET, the_boss, gone);
}

// ------------------------------------------------------------------ its step
// GAME 80101688 (STEP). in: the vehicle. out: 0 when it is no more
u32 step_boss(CPU* c) {
    const u32 the_boss = c->r[4];
    mem_write32(QUIET_STEPS, (u32)std::max((s32)mem_read32(QUIET_STEPS) - 1, 0));
    watch_scenery(c, the_boss);
    say_first_words(c, the_boss);
    if (life_left(the_boss) <= 0) lose_its_life(c, the_boss);
    call_game(c, ROUTINE_MEND, the_boss);
    call_game(c, ROUTINE_STEP_LEAP, the_boss);
    call_game(c, ROUTINE_THROW_CAUGHT, the_boss);
    throw_crew_out_in_pain(c, the_boss);
    const u32 goes_on = call_game(c, ROUTINE_STEP_MOVING, the_boss);
    call_crew(c, the_boss);
    if (boss::flung_steps(the_boss) > 0) {
        boss::flung_steps.set(the_boss, boss::flung_steps(the_boss) - 1);
        call_game(c, ROUTINE_FLING_CREW, the_boss);
    }
    return goes_on;
}

// GAME 801028B0: in a zone that heals it gets its life back, a point for each 64 of the zone's strength. in: the vehicle
void mend(CPU* c) {
    constexpr u32 KEPT_ALIVE_WITH = 9, FOR_A_POINT = 64;
    const u32 the_boss = c->r[4];
    if (!boss::can_be_mended(the_boss)) return;
    if (life_left(the_boss) <= 0) call_game(c, ROUTINE_HEAL, the_boss, KEPT_ALIVE_WITH);
    u32 its_zone = 0;
    if (is_there_a_healing_zone(c)) {
        its_zone = healing_zone_here(c, the_boss);
    } else {
        tell(c, the_boss, NOTHING_MENDS_IT);
        boss::can_be_mended.set(the_boss, 0);
    }
    boss::is_mended.set(the_boss, its_zone != 0);
    if (!its_zone) return;
    s32 store = (s32)(boss::life_store(the_boss) + sensor::strength(its_zone));
    for (; store > (s32)FOR_A_POINT; store -= FOR_A_POINT) call_game(c, ROUTINE_HEAL, the_boss, 1);
    boss::life_store.set(the_boss, (u32)store);
}

// ------------------------------------------------------------------ its crew
// GAME 80101124: every unit of the computer's is drawn to a seat of it, and gets in there when it is near enough or has
// taken too long. in: the vehicle. out: whether all of them were in it
u32 crew_gets_in(CPU* c) {
    constexpr s32 NEAR = 512;
    const u32 the_boss = c->r[4], since = drawing_for(the_boss);
    u32 seat = 0;
    boss::has_crew.set(the_boss, 1);
    each_of_crew(c, [&](u32 one) {
        set_shape(one, body::NONE);
        if (call_game(c, ROUTINE_CARRIES, one)) shots::set_flag(crate::flags, unit::carries(one), crate::OVER | crate::WITH_A_BANG);
        if (unit::grabbed(one)) call_game(c, ROUTINE_GRAB, one, 0);
        const u32 its_seat = seat++, place = vehicle::seat_place(the_boss, its_seat);
        if (unit::vehicle(one)) return;
        call_game(c, ROUTINE_PULL, one, place, since * 4);
        const Vector to = vector_at(place), from = vector_at(one + unit::POSITION);
        const s32 x = apart(to.x, from.x), y = apart(to.y, from.y), z = apart(to.z, from.z);
        if ((u32)(x * x + y * y + z * z) < (u32)(NEAR * NEAR) || since > ALL_JUMP_IN_AFTER) {
            call_game(c, ROUTINE_GET_IN, one, the_boss, its_seat);
            shots::clear_flag(unit::body_flags, one, unit::SHOWN);
            think_again(c, one);
        }
        boss::has_crew.set(the_boss, 0);
    });
    if (!mem_read32(QUIET_STEPS)) tell(c, the_boss, CREW_GETS_IN);
    return boss::has_crew(the_boss);
}

// GAME 80101328: its crew is thrown out, unless it has caught someone or is after someone. When nothing can mend it any
// more they burn, with nothing to shoot. in: the vehicle
void throw_crew_out(CPU* c) {
    constexpr s32 SHARES = 9, SPEED = 1000;
    constexpr u16 FLIES_FOR = 12, GETS_BACK_IN_AFTER = 300;
    constexpr u32 AMMUNITION = 500, ON_FIRE = 75 * 64;
    const u32 the_boss = c->r[4], type_of_crew = mem_read32(UNIT_TYPES + 4 * CREW);
    const s32 share = life_left(the_boss) / SHARES;
    const bool is_last = share <= 0 && !boss::can_be_mended(the_boss);
    if (is_last) unit_type::warmth_kept.set(type_of_crew, 0);
    const s16 hurt = (s16)std::max<s32>(share, unit_type::life(type_of_crew));
    if (boss::caught(the_boss) || boss::prey(the_boss)) return;
    if (boss::has_crew(the_boss)) {
        boss::flung_steps.set(the_boss, FLIES_FOR);
        boss::crew_waits.set(the_boss, GETS_BACK_IN_AFTER);
    }
    call_game(c, ROUTINE_DROP_CRATES, the_boss);
    for (u32 seat = 0; seat < vehicle_type::seats(vehicle::type(the_boss)); seat++) {
        const u32 one = vehicle::seats(the_boss, seat);
        if (!one) continue;
        unit::hurt.set(one, hurt);
        call_game(c, ROUTINE_ADD_AMMUNITION, one, AMMUNITION);
        if (is_last) {
            unit::warmth.set(one, ON_FIRE);
            call_method(c, one, USES_AMMO, unit::ammo(one));
        }
        shots::set_flag(unit::body_flags, one, unit::SHOWN);
        think_again(c, one);
        call_game(c, ROUTINE_GET_OUT, one);
        set_shape(one, body::NONE);              // nothing stops it on its way
        fling(one, seat, SPEED);
    }
    tell(c, the_boss, CREW_IS_OUT);
    boss::has_crew.set(the_boss, 0);
}

// GAME 801015A8: the crew flies on, twice as fast; at the end of the way each can bump into things again. in: the vehicle
void fling_crew(CPU* c) {
    constexpr s32 SPEED = 2000;
    const u32 the_boss = c->r[4];
    u32 which = 0;
    each_of_crew(c, [&](u32 one) {
        if (!boss::flung_steps(the_boss)) set_shape(one, body::PILLAR);
        fling(one, which++, SPEED);
    });
}

// ------------------------------------------------------------------ its leaps
// GAME 80101F7C: a leap begins, unless it is in one or too near for one. in: the vehicle, the place to leap to
void leap(CPU* c) {
    constexpr s32 SHORTEST = 1024, STEP = 25, HIGHER = 768;
    const u32 the_boss = c->r[4], to = c->r[5], goal = boss::leaps_to.at(the_boss, 0);
    if (boss::leaping(the_boss) == IN_THE_AIR) return;
    copy_place(goal, to);
    copy_place(boss::leaps_from.at(the_boss, 0), the_boss + vehicle::POSITION);
    if ((s32)call_game(c, ROUTINE_GROUND_HEIGHT, goal) < vector_at(to).y)
        mem_write16(goal + 2, (u16)call_game(c, ROUTINE_GROUND_HEIGHT, goal));
    const s32 x = (s16)(boss::leaps_to(the_boss, 0) - thing::x(the_boss)), z = (s16)(boss::leaps_to(the_boss, 2) - thing::z(the_boss));
    if (maths::square_root(x * x + z * z) < SHORTEST) {
        boss::leaping.set(the_boss, HAS_LANDED);
        return;
    }
    boss::leap_done.set(the_boss, 0);
    boss::leap_step.set(the_boss, STEP);
    boss::leaps_to.set(the_boss, 1, (s16)(boss::leaps_to(the_boss, 1) - HIGHER));
    boss::leaping.set(the_boss, IN_THE_AIR);
    shots::set_flag(vehicle::body_flags, the_boss, unit::IN_AIR);
    lose_prey(c, the_boss);
    boss::goes_for_prey.set(the_boss, 0);
}

// GAME 801020FC: a leap at a unit, to catch it. in: the vehicle, the unit
void leap_at_unit(CPU* c) {
    const u32 the_boss = c->r[4], prey = c->r[5];
    if (boss::prey(the_boss) || boss::leaping(the_boss) == IN_THE_AIR) return;
    call_game(c, ROUTINE_LEAP, the_boss, prey + unit::POSITION);
    call_game(c, ROUTINE_LINK, the_boss, prey);
    boss::prey.set(the_boss, prey);
    boss::goes_for_prey.set(the_boss, 1);
}

// GAME 80102168: one step of its leap. in: the vehicle
void step_leap(CPU* c) {
    const u32 the_boss = c->r[4];
    if (boss::leaping(the_boss) == HAS_LANDED) {
        boss::leaping.set(the_boss, ON_GROUND);
        boss::leap_done.set(the_boss, 0);
    }
    if (boss::leaping(the_boss) != IN_THE_AIR) return stay_on_ground(c, the_boss);
    const u32 prey = boss::prey(the_boss);
    if (prey && unit::effect_flags(prey) & unit::TELEPORTS) lose_prey(c, the_boss);
    if (std::abs((s32)boss::leap_done(the_boss)) >= WHOLE_LEAP) land(c, the_boss);
    else fly_on(c, the_boss);
}

// GAME 80102A50: whom it has caught goes where it goes, and flies off at the end of the move that throws. in: the vehicle
void throw_caught(CPU* c) {
    const u32 the_boss = c->r[4], caught = boss::caught(the_boss);
    if (!caught) return;
    shots::set_flag(unit::body_flags, caught, unit::IN_AIR);
    copy_place(caught + unit::POSITION, the_boss + vehicle::POSITION);
    if (boss::leaping(the_boss) != ON_GROUND || !throws(the_boss) || !LEGS_OF_BOSS.is_at_end(the_boss, walker::KICKING_LEG)) return;
    const auto in_world = [the_boss](u32 way, const Vector& from) { return shots::turned(vehicle::turn, the_boss, vector_at(way), from); };
    write_vector(caught + unit::POSITION, in_world(THROWN_FROM, vector_at(the_boss + vehicle::POSITION)));
    shots::clear_flag(unit::body_flags, caught, unit::SPUN);
    call_game(c, ROUTINE_END_LAUNCH, caught);
    shots::set_flag(unit::body_flags, caught, unit::SHOWN);
    shots::clear_flag(unit::body_flags, caught, unit::IN_AIR);
    call_game(c, ROUTINE_ROLL_OVER, the_boss, caught);
    write_vector(unit::thrown_x.at(caught), in_world(THROWN_BY, {0, 0, 0}));
    call_game(c, ROUTINE_UNIT_STEP, caught);
    call_game(c, ROUTINE_UNLINK, the_boss, caught);
    boss::caught.set(the_boss, 0);
}

// ------------------------------------------------------------------ its legs
// GAME 80101B30. in: the vehicle, the move (walker::Move), which part does it (walker::Part), whether it goes on at its end;
// on the stack, whether it goes forwards
void begin_move_of_boss(CPU* c) {
    LEGS_OF_BOSS.begin(c->r[4], (walker::Part)(c->r[6] & 0xFFFF), c->r[5], (AtTheEnd)c->r[7], (Direction)mem_read32(c->r[29] + 16));
}

// GAME 801018E8 (PLACE_PARTS): what its legs do, by themselves or as its driver wants. in: the vehicle
void move_legs_of_boss(CPU* c) {
    const u32 the_boss = c->r[4];
    LEGS_OF_BOSS.sound_of_steps(the_boss);
    if (vehicle::driver(the_boss) && !throws(the_boss)) {
        begin_to_throw(the_boss);
        LEGS_OF_BOSS.move_as_driven(the_boss);
    } else {
        LEGS_OF_BOSS.crouch(the_boss);
    }
    call_game(c, ROUTINE_STEP_LEGS, the_boss);
}

// GAME 80101BC4: a frame on, and its legs as they are in it. in: the vehicle
void step_legs_of_boss(CPU* c) {
    const u32 the_boss = c->r[4];
    for (const walker::Part part : {walker::LEGS, walker::KICKING_LEG}) {
        const u32 move = LEGS_OF_BOSS.moves(the_boss, part);
        LEGS_OF_BOSS.step(the_boss, part);
        if (part == walker::KICKING_LEG && move == walker::STANDS) continue;     // that leg does as the other move has it
        call_game(c, ROUTINE_POSE, mem_read32(POSES_AT), LEGS_OF_BOSS.frame(the_boss, part), poses_of(the_boss), mem_read32(PARTS_THAT_MOVE + 4 * move));
    }
    const u32 driver = vehicle::driver(the_boss);
    if (driver && unit::goal_unit(driver)) turn_to_goal(the_boss);
    swell(c, the_boss);
}

// ------------------------------------------------------------------ what is told of it
// GAME 80102ED4: a text on the screen says that it wants its crew
void announce(CPU*) {
    constexpr u32 ITS_TEXT = 940;
    const u32 MESSAGE = ra(0x800C049Cu);         // the text on the screen
    mem_write32(MESSAGE, text_of_level(ITS_TEXT));
}

// GAME 80102EF0: the first Buddy that no player steers, 0 none
u32 who_tells(CPU* c) {
    const u32 first = call_game(c, ROUTINE_FIRST_UNIT);
    u32 one = first;
    do {
        if (unit::control(one) != unit::BY_PLAYER) return one;
        one = call_game(c, ROUTINE_NEXT_UNIT, one);
    } while (one != first);
    return 0;
}

// GAME 80102F48: that unit says something. in: the vehicle, a sound's number
void tell_of_boss(CPU* c) {
    constexpr u32 LOUDEST = 4095, FROM_THERE = 4096;
    const u32 words = (u32)(s32)(s16)c->r[5], teller = call_game(c, ROUTINE_WHO_TELLS, c->r[4]), from = mem_read32(HEARD_FROM);
    if (!teller) return;
    if (from) call_method(c, teller, SAY, words, FROM_THERE, from + thing::POSITION);
    else call_method(c, teller, SAY, words, LOUDEST, 0);
}

}  // namespace vehicles_ours
