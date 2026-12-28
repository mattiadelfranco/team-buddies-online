// physics_test.cpp - test harness: the cases on which the routines of physics_*.cpp are compared with the game's own
// (routine_test.h). Each takes bodies of the battle's things and draws at random what the routine reads.
#include "game_records.h"
#include "region.h"
#include "routine_test.h"

namespace {

constexpr s32 WHOLE_16_MIN = -32768, WHOLE_16_MAX = 32767;
constexpr u32 FULL_TURN = 4096, QUARTER_TURN = 1024, ONE = 4096;
const u32 SECTORS_OF_GAME = ra(0x800B2A00u);
constexpr u32 SECTOR_BYTES = 108, SECTORS = 64;                 // on a map of 64 x 64 squares
constexpr u32 KINDS_WITH_BODIES = 12;
const u32 LEVEL_BODIES_USED = ra(0x800BFEC4u), LEVEL_BODIES = ra(0x800BFEC8u);

template <class T> void set(RoutineCase& test, const Field<T>& field, u32 record, u32 value) {
    if constexpr (sizeof(T) == 2) test.set16(record + field.offset, value);
    else test.set32(record + field.offset, value);
}
template <class T> void set(RoutineCase& test, const Fields<T>& fields, u32 record, u32 index, u32 value) {
    test.set16(fields.at(record, index), value);
}

std::vector<u32> things_in_battle() {
    std::vector<u32> things;
    for (u32 i = 0; i < SECTORS; i++)
        for (u32 kind = 0; kind < KINDS_WITH_BODIES; kind++)
            for (u32 one = sector::first(SECTORS_OF_GAME + i * SECTOR_BYTES, kind); one; one = thing::next_in_sector(one)) things.push_back(one);
    return things;
}

// So many of the battle's things, no two of them the same
std::vector<u32> different_things(RoutineCase& test, u32 how_many) {
    const std::vector<u32> all = things_in_battle();
    std::vector<u32> chosen;
    const u32 first = test.random((u32)all.size());
    for (u32 i = 0; i < how_many && i < all.size(); i++) chosen.push_back(all[(first + i) % all.size()]);
    if (chosen.size() < how_many) test.skip();
    return chosen;
}

u32 any_16(RoutineCase& test) { return (u32)test.random_between(WHOLE_16_MIN, WHOLE_16_MAX); }

void set_vector(RoutineCase& test, u32 at, s32 x, s32 y, s32 z) {
    set(test, position::x, at, (u32)x);
    set(test, position::y, at, (u32)y);
    set(test, position::z, at, (u32)z);
}
void set_any_vector(RoutineCase& test, u32 at, s32 usual) {
    const auto number = [&] { return test.chance(10) ? 0 : test.chance(5) ? (s32)any_16(test) : test.random_between(-usual, usual); };
    const s32 x = number(), y = number(), z = number();
    set_vector(test, at, x, y, z);
}

// Often a turn that leaves some shape as it is, or none
s32 any_angle(RoutineCase& test) {
    if (test.chance(40)) return 0;
    if (test.chance(30)) return (s32)(test.random(8) * QUARTER_TURN);
    return test.chance(20) ? (s32)any_16(test) : (s32)test.random(FULL_TURN);
}
void set_any_angles(RoutineCase& test, u32 at) {
    const s32 x = any_angle(test), y = any_angle(test), z = any_angle(test);
    set_vector(test, at, x, y, z);
}

u32 any_size(RoutineCase& test) { return test.chance(5) ? test.random(65536) : test.chance(5) ? 0 : 1 + test.random(1200); }

// A shape of any size, turned anyhow; its middle stays where the battle has it
void set_any_shape(RoutineCase& test, u32 the_body) {
    const u32 shape = test.pick({body::BALL, body::PILLAR, body::PILLAR, body::BOX, body::BOX, body::BOX, body::LINE, body::NONE});
    set(test, body::shape, the_body, shape);
    set_any_angles(test, body::angles.at(the_body, 0));
    if (shape == body::BOX) {
        const u32 width = any_size(test);
        const bool cube = test.chance(30);
        set(test, body::box_width, the_body, width);
        set(test, body::box_height, the_body, cube || test.chance(20) ? width : any_size(test));
        set(test, body::box_depth, the_body, cube ? width : any_size(test));
        set(test, body::box_corner, the_body, test.random(1025));
    } else {
        const u32 radius = any_size(test);
        set(test, body::radius, the_body, radius);
        set(test, body::radius_squared, the_body, radius * radius);
        set(test, body::pillar_height, the_body, any_size(test));
    }
}

// The body of one of the battle's things as the first argument, sometimes with those of two others for its parts
std::vector<u32> any_body(RoutineCase& test) {
    const std::vector<u32> things = different_things(test, 4);
    if (test.skipped()) return things;
    const u32 whole = things[0] + thing::BODY;
    const u32 parts = test.random(3);
    for (u32 i = 0; i <= parts; i++) {
        const u32 part = things[i] + thing::BODY;
        set_any_shape(test, part);
        set(test, body::next, part, i < parts ? things[i + 1] + thing::BODY : 0);
        if (i && test.chance(80)) {                              // near the first, as the parts of one thing are
            const auto near = [&](s32 middle) { return middle + test.random_between(-500, 500); };
            set_vector(test, part + body::POSITION, near(body::x(whole)), near(body::y(whole)), near(body::z(whole)));
        }
    }
    test.argument(0, whole);
    return things;
}

void whole_body(RoutineCase& test) { any_body(test); }

void body_and_bits(RoutineCase& test) {
    const std::vector<u32> things = any_body(test);
    if (test.skipped()) return;
    test.argument(1, test.random(4));
    if (test.chance(50)) test.argument(0, mem_read32(LEVEL_BODIES) + (mem_read32(LEVEL_BODIES_USED) - 1 - test.random(2)) * body::SIZE);
}

void body_and_place(RoutineCase& test) {
    const std::vector<u32> things = any_body(test);
    if (test.skipped()) return;
    const u32 whole = things[0] + thing::BODY, place = things[3] + thing::POSITION;
    const s32 around = test.pick({100, 400, 1500});
    const auto near = [&](s32 middle) { return test.chance(3) ? (s32)any_16(test) : middle + test.random_between(-around, around); };
    set_vector(test, place, near(body::x(whole)), near(body::y(whole)), near(body::z(whole)));
    test.argument(1, place);
    test.argument(2, test.random(2));
    test.argument(3, test.random(8));                            // what a line answers, or no body at all
    if (test.chance(3)) test.argument(0, 0);
}

void body_and_angle(RoutineCase& test) {
    const std::vector<u32> things = any_body(test);
    if (test.skipped()) return;
    const u32 the_body = things[0] + thing::BODY;
    test.argument(1, test.chance(20) ? any_16(test) : test.random(FULL_TURN));
    if (test.chance(5)) {                                        // a box without depth, seen straight from its side
        set(test, body::shape, the_body, body::BOX);
        set(test, body::box_corner, the_body, QUARTER_TURN);
        test.argument(1, (u32)body::angles(the_body, 1) + QUARTER_TURN);
    }
}

void body_and_shape(RoutineCase& test) {
    any_body(test);
    test.argument(1, test.random(body::NONE + 1));
}

void body_and_sides(RoutineCase& test) {
    const std::vector<u32> things = any_body(test);
    if (test.skipped()) return;
    const u32 sides = things[3] + thing::POSITION;
    set_vector(test, sides, (s32)any_size(test), (s32)any_size(test), (s32)any_size(test));
    test.argument(1, sides);
}

void body_and_ends(RoutineCase& test) {
    const std::vector<u32> things = any_body(test);
    if (test.skipped()) return;
    const u32 from = things[2] + thing::POSITION, to = things[3] + thing::POSITION;
    set_any_vector(test, from, 12000);
    set_any_vector(test, to, 12000);
    if (test.chance(20)) test.argument(1, from), test.argument(2, from);
    else test.argument(1, from), test.argument(2, to);
}

void any_way(RoutineCase& test) {
    body_and_ends(test);
    if (test.skipped()) return;
    if (test.chance(5)) set_vector(test, g_cpu.r[5], 0, 0, 0);
    test.argument(2, g_cpu.r[4] + body::LINE_DIRECTION);
}

void body_and_angles(RoutineCase& test) {
    const std::vector<u32> things = any_body(test);
    if (test.skipped()) return;
    const u32 angles = things[3] + thing::ANGLES;
    set_any_angles(test, angles);
    if (test.chance(10)) {                                       // turned that way already
        const u32 own = body::angles.at(things[0] + thing::BODY, 0);
        const s32 x = (s32)test.random(FULL_TURN), y = (s32)test.random(FULL_TURN), z = (s32)test.random(FULL_TURN);
        const s32 other_x = test.chance(20) ? 5 : x, other_y = test.chance(20) ? 5 : y, other_z = test.chance(20) ? 5 : z;
        set_vector(test, own, x, y, z);
        set_vector(test, angles, other_x, other_y, other_z);
    }
    test.argument(1, angles);
}

// The thing whose body it is as the first argument, turned anyhow, and other angles as the second
void thing_with_body(RoutineCase& test) {
    const std::vector<u32> things = any_body(test);
    if (test.skipped()) return;
    const u32 one = things[0];
    for (u32 i = 0; i < 9; i++)
        set(test, thing::turned, one, i, (u32)test.random_between(-(s32)ONE, (s32)ONE));
    set_any_angles(test, one + thing::ANGLES);
    set_any_angles(test, things[3] + thing::ANGLES);
    for (u32 i = 0; i < 3; i++) set_any_vector(test, things[i] + thing::BODY + body::OFFSET, 800);
    set(test, body::thing, one + thing::BODY, things[test.random(2)]);
    test.argument(0, one);
    test.argument(1, things[3] + thing::ANGLES);
}

void nothing(RoutineCase&) {}

// Names of two letters, so that a short one is in a long one often enough
void two_names(RoutineCase& test) {
    const std::vector<u32> things = different_things(test, 2);
    if (test.skipped()) return;
    const auto write = [&](u32 at, u32 letters) {
        u8 text[36] = {};
        for (u32 i = 0; i < letters; i++) text[i] = test.chance(75) ? 'A' : 'B';
        for (u32 i = 0; i < sizeof text; i += 4) test.set32(at + i, text[i] | text[i + 1] << 8 | text[i + 2] << 16 | (u32)text[i + 3] << 24);
    };
    const u32 name = things[0] + thing::POSITION, longer = things[1] + thing::POSITION;
    write(name, test.random(6));
    write(longer, test.random(36));
    test.argument(0, name);
    test.argument(1, longer);
}

const RoutineTests tests(OURS_PHYSICS, {
    {"body_begin", ra(0x8007CBACu), ANSWERS, whole_body},
    {"body_end", ra(0x8007CBDCu), NO_ANSWER, body_and_bits},
    {"direction", ra(0x8007CDA4u), NO_ANSWER, any_way},
    {"body_holds", ra(0x800808ACu), ANSWERS, body_and_place},
    {"body_move", ra(0x80080EF4u), NO_ANSWER, body_and_ends},
    {"body_set_offset", ra(0x8007E978u), NO_ANSWER, body_and_ends},
    {"body_edge_at", ra(0x80080F24u), ANSWERS, body_and_angle},
    {"body_has_shape", ra(0x80081124u), ANSWERS, body_and_shape},
    {"body_set_box", ra(0x8007EBD0u), NO_ANSWER, body_and_sides},
    {"body_set_line", ra(0x800811F4u), NO_ANSWER, body_and_ends},
    {"body_turn", ra(0x80081318u), NO_ANSWER, body_and_angles},
    {"body_radius", ra(0x80081428u), ANSWERS, whole_body},
    {"body_of_level", ra(0x80081508u), ANSWERS, nothing},
    {"name_within", ra(0x80081598u), ANSWERS, two_names},
    {"body_make_single", ra(0x80081BE0u), NO_ANSWER, thing_with_body},
    {"bodies_follow", ra(0x80081BE8u), NO_ANSWER, thing_with_body},
    {"bodies_follow_turned", ra(0x80081CDCu), NO_ANSWER, thing_with_body},
});

}  // namespace
