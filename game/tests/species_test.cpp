// species_test.cpp - test harness: the cases on which the routines of species_*.cpp are compared with the game's own
// (routine_test.h). Each takes a unit of the battle that is of the right sort, makes it one of the species that has the
// routine, and draws at random what that reads. Animals are only on the levels that have some.
#include "game/battle/buddies/species_routines.h"
#include "game/battle/physics/physics.h"
#include "game/recompiled/region.h"
#include "routine_test.h"
#include "game/battle/buddies/species.h"
#include <algorithm>
#include <cstring>

namespace {

using namespace species;

constexpr u32 QUADRUPED = ra(0x800527F4u), KICKER = ra(0x80052914u), PACK_ANIMAL = ra(0x80052A34u);
constexpr u32 BIPED = ra(0x80052F0Cu), PUNCHER = ra(0x80052C94u), CAREFUL_PUNCHER = ra(0x80052B5Cu);
constexpr u32 HOUSE_ANIMAL = ra(0x80052DCCu), FIGHTER = ra(0x80053044u);
constexpr u32 CYBORG = ra(0x80052084u), NINJA = ra(0x800521ACu), MEDIC = ra(0x800522D4u);
constexpr u32 SNEAK = ra(0x800523FCu), SUPERBUDDY = ra(0x80052524u), GHOST = ra(0x8005264Cu);

const u32 RANDOM_SEED = ra(0x80013EE0u);
const u32 SETUP = ra(0x8004B394u), END_FLAGS = ra(0x800BDF7Cu), LIST_OF_SHOTS = ra(0x801198F8u);
constexpr u32 A_TURN = 4096;

// ---------------------------------------------------------------- the things of the battle
std::vector<u32> things_of(u32 kind) {
    std::vector<u32> things;
    for (u32 i = 0; i < MAP_NS; i++)
        for (u32 one = sector::first(physics::sector_numbered(i), kind); one; one = thing::next_in_sector(one)) things.push_back(one);
    return things;
}

enum Legs { NO_ANIMAL, TWO, FOUR };
Legs legs_of(u32 one) {
    const u32 table = unit::routines(one);
    if (table == QUADRUPED || table == KICKER || table == PACK_ANIMAL) return FOUR;
    for (const u32 of_two : {BIPED, PUNCHER, CAREFUL_PUNCHER, HOUSE_ANIMAL, FIGHTER})
        if (table == of_two) return TWO;
    return NO_ANIMAL;
}

std::vector<u32> units_on(Legs legs) {
    std::vector<u32> units;
    for (const u32 one : things_of(KIND_UNIT))
        if (legs_of(one) == legs) units.push_back(one);
    return units;
}

template <class T> void set(RoutineCase& test, const Field<T>& field, u32 record, s32 value) {
    if constexpr (sizeof(T) == 4) test.set32(record + field.offset, (u32)value);
    else if constexpr (sizeof(T) == 2) test.set16(record + field.offset, (u32)value);
    else {                                           // the byte beside it stays
        const u32 word = (record + field.offset) & ~1u, shift = (record + field.offset) & 1 ? 8 : 0;
        test.set16(word, (mem_read16(word) & ~(0xFFu << shift)) | ((u32)value & 0xFF) << shift);
    }
}

// Some of these bits, the others as they are
u32 with_some(RoutineCase& test, u32 value, u32 percent, std::initializer_list<u32> bits) {
    for (const u32 bit : bits)
        if (test.chance(percent)) value ^= bit;
    return value;
}

void set_place(RoutineCase& test, u32 one, s32 x, s32 y, s32 z) {
    const u32 its_body = one + thing::BODY;
    set(test, body::front_x, its_body, body::front_x(its_body) + x - thing::x(one));
    set(test, body::front_z, its_body, body::front_z(its_body) + z - thing::z(one));
    set(test, thing::x, one, x);
    set(test, thing::y, one, y);
    set(test, thing::z, one, z);
    set(test, body::x, its_body, x + (s16)mem_read16(its_body + body::OFFSET));
    set(test, body::y, its_body, y + (s16)mem_read16(its_body + body::OFFSET + 2));
    set(test, body::z, its_body, z + (s16)mem_read16(its_body + body::OFFSET + 4));
}

u32 any_clip(RoutineCase& test, u32 moves) {
    u32 one = moveset::chain(moves, test.random(moveset::CATEGORIES));
    for (u32 further = test.random(4); one && further; further--) one = clip::next(one);
    return one;
}

// The game's next random number is this one, but for its highest bits
void next_random(RoutineCase& test, u32 number) {
    constexpr u32 ADDED = 12345, UNDOES_ITS_FACTOR = 0xEEB9EB65;     // of the game's formula
    test.set32(RANDOM_SEED, ((number << 16) - ADDED) * UNDOES_ITS_FACTOR);
}

// ---------------------------------------------------------------- a unit in any state
constexpr u32 AS_IT_IS = 0;                          // instead of a table of routines

void prepare_unit(RoutineCase& test, Legs legs, u32 table) {
    std::vector<u32> candidates = units_on(legs);
    const std::vector<u32> units = things_of(KIND_UNIT);
    // All animals with a house have moves with a load, and the game does not ask: one of the others would be read from address 0
    const auto has_no_laden_move = [](u32 unit) { return !moveset::chain(unit_type::moves(unit::type(unit)), moveset::LADEN); };
    if (table == HOUSE_ANIMAL) candidates.erase(std::remove_if(candidates.begin(), candidates.end(), has_no_laden_move), candidates.end());
    if (candidates.empty()) return test.skip();
    const u32 one = test.pick(candidates), other = test.pick(units), type = unit::type(one);
    test.argument(0, one);
    next_random(test, test.chance(80) ? test.random(32768) : test.random(20));    // what is said now and then goes by the low ones
    if (table != AS_IT_IS) set(test, unit::routines, one, table);

    set(test, unit::state_flags, one, with_some(test, unit::state_flags(one), 6,
        {unit::DYING, unit::REMOVED, unit::CAUGHT, unit::JUST_BORN, unit::HELPLESS, unit::STUNNED, unit::AIM_ARRIVED, unit::GOES_HOME}));
    set(test, unit::body_flags, one, with_some(test, unit::body_flags(one), 15,
        {unit::IN_AIR, unit::JUMPED, unit::ON_FOOT, unit::SPUN, unit::ON_THING, unit::MOVED, unit::SHOWN}));
    set(test, unit::effect_flags, one, with_some(test, unit::effect_flags(one), 15, {unit::OUT_OF_SIGHT}));
    if (test.chance(5)) set(test, unit::effect_flags, one, unit::effect_flags(one) | unit::TELEPORTS);
    set(test, unit::facing, one, (s32)test.random(A_TURN));
    set(test, unit::walk_angle, one, (s32)test.random(A_TURN));
    set(test, unit::speed_x, one, test.chance(30) ? 0 : test.random_between(-3000, 3000));
    set(test, unit::speed_y, one, test.chance(30) ? 0 : test.random_between(-7000, 7000));
    set(test, unit::speed_z, one, test.chance(30) ? 0 : test.random_between(-3000, 3000));
    set(test, unit::hurt, one, test.random_between(0, unit::life(one)));
    set(test, unit::state, one, (s32)test.random(32));
    set(test, unit::next_blow, one, (s32)test.random(5));
    set(test, unit::held_since, one, (s32)(mem_read32(STEPS_NOW) - test.random(180)));
    set(test, unit::unseen_steps, one, (s32)test.random(200));
    set(test, unit::pain_steps, one, (s32)test.random(12));
    set(test, unit::hurt_shown, one, (s32)test.random(5));
    set(test, unit::has_shouted, one, test.chance(50));
    set(test, unit::grabbed, one, test.chance(75) || other == one ? 0 : (s32)other);
    if (test.chance(30)) set(test, unit::vehicle, one, 0);
    if (test.chance(30)) set(test, unit::long_sound, one, 0);
    if (test.chance(40)) set(test, unit_type::sneaks, type, test.chance(50));
    if (test.chance(40)) {                           // a weapon, which every other unit may have
        const u32 its_weapon = unit::in_hand(test.pick(units));
        set(test, unit::in_hand, one, (s32)its_weapon);
        if (its_weapon) set(test, weapon::waits, its_weapon, (s32)test.random(2) * 20);
    }
    if (test.chance(50)) set(test, setup::map, SETUP, test.chance(50) ? 4 : 6);
    for (u32 part = 0; part < unit::PARTS; part++) {
        const u32 its_clip = test.chance(15) ? 0 : any_clip(test, unit_type::moves(type));
        test.set32(unit::clip.at(one, part), its_clip);
        if (!its_clip && !unit::walk(one, part)) test.set32(unit::busy.at(one, part), 0);   // one that is busy has a move or walks
        if (!its_clip) continue;
        const s32 first = clip::first(its_clip), last = clip::last(its_clip);
        test.set16(unit::frame_first.at(one, part), (u32)first);
        test.set16(unit::frame_last.at(one, part), (u32)last);
        test.set16(unit::frame.at(one, part), (u32)(test.chance(20) ? first : test.random_between(first, last)));
    }
}

template <u32 TABLE> void buddy(RoutineCase& test) { prepare_unit(test, NO_ANIMAL, TABLE); }
template <u32 TABLE> void on_two(RoutineCase& test) { prepare_unit(test, TWO, TABLE); }
template <u32 TABLE> void on_four(RoutineCase& test) { prepare_unit(test, FOUR, TABLE); }

// ---------------------------------------------------------------- born and gone
// A record full of what another unit left there
template <Legs LEGS> void place_for_new(RoutineCase& test) {
    prepare_unit(test, LEGS, AS_IT_IS);
    if (test.skipped()) return;
    const u32 one = g_cpu.r[4];
    for (const auto& field : {unit::said, unit::long_sound, unit::grabbed, unit::held_by}) set(test, field, one, (s32)test.random(65536));
    for (const auto& field : {unit::half_706, unit::next_blow, unit::back_bone}) set(test, field, one, (s32)test.random(65536));
    for (u32 offset = quadruped::deeds.offset; LEGS == FOUR && offset < quadruped::bite_frame.offset; offset += 4) test.set32(one + offset, test.random(65536));
    for (u32 offset = biped::flags.offset; offset < biped::can_carry.offset + 4; offset += 4) test.set32(one + offset, test.random(65536) << 16 | test.random(65536));
    test.argument(1, true);                          // the game never makes one that is not in the battle: it would have no mind
}

template <Legs LEGS> void one_that_ends(RoutineCase& test) {
    prepare_unit(test, LEGS, AS_IT_IS);
    test.argument(1, test.random(4));
    if (test.chance(20) && !test.skipped()) set(test, unit::skeleton, g_cpu.r[4], 0);
    else if (test.chance(20) && !test.skipped() && unit::skeleton(g_cpu.r[4])) test.set32(figure::bones.at(unit::skeleton(g_cpu.r[4])), 0);
}

// ---------------------------------------------------------------- arriving and other Buddies' cases
void show_in_view(RoutineCase& test, u32 one) {
    for (const u32 other : things_of(KIND_UNIT)) {
        const u32 its_view = unit::view(other);
        if (!its_view || !view::camera(its_view)) continue;
        if (test.chance(60)) set(test, unit::team, one, (s32)unit::team(other));
        if (test.chance(60)) set(test, view::unit, its_view, (s32)one);
        const u32 its_camera = view::camera(its_view);
        set(test, camera::shaking_steps, its_camera, test.chance(50) ? 0 : 1 + (s32)test.random(20));
        set(test, camera::angle, its_camera, (s32)test.random(camera::VIEWS));
        if (test.chance(60)) {
            set(test, unit::buttons_pressed, other, 0);
            set(test, unit::walk_x, other, 0);
            set(test, unit::walk_z, other, 0);
        } else {
            set(test, unit::buttons_pressed, other, 1 << test.random(16));
            set(test, unit::walk_x, other, (s32)test.random(3) - 1);
            set(test, unit::walk_z, other, (s32)test.random(3) - 1);
        }
    }
}

template <u32 TABLE> void buddy_that_arrives(RoutineCase& test) {
    prepare_unit(test, NO_ANIMAL, TABLE);
    if (test.skipped()) return;
    const u32 one = g_cpu.r[4], type = unit::type(one);
    set(test, unit::state_flags, one, (s32)(unit::ALL_SHOWN | unit::JUST_BORN | (test.chance(50) ? unit::HELPLESS : 0u)));
    show_in_view(test, one);
    if (test.chance(40)) set(test, unit::y, one, test.random_between(-1200, 200));
    if (test.chance(40)) set(test, unit_type::flags_68, type, unit_type::flags_68(type) ^ unit_type::GREETS);
    const u32 its_clip = unit_type::moves(type) ? any_clip(test, unit_type::moves(type)) : 0;
    if (its_clip && test.chance(60)) {               // in the middle of a move that shows it
        const s32 first = clip::first(its_clip);
        for (u32 part = 0; part < unit::PARTS; part++) {
            test.set32(unit::clip.at(one, part), its_clip);
            test.set16(unit::frame_first.at(one, part), (u32)first);
            test.set16(unit::frame.at(one, part), (u32)(first + 4 * test.random_between(0, 9) + test.random_between(0, 2)));
            test.set16(unit::frame_last.at(one, part), (u32)(first + 40));
        }
    }
}

template <u32 TABLE> void buddy_that_treats(RoutineCase& test) {
    prepare_unit(test, NO_ANIMAL, TABLE);
    if (test.skipped()) return;
    const u32 one = g_cpu.r[4], held = test.pick(things_of(KIND_UNIT));
    set(test, unit::grabbed, one, test.chance(80) && held != one ? (s32)held : 0);
    if (test.chance(30)) set(test, unit::team, held, (s32)unit::team(one));
    if (test.chance(40)) set(test, unit::long_sound, one, 1 + (s32)test.random(200));
    set(test, unit::swollen, held, (s32)(test.chance(50) ? test.random(4097) : 3400 + test.random(700)));
    set(test, unit_type::number, unit::type(one), test.chance(50) ? 3 : 41);
}

// A superbuddy anywhere between the ground and as high as it flies
void buddy_in_the_air(RoutineCase& test) {
    prepare_unit(test, NO_ANIMAL, SUPERBUDDY);
    if (test.skipped()) return;
    const u32 one = g_cpu.r[4], type = unit::type(one);
    set(test, unit::y, one, test.random_between(-1500, 100));
    set(test, unit_type::jump, type, test.random_between(20, 180));
    if (test.chance(50)) set(test, unit::vehicle, one, 0);
    if (test.chance(20)) set(test, unit::speed_y, one, test.random_between(-140, 0));
    if (test.chance(30)) for (const auto& speed : {unit::speed_x, unit::speed_z}) set(test, speed, one, 0);
}

void ghost_and_bodies(RoutineCase& test) {
    prepare_unit(test, NO_ANIMAL, GHOST);
    if (test.skipped()) return;
    const u32 ghost = g_cpu.r[4], body = test.pick(units_on(NO_ANIMAL));
    std::vector<u32> weapons;                        // a ghost always has one: the game asks it whether it can shoot
    for (const u32 one : things_of(KIND_UNIT))
        if (unit::in_hand(one)) weapons.push_back(unit::in_hand(one));
    if (weapons.empty()) return test.skip();
    set(test, unit::in_hand, ghost, (s32)test.pick(weapons));
    if (test.chance(50)) test.set32(END_FLAGS, test.random(65536));
    set(test, unit::state_flags, ghost, (s32)(unit::ALL_SHOWN | (test.chance(80) ? 0 : test.pick({unit::JUST_BORN, unit::DYING}))));
    u32 its_view = unit::view(ghost);                // without one the game writes where nothing is (come_back)
    for (const u32 one : things_of(KIND_UNIT))
        if (!its_view) its_view = unit::view(one);
    if (!its_view) return test.skip();
    set(test, unit::view, ghost, (s32)its_view);
    if (body == ghost) return;
    set(test, unit::state_flags, body, (s32)(unit::ALL_SHOWN | test.pick({unit::JUST_BORN, unit::DYING})));
    set_place(test, ghost, unit::x(body) + test.random_between(-450, 450), unit::y(body), unit::z(body) + test.random_between(-450, 450));
    if (test.chance(60)) {                           // it jumps out of its crate
        u32 jump = 0;
        for (u32 category = 0; category < moveset::CATEGORIES && !jump; category++)
            for (u32 its_clip = moveset::chain(unit_type::moves(unit::type(body)), category); its_clip && !jump; its_clip = clip::next(its_clip))
                if (clip::flags(its_clip) == clip::JUMP) jump = its_clip;
        test.set32(unit::clip.at(body, unit::UPPER), jump);
        const u32 frame = test.random(50);
        test.set16(unit::frame_first.at(body, unit::UPPER), frame);
        test.set16(unit::frame.at(body, unit::UPPER), frame + test.chance(25));
    }
}

// ---------------------------------------------------------------- crates
// In front of a crate of any sort, straight or an eighth of a turn beside it; or anywhere near it
void face_crate(RoutineCase& test) {
    if (test.skipped()) return;
    const std::vector<u32> crates = things_of(KIND_CRATE);
    const u32 one = g_cpu.r[4];
    if (crates.empty()) return test.skip();
    const u32 a_crate = test.pick(crates), angle = test.random(A_TURN);
    const Flat way = direction_at(angle);
    const s32 distance = test.random_between(200, 700);
    set_place(test, one, crate::x(a_crate) - way.x * distance / (s32)A_TURN, crate::y(a_crate), crate::z(a_crate) - way.z * distance / (s32)A_TURN);
    if (body::shape(one + thing::BODY) == body::BOX) {              // its front counts then, not its middle
        const s32 from_front = test.random_between(0, 250);
        set(test, body::front_x, one + thing::BODY, crate::x(a_crate) - way.x * from_front / (s32)A_TURN);
        set(test, body::front_z, one + thing::BODY, crate::z(a_crate) - way.z * from_front / (s32)A_TURN);
    }
    set(test, unit::facing, one, (s32)((angle + (test.chance(60) ? 0 : test.pick({512u, 0u - 512u}))) & ANGLE_MASK));
    if (test.chance(80)) {
        set(test, crate::state, a_crate, test.chance(85) ? 0 : (s32)crate::LOOSE);
        set(test, crate::flags, a_crate, (s32)with_some(test, 0, 12, {crate::PARACHUTE, crate::BLACK, crate::BLUE}));
        if (test.chance(80)) set(test, crate::sides, a_crate, (s32)crate::SINGLE);
        if (test.chance(20)) set(test, crate::holder, a_crate, (s32)one);
    }
}

void quadruped_deeds(RoutineCase& test) {
    if (test.skipped()) return;
    const u32 one = g_cpu.r[4];
    u32 deeds = 0;
    for (const u32 deed : {quadruped::SNIFFS, quadruped::TOSSES, quadruped::SMASHES, quadruped::EATS_CRATES, quadruped::THROWS_CRATES, quadruped::BLOWS_UP})
        if (test.chance(35)) deeds |= deed;
    set(test, quadruped::deeds, one, (s32)deeds);
    set(test, quadruped::can_carry, one, test.chance(85));
    const u32 blast_type = mem_read32(ra(0x8011A698u) + 4 * 80);        // the shots its explosion is one of
    set(test, quadruped::fuse, one, (s32)shot_type::fuse(blast_type) + test.random_between(-2, 2));
}

template <u32 TABLE> void two_and_crate(RoutineCase& test) {
    prepare_unit(test, TWO, TABLE);
    face_crate(test);
    if (test.skipped()) return;
    set(test, biped::can_carry, g_cpu.r[4], test.chance(85));
    set(test, biped::action, g_cpu.r[4], (s32)test.pick({0u, (u32)biped::OPENS, (u32)biped::TOSSES, (u32)biped::SMASHES}));
}
template <u32 TABLE> void four_and_crate(RoutineCase& test) {
    prepare_unit(test, FOUR, TABLE);
    quadruped_deeds(test);
    face_crate(test);
}
void ninja_and_crate(RoutineCase& test) {
    prepare_unit(test, NO_ANIMAL, NINJA);
    face_crate(test);
}

void load(RoutineCase& test) {
    if (test.skipped()) return;
    const std::vector<u32> crates = things_of(KIND_CRATE);
    if (crates.empty()) return test.skip();
    const u32 one = g_cpu.r[4], its_load = test.pick(crates);
    set(test, unit::carries, one, (s32)its_load);
    set(test, crate::holder, its_load, (s32)one);
    set(test, unit::holds_up, one, test.chance(50));
}

// The state in which its hands are looked for: any move, up over its head or on its way there
template <Legs LEGS, u32 TABLE> void with_load(RoutineCase& test) {
    prepare_unit(test, LEGS, TABLE);
    if (LEGS == FOUR) quadruped_deeds(test);
    load(test);
    if (test.skipped()) return;
    const u32 one = g_cpu.r[4];
    if (LEGS == NO_ANIMAL) set(test, unit::state_flags, one, (s32)with_some(test, unit::state_flags(one), 40, {unit::LOOKS_ABOUT}));
    const bool known = LEGS == NO_ANIMAL && test.chance(60);
    if (LEGS == NO_ANIMAL) {
        test.set32(one + unit::CARRIED_AT, known ? test.random(65536) << 16 | test.random(65536) : 0);
        test.set32(one + unit::CARRIED_AT + 4, known || test.chance(20) ? test.random(65536) : 0);
    }
    if (LEGS == FOUR && test.chance(40)) test.set16(quadruped::bite_frame.at(one), (u32)unit::frame(one, unit::UPPER));
    const u32 moves = unit_type::moves(unit::type(one)), its_clip = test.chance(50) ? any_clip(test, moves) : 0;
    u32 steps = moveset::gaits(moves, 0);
    for (u32 further = test.random(9); steps && gait::next(steps) && further; further--) steps = gait::next(steps);
    test.set32(unit::clip.at(one, unit::UPPER), its_clip);
    test.set32(unit::walk.at(one, unit::UPPER), steps);
    const bool is_busy = (its_clip || steps) && test.chance(70);
    test.set32(unit::busy.at(one, unit::UPPER), is_busy ? test.pick({activity::LIFT, activity::LADEN_1, activity::LADEN_2, activity::LADEN_3}) : 0);
}

// ---------------------------------------------------------------- walking into things
void walks_into(RoutineCase& test) {
    if (test.skipped()) return;
    const u32 one = g_cpu.r[4];
    std::vector<u32> things;
    const u32 kind = test.pick({KIND_UNIT, KIND_UNIT, KIND_CRATE, KIND_VEHICLE, KIND_SCENERY, KIND_SCENERY});
    const bool at_edge = test.chance(20);
    for (const u32 a_thing : things_of(kind))
        if (a_thing != one && (!at_edge || std::max(std::abs(thing::x(a_thing)), std::abs(thing::z(a_thing))) > (s32)MAP_HX - 600)) things.push_back(a_thing);
    if (things.empty()) return;
    const u32 met = test.pick(things), its_body = met + thing::BODY;
    const s32 top = top_of(its_body), around = test.pick({60, 100, 400, 1000});
    const s32 y = top + test.random_between(-60, 200);
    set_place(test, one, thing::x(met) + test.random_between(-around, around), y, thing::z(met) + test.random_between(-around, around));
    test.set16(one + unit::LAST_PLACE, (u32)(thing::x(met) + test.random_between(-1000, 1000)));
    test.set16(one + unit::LAST_PLACE + 2, (u32)(top + test.random_between(-300, 300)));
    test.set16(one + unit::LAST_PLACE + 4, (u32)(thing::z(met) + test.random_between(-1000, 1000)));
    set(test, unit::body_flags, one, (s32)(unit::body_flags(one) | (test.chance(90) ? unit::MOVED : 0)));
    set(test, unit::state_flags, one, (s32)(unit::ALL_SHOWN | (test.chance(10) ? unit::HELPLESS : 0)));
    set(test, unit::swollen, one, (s32)(test.chance(60) ? 0 : test.pick({(u32)PUMPED_FULL - 1, (u32)PUMPED_FULL, 4096u})));
    for (const auto& its_own : {unit::carries, unit::grabbed, unit::held_by})
        if (test.chance(8)) set(test, its_own, one, (s32)met);
    if (kind == KIND_SCENERY) {
        const u32 type = scenery::type(met);
        set(test, scenery_type::flags, type, (s32)with_some(test, scenery_type::flags(type), 50, {scenery_type::PRICKS, scenery_type::SHEDS_LEAVES}));
        set(test, scenery::flags, met, (s32)with_some(test, scenery::flags(met), 30, {2, 4}));
    }
}

template <u32 TABLE> void two_at_its_step(RoutineCase& test) {
    prepare_unit(test, TWO, TABLE);
    if (test.skipped()) return;
    const u32 one = g_cpu.r[4];
    walks_into(test);
    if (test.chance(50)) set(test, unit_type::number, unit::type(one), test.pick({47, 53, 57, 57, 57, (s32)unit_type::BOSS}));
}

template <u32 TABLE> void four_at_its_step(RoutineCase& test) {
    if (test.chance(30)) with_load<FOUR, TABLE>(test);
    else prepare_unit(test, FOUR, TABLE);
    if (test.skipped()) return;
    const u32 one = g_cpu.r[4], type = unit::type(one);
    quadruped_deeds(test);
    walks_into(test);
    for (u32 i = 0; i < 9 && test.chance(80); i++) test.set16(unit::turned.at(one, i), (u32)test.random_between(-4096, 4096));
    if (!test.chance(50)) return;
    set(test, unit_type::number, type, 26);          // breathes out steam in one of its idle moves
    u32 its_clip = moveset::chain(unit_type::moves(type), moveset::IDLE);
    for (u32 further = test.chance(80) ? 12 : test.random(12); its_clip && further; further--) its_clip = clip::next(its_clip);
    if (!its_clip) its_clip = moveset::chain(unit_type::moves(type), moveset::IDLE);
    if (!its_clip) return;
    test.set32(unit::clip.at(one, unit::UPPER), its_clip);
    test.set16(unit::frame.at(one, unit::UPPER), (u32)(clip::first(its_clip) + (test.chance(80) ? 8 * (s32)test.random(5) : (s32)test.random(40))));
}

// One that hides: hurt a little or a lot. The mask is what its step has in that register when it asks
void two_that_hides(RoutineCase& test) {
    constexpr u32 SHOWS_ON = 3, LEFT_BY_CALLER = 0x38;
    prepare_unit(test, TWO, BIPED);
    if (test.skipped()) return;
    const u32 one = g_cpu.r[4];
    test.argument(1, LEFT_BY_CALLER);
    set(test, unit::ground, one, (s32)(test.chance(20) ? SHOWS_ON : 0));
    set(test, unit::hurt, one, unit::life(one) - test.random_between(-5, 100));
    if (test.chance(70)) set(test, unit::vehicle, one, 0);
    if (test.chance(70)) set(test, unit::effect_flags, one, (s32)unit::OUT_OF_SIGHT);
    set(test, unit_type::sneaks, unit::type(one), test.chance(80));
    test.set32(STEPS_NOW, test.random(64) * 64 + (test.chance(50) ? 0 : test.random(64)));
}

// The bones of its model have other names, those the animals of the game have among them
void one_with_any_bones(RoutineCase& test) {
    prepare_unit(test, FOUR, KICKER);
    if (test.skipped() || test.chance(20)) return;
    const u32 its_mesh = model::mesh(figure::model(unit::skeleton(g_cpu.r[4])));
    for (s32 number = 0; number < mesh::part_count(its_mesh); number++) {
        const char* const name = test.pick({"r_front_hoof_bone", "l_front_hoof_bone", "r_rear_hoof_bone", "l_rear_hoof_bone", "bone_back",
                                            "bone_back2", "backbone", "back_bone", "back_bone2", "exit", "exit_1", "head", "r_front_hoof"});
        const u32 at = mesh::parts(its_mesh) + (u32)number * mesh_part::SIZE + mesh_part::NAME;
        for (u32 i = 0; i <= strlen(name); i += 2) test.set16(at + i, (u8)name[i] | (name[i] ? (u32)(u8)name[i + 1] << 8 : 0));
    }
}

// ---------------------------------------------------------------- striking and dying
void shots_left(RoutineCase& test) {
    if (test.chance(15)) test.set32(game_list::used.at(LIST_OF_SHOTS), shots_most() - test.random(3));
}
void blows_it_has(RoutineCase& test) {
    if (test.skipped() || !test.chance(50)) return;
    test.set16(moveset::clips.at(unit_type::moves(unit::type(g_cpu.r[4])), moveset::KICK), test.random(4));
}
template <Legs LEGS, u32 TABLE> void that_strikes(RoutineCase& test) {
    prepare_unit(test, LEGS, TABLE);
    blows_it_has(test);
    shots_left(test);
}

template <Legs LEGS, u32 TABLE> void that_dies(RoutineCase& test) {
    prepare_unit(test, LEGS, TABLE);
    if (test.chance(40)) load(test);
    if (test.skipped()) return;
    const u32 one = g_cpu.r[4], moves = unit_type::moves(unit::type(one)), its_weapon = unit::in_hand(one);
    test.set32(moveset::chain.at(moves, moveset::DEATH), test.chance(30) ? 0 : any_clip(test, moves));
    if (its_weapon && test.chance(50)) set(test, weapon::number, weapon::type(its_weapon), test.pick({86, 87}));
    if (test.chance(30)) set(test, unit::said, one, (s32)test.random(200));
}

// ---------------------------------------------------------------- a house
void one_with_house(RoutineCase& test) {
    prepare_unit(test, TWO, HOUSE_ANIMAL);
    const std::vector<u32> scenery_there = things_of(KIND_SCENERY);
    if (test.skipped() || scenery_there.empty()) return test.skip();
    const u32 one = g_cpu.r[4], house = test.pick(scenery_there), type = scenery::type(house);
    set(test, unit::goal_unit, one, test.chance(10) ? 0 : test.chance(10) ? (s32)one : (s32)house);
    set_place(test, one, thing::x(house) + test.random_between(-900, 900), thing::y(house) + test.random_between(-500, 100), thing::z(house) + test.random_between(-900, 900));
    set(test, unit::state_flags, one, (s32)(unit::ALL_SHOWN | (test.chance(60) ? unit::GOES_HOME : 0u)));
    set(test, biped::flags, one, (s32)(test.chance(60) ? biped::AT_HOUSE : 0));
    set(test, scenery::inhabitant, house, test.chance(60) ? 0 : test.chance(60) ? (s32)one : (s32)test.pick(things_of(KIND_UNIT)));
    test.set16(scenery::bend.at(house, test.random(2)), test.chance(20));
    set(test, scenery_type::flags, type, (s32)(test.chance(80) ? scenery_type::flags(type) | scenery_type::SHEDS_LEAVES : scenery_type::flags(type)));
    if (test.chance(20)) set(test, scenery::flags, house, (s32)(scenery::flags(house) ^ scenery::WRECKED));
    if (test.chance(50)) set(test, unit::body_flags, one, (s32)(unit::body_flags(one) | unit::SHOWN));
    if (test.chance(30)) load(test);
}
void one_with_house_and_load(RoutineCase& test) {
    one_with_house(test);
    load(test);
}
void one_and_its_house(RoutineCase& test) {
    one_with_house(test);
    if (test.skipped()) return;
    test.argument(1, test.pick(things_of(test.chance(90) ? KIND_SCENERY : KIND_UNIT)));
}

void no_arguments(RoutineCase&) {}

const RoutineTests tests("species", {
    {"commando_begin", ra(0x80065250u), species::commando_begin, ANSWERS, place_for_new<NO_ANIMAL>},
    {"cyborg_end", ra(0x80065284u), species::cyborg_end, NO_ANSWER, one_that_ends<NO_ANIMAL>},
    {"cyborg_begin", ra(0x80065324u), species::cyborg_begin, ANSWERS, place_for_new<NO_ANIMAL>},
    {"cyborg_arrive", ra(0x80065358u), species::cyborg_arrive, ANSWERS, buddy_that_arrives<CYBORG>},
    {"cyborg_hurt_step", ra(0x8006566Cu), species::cyborg_hurt_step, NO_ANSWER, buddy<CYBORG>},
    {"ninja_end", ra(0x800657BCu), species::ninja_end, NO_ANSWER, one_that_ends<NO_ANIMAL>},
    {"ninja_begin", ra(0x8006585Cu), species::ninja_begin, ANSWERS, place_for_new<NO_ANIMAL>},
    {"ninja_lift", ra(0x80065890u), species::ninja_lift, ANSWERS, ninja_and_crate},
    {"ninja_strike", ra(0x800659B0u), species::ninja_strike, ANSWERS, that_strikes<NO_ANIMAL, NINJA>},
    {"ninja_hop", ra(0x80065B88u), species::ninja_hop, ANSWERS, that_strikes<NO_ANIMAL, NINJA>},
    {"ninja_arrive", ra(0x80065C0Cu), species::ninja_arrive, ANSWERS, buddy_that_arrives<NINJA>},
    {"medic_end", ra(0x80065E4Cu), species::medic_end, NO_ANSWER, one_that_ends<NO_ANIMAL>},
    {"medic_begin", ra(0x80065EECu), species::medic_begin, ANSWERS, place_for_new<NO_ANIMAL>},
    {"medic_strike", ra(0x80065F28u), species::medic_strike, ANSWERS, buddy_that_treats<MEDIC>},
    {"medic_step", ra(0x80066144u), species::medic_step, NO_ANSWER, buddy_that_treats<MEDIC>},
    {"sneak_end", ra(0x80066194u), species::sneak_end, NO_ANSWER, one_that_ends<NO_ANIMAL>},
    {"sneak_begin", ra(0x80066234u), species::sneak_begin, ANSWERS, place_for_new<NO_ANIMAL>},
    {"sneak_arrive", ra(0x80066268u), species::sneak_arrive, ANSWERS, buddy_that_arrives<SNEAK>},
    {"superbuddy_end", ra(0x800663C4u), species::superbuddy_end, NO_ANSWER, one_that_ends<NO_ANIMAL>},
    {"superbuddy_begin", ra(0x80066464u), species::superbuddy_begin, ANSWERS, place_for_new<NO_ANIMAL>},
    {"superbuddy_step", ra(0x80066498u), species::superbuddy_step, NO_ANSWER, buddy_in_the_air},
    {"die_with_weapon", ra(0x80066518u), species::die_with_weapon, NO_ANSWER, that_dies<NO_ANIMAL, SUPERBUDDY>},
    {"superbuddy_arrive", ra(0x80066578u), species::superbuddy_arrive, ANSWERS, buddy_that_arrives<SUPERBUDDY>},
    {"superbuddy_hold_load", ra(0x800669E4u), species::superbuddy_hold_load, NO_ANSWER, with_load<NO_ANIMAL, SUPERBUDDY>},
    {"superbuddy_hop", ra(0x80066DCCu), species::superbuddy_hop, ANSWERS, buddy_in_the_air},
    {"ghost_end", ra(0x80066F3Cu), species::ghost_end, NO_ANSWER, one_that_ends<NO_ANIMAL>},
    {"ghost_begin", ra(0x80066F90u), species::ghost_begin, ANSWERS, place_for_new<NO_ANIMAL>},
    {"die_with_weapon", ra(0x80066FE4u), species::die_with_weapon, NO_ANSWER, that_dies<NO_ANIMAL, GHOST>},
    {"ghost_step", ra(0x80067044u), species::ghost_step, NO_ANSWER, ghost_and_bodies},
    {"can_do_nothing", ra(0x800673D8u), species::can_do_nothing, ANSWERS, no_arguments},
    {"can_do_nothing", ra(0x800673E0u), species::can_do_nothing, ANSWERS, no_arguments},
    {"quadruped_make_bare", ra(0x800673E8u), species::quadruped_make_bare, ANSWERS, place_for_new<FOUR>},
    {"quadruped_begin", ra(0x80067444u), species::quadruped_begin, ANSWERS, place_for_new<FOUR>},
    {"quadruped_end", ra(0x80067708u), species::quadruped_end, NO_ANSWER, one_that_ends<FOUR>},
    {"answers_unit", ra(0x80067764u), species::answers_unit, ANSWERS, no_arguments},
    {"sorted_as_ghost", ra(0x8006776Cu), species::sorted_as_ghost, ANSWERS, no_arguments},
    {"animal_leaves", ra(0x80067774u), species::animal_leaves, NO_ANSWER, on_four<KICKER>},
    {"quadruped_step", ra(0x80067794u), species::quadruped_step, NO_ANSWER, four_at_its_step<QUADRUPED>},
    {"four_lift", ra(0x800678BCu), species::four_lift, ANSWERS, four_and_crate<PACK_ANIMAL>},
    {"four_put_down", ra(0x80067ABCu), species::four_put_down, ANSWERS, with_load<FOUR, PACK_ANIMAL>},
    {"four_use_crate", ra(0x80067B14u), species::four_use_crate, ANSWERS, four_and_crate<KICKER>},
    {"sniff_crate", ra(0x80067B78u), species::sniff_crate, ANSWERS, four_and_crate<KICKER>},
    {"toss_crate", ra(0x80067BA4u), species::toss_crate, ANSWERS, four_and_crate<KICKER>},
    {"smash_crate", ra(0x80067C18u), species::smash_crate, ANSWERS, four_and_crate<KICKER>},
    {"four_step_left", ra(0x80067C78u), species::four_step_left, NO_ANSWER, on_four<KICKER>},
    {"four_step_right", ra(0x80067C94u), species::four_step_right, NO_ANSWER, on_four<KICKER>},
    {"four_find_bones", ra(0x8006834Cu), species::four_find_bones, NO_ANSWER, one_with_any_bones},
    {"quadruped_die", ra(0x800686D8u), species::quadruped_die, NO_ANSWER, on_four<QUADRUPED>},
    {"can_do_nothing", ra(0x8006871Cu), species::can_do_nothing, ANSWERS, no_arguments},
    {"four_puff", ra(0x80068724u), species::four_puff, NO_ANSWER, four_at_its_step<KICKER>},
    {"four_burn_fuse", ra(0x800687DCu), species::four_burn_fuse, NO_ANSWER, four_at_its_step<KICKER>},
    {"kicker_end", ra(0x80068924u), species::kicker_end, NO_ANSWER, one_that_ends<FOUR>},
    {"kicker_begin", ra(0x800689BCu), species::kicker_begin, ANSWERS, place_for_new<FOUR>},
    {"four_step", ra(0x80068A24u), species::four_step, NO_ANSWER, four_at_its_step<KICKER>},
    {"always_can", ra(0x80069120u), species::always_can, ANSWERS, no_arguments},
    {"four_strike", ra(0x80069128u), species::four_strike, ANSWERS, that_strikes<FOUR, KICKER>},
    {"four_die", ra(0x80069264u), species::four_die, NO_ANSWER, that_dies<FOUR, KICKER>},
    {"pack_animal_end", ra(0x80069420u), species::pack_animal_end, NO_ANSWER, one_that_ends<FOUR>},
    {"pack_animal_begin", ra(0x800694B8u), species::pack_animal_begin, ANSWERS, place_for_new<FOUR>},
    {"pack_animal_strike", ra(0x80069500u), species::pack_animal_strike, ANSWERS, that_strikes<FOUR, PACK_ANIMAL>},
    {"pack_animal_hold_load", ra(0x800697E4u), species::pack_animal_hold_load, NO_ANSWER, with_load<FOUR, PACK_ANIMAL>},
    {"careful_puncher_end", ra(0x80069960u), species::careful_puncher_end, NO_ANSWER, one_that_ends<TWO>},
    {"careful_puncher_begin", ra(0x80069A00u), species::careful_puncher_begin, ANSWERS, place_for_new<TWO>},
    {"two_strike", ra(0x80069A8Cu), species::two_strike, ANSWERS, that_strikes<TWO, CAREFUL_PUNCHER>},
    {"always_can", ra(0x80069B7Cu), species::always_can, ANSWERS, no_arguments},
    {"can_do_nothing", ra(0x80069B84u), species::can_do_nothing, ANSWERS, no_arguments},
    {"puncher_end", ra(0x80069B8Cu), species::puncher_end, NO_ANSWER, one_that_ends<TWO>},
    {"puncher_begin", ra(0x80069C24u), species::puncher_begin, ANSWERS, place_for_new<TWO>},
    {"sorted_as_ghost", ra(0x80069C58u), species::sorted_as_ghost, ANSWERS, no_arguments},
    {"two_strike_loud", ra(0x80069C60u), species::two_strike_loud, ANSWERS, that_strikes<TWO, PUNCHER>},
    {"always_can", ra(0x80069D74u), species::always_can, ANSWERS, no_arguments},
    {"can_do_nothing", ra(0x80069D7Cu), species::can_do_nothing, ANSWERS, no_arguments},
    {"house_animal_begin", ra(0x80069D84u), species::house_animal_begin, ANSWERS, place_for_new<TWO>},
    {"house_animal_end", ra(0x80069DC0u), species::house_animal_end, NO_ANSWER, one_that_ends<TWO>},
    {"sorted_as_animal", ra(0x80069E58u), species::sorted_as_animal, ANSWERS, no_arguments},
    {"house_animal_step", ra(0x80069E60u), species::house_animal_step, NO_ANSWER, one_with_house},
    {"two_strike", ra(0x8006A090u), species::two_strike, ANSWERS, that_strikes<TWO, HOUSE_ANIMAL>},
    {"house_animal_hold_load", ra(0x8006A180u), species::house_animal_hold_load, NO_ANSWER, with_load<TWO, HOUSE_ANIMAL>},
    {"house_animal_put_down", ra(0x8006A620u), species::house_animal_put_down, ANSWERS, one_with_house_and_load},
    {"biped_make_bare", ra(0x8006A6FCu), species::biped_make_bare, ANSWERS, place_for_new<TWO>},
    {"biped_begin", ra(0x8006A758u), species::biped_begin, ANSWERS, place_for_new<TWO>},
    {"biped_end", ra(0x8006AA74u), species::biped_end, NO_ANSWER, one_that_ends<TWO>},
    {"answers_unit", ra(0x8006AB0Cu), species::answers_unit, ANSWERS, no_arguments},
    {"sorted_as_animal", ra(0x8006AB14u), species::sorted_as_animal, ANSWERS, no_arguments},
    {"animal_leaves", ra(0x8006AB1Cu), species::animal_leaves, NO_ANSWER, on_two<BIPED>},
    {"two_lift", ra(0x8006AB3Cu), species::two_lift, ANSWERS, two_and_crate<HOUSE_ANIMAL>},
    {"can_do_nothing", ra(0x8006ACACu), species::can_do_nothing, ANSWERS, no_arguments},
    {"two_put_down", ra(0x8006ACB4u), species::two_put_down, ANSWERS, with_load<TWO, HOUSE_ANIMAL>},
    {"two_use_crate", ra(0x8006AD08u), species::two_use_crate, ANSWERS, two_and_crate<BIPED>},
    {"two_open_crate", ra(0x8006ADC8u), species::two_open_crate, ANSWERS, two_and_crate<BIPED>},
    {"toss_crate", ra(0x8006AF30u), species::toss_crate, ANSWERS, two_and_crate<BIPED>},
    {"smash_crate", ra(0x8006AFA4u), species::smash_crate, ANSWERS, two_and_crate<BIPED>},
    {"two_step_left", ra(0x8006B004u), species::two_step_left, NO_ANSWER, on_two<BIPED>},
    {"two_step_right", ra(0x8006B020u), species::two_step_right, NO_ANSWER, on_two<BIPED>},
    {"two_step", ra(0x8006B03Cu), species::two_step, NO_ANSWER, two_at_its_step<BIPED>},
    {"two_die", ra(0x8006B71Cu), species::two_die, NO_ANSWER, that_dies<TWO, BIPED>},
    {"house_shakes", ra(0x8006B910u), species::house_shakes, NO_ANSWER, one_and_its_house},
    {"spends_nothing", ra(0x8006BC74u), species::spends_nothing, NO_ANSWER, no_arguments},
    {"house_animal_comes_out", ra(0x8006BCC0u), species::house_animal_comes_out, NO_ANSWER, one_with_house},
    {"two_flicker", ra(0x8006BE58u), species::two_flicker, NO_ANSWER, two_that_hides},
    {"two_meet_boss", ra(0x8006BF84u), species::two_meet_boss, NO_ANSWER, on_two<BIPED>},
    {"fighter_begin", ra(0x8006BFE8u), species::fighter_begin, ANSWERS, place_for_new<TWO>},
    {"fighter_end", ra(0x8006C068u), species::fighter_end, NO_ANSWER, one_that_ends<TWO>},
    {"fighter_strike", ra(0x8006C100u), species::fighter_strike, ANSWERS, that_strikes<TWO, FIGHTER>},
});

}  // namespace
