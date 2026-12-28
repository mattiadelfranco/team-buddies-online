// physics_test.cpp - test harness: the cases on which the routines of physics_*.cpp are compared with the game's own
// (routine_test.h). Each takes bodies of the battle's things and draws at random what the routine reads.
#include "game/battle/physics/physics.h"
#include "game/recompiled/region.h"
#include "routine_test.h"

using shots::Vector;

namespace {

constexpr s32 WHOLE_16_MIN = -32768, WHOLE_16_MAX = 32767;
constexpr u32 FULL_TURN = 4096, QUARTER_TURN = 1024, ONE = 4096;
const u32 LEVEL_BODIES_USED = ra(0x800BFEC4u), LEVEL_BODIES = ra(0x800BFEC8u);

template <class T> void set(RoutineCase& test, const Field<T>& field, u32 record, u32 value) {
    if constexpr (sizeof(T) == 2) test.set16(record + field.offset, value);
    else test.set32(record + field.offset, value);
}
template <class T> void set(RoutineCase& test, const Fields<T>& fields, u32 record, u32 index, u32 value) {
    test.set16(fields.at(record, index), value);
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

// ---------------------------------------------------------------- two bodies
// A size that makes two bodies near each other touch about half of the times
void set_usual_shape(RoutineCase& test, u32 the_body, u32 shape) {
    const auto usual = [&] { return test.chance(3) ? any_size(test) : 2 * test.random(500); };
    set(test, body::shape, the_body, shape);
    set_any_angles(test, body::angles.at(the_body, 0));
    if (test.chance(60)) set(test, body::angles, the_body, 0, 0), set(test, body::angles, the_body, 2, 0);
    if (shape == body::BOX) {
        for (u32 i = 0; i < 3; i++) set(test, body::box_sides, the_body, i, test.chance(10) ? 8 * usual() : usual());
    } else {
        const u32 radius = usual() / 2;
        set(test, body::radius, the_body, radius);
        set(test, body::radius_squared, the_body, radius * radius);
        set(test, body::pillar_height, the_body, usual());
    }
}

// A direction of about 4096, or along a side of the world
void set_any_direction(RoutineCase& test, u32 at) {
    if (test.chance(40)) {
        const u32 along = test.random(3);
        const s32 way = test.chance(50) ? (s32)ONE : -(s32)ONE;
        set_vector(test, at, along == 0 ? way : 0, along == 1 ? way : 0, along == 2 ? way : 0);
    } else {
        const auto part = [&] { return test.chance(20) ? 0 : test.random_between(-3500, 3500); };
        const s32 x = part(), y = part(), z = part();
        set_vector(test, at, x, y, z);
    }
}

// The matrix of a thing: of a turn seen from above, or any numbers, so that no two of the nine can be taken for each other
void set_any_turn(RoutineCase& test, u32 one) {
    for (u32 i = 0; i < 9; i++)
        set(test, thing::turned, one, i, (u32)(test.chance(50) ? test.random_between(-2800, 2800) : i % 4 ? 0 : (s32)ONE));
    set_any_angles(test, one + thing::ANGLES);
    if (test.chance(40)) set_vector(test, one + thing::ANGLES, 0, 0, 0);
}

// Two things whose bodies have these shapes, near each other, in either order. -> the first and the second
std::vector<u32> two_bodies(RoutineCase& test, u32 shape, u32 other_shape) {
    const std::vector<u32> things = different_things(test, 4);
    if (test.skipped()) return things;
    const u32 one = things[0] + thing::BODY, other = things[1] + thing::BODY;
    set_usual_shape(test, one, shape);
    set_usual_shape(test, other, other_shape);
    if (test.chance(30)) {                                       // turned the same
        const s32 x = any_angle(test), y = test.chance(20) ? 0 : any_angle(test), z = any_angle(test);
        const bool upright = test.chance(50), flat = test.chance(20);
        for (const u32 the_body : {one, other})
            set_vector(test, body::angles.at(the_body, 0), upright ? 0 : x, y, upright || flat ? 0 : z);
    }
    const s32 around = test.pick({5, 200, 500, 500, 1000, 4000});
    const auto near = [&](s32 middle) { return test.chance(2) ? (s32)any_16(test) : test.chance(15) ? middle : middle + test.random_between(-around, around); };
    set_vector(test, other + body::POSITION, near(body::x(one)), near(body::y(one)), near(body::z(one)));
    for (u32 i = 0; i < 2; i++) {
        set_any_turn(test, things[i]);
        set(test, body::thing, things[i] + thing::BODY, things[i]);
    }
    const bool reverse = test.chance(50);
    test.argument(0, reverse ? other : one);
    test.argument(1, reverse ? one : other);
    return things;
}

// The second of them a line that passes somewhere near the first
std::vector<u32> body_and_line(RoutineCase& test, u32 shape) {
    const std::vector<u32> things = two_bodies(test, shape, body::LINE);
    if (test.skipped()) return things;
    const u32 the_body = things[0] + thing::BODY, line = things[1] + thing::BODY;
    const s32 around = test.pick({100, 500, 500, 1500, 5000});
    const auto near = [&](s32 middle, u32 same) { return test.chance(same) ? middle : middle + test.random_between(-around, around); };
    const u32 same = test.pick({10, 40, 80, 100});
    set_vector(test, line + body::LINE_FROM, near(body::x(the_body), same), near(body::y(the_body), 40), near(body::z(the_body), same));
    set_any_direction(test, line + body::LINE_DIRECTION);
    const u32 length = test.chance(5) ? 0 : test.chance(5) ? test.random(65536) : test.random(6000);
    set(test, body::length, line, length);
    const Fields<s16> direction(body::LINE_DIRECTION, 3), from(body::LINE_FROM, 3);
    const auto end = [&](u32 i) { return from(line, i) + (s32)((s64)direction(line, i) * length >> 12); };
    set_vector(test, line + body::LINE_TO, end(0), end(1), end(2));
    test.argument(2, test.chance(30) ? 0 : things[2] + thing::POSITION);
    return things;
}

void two_balls(RoutineCase& test) { two_bodies(test, body::BALL, body::BALL); }
void ball_and_pillar(RoutineCase& test) { two_bodies(test, body::BALL, body::PILLAR); }
void ball_and_box(RoutineCase& test) { two_bodies(test, body::BALL, body::BOX); }
void two_pillars(RoutineCase& test) { two_bodies(test, body::PILLAR, body::PILLAR); }
void pillar_and_box(RoutineCase& test) { two_bodies(test, body::PILLAR, body::BOX); }
void two_boxes(RoutineCase& test) { two_bodies(test, body::BOX, body::BOX); }
// The console's coprocessor is left with the matrix of the pillar's angles, as the game's routine expects by mistake
// (axis_of, physics_touch_line.cpp). It is worked out under the stack, where nothing is anyone's.
void load_matrix_of(const Vector& angles) {
    const u32 ROUTINE_MATRIX_OF_ANGLES = ra(0x800B1000u);
    constexpr u32 UNDER_THE_STACK = 0x400, MATRIX_BYTES = 24, MATRIX_WORDS = 5;
    const CPU before = g_cpu;
    const u32 matrix = g_cpu.r[29] - UNDER_THE_STACK, angles_at = matrix + MATRIX_BYTES;
    shots::write_vector(angles_at, angles);
    shots::call_game(&g_cpu, ROUTINE_MATRIX_OF_ANGLES, angles_at, matrix);
    for (u32 i = 0; i < MATRIX_WORDS; i++) gte_write_ctrl(i, mem_read32(matrix + i * 4));
    g_cpu = before;
}

// The last angles that the case gives a body
Vector angles_set(const RoutineCase& test, u32 the_body) {
    s32 angles[3] = {};
    for (const RoutineCase::Change& change : test.changes())
        for (u32 i = 0; i < 3; i++)
            if (change.address == body::angles.at(the_body, i)) angles[i] = (s16)change.value;
    return {angles[0], angles[1], angles[2]};
}

void ball_and_line(RoutineCase& test) { body_and_line(test, body::BALL); }
// The line passes an upright pillar about as far from its middle as the pillar is wide, where rounding decides
void graze_pillar(RoutineCase& test, u32 pillar, u32 line) {
    constexpr s32 RADIUS = 300, LENGTH = 1000;
    const s32 angle = (s32)test.random(FULL_TURN), aside = RADIUS + test.random_between(-2, 2);
    const Vector along = {shots::sine(angle), test.pick({-60, 60}), shots::cosine(angle)};
    const Vector middle = shots::vector_at(pillar + body::POSITION);
    const s32 side = test.chance(50) ? aside : -aside;
    const Vector from = {middle.x - along.x * LENGTH / 2 / (s32)ONE + along.z * side / (s32)ONE, middle.y,
                         middle.z - along.z * LENGTH / 2 / (s32)ONE - along.x * side / (s32)ONE};
    set_vector(test, pillar + body::POSITION, middle.x, middle.y, middle.z);
    set_vector(test, body::angles.at(pillar, 0), 0, 0, 0);
    set(test, body::radius, pillar, (u32)RADIUS);
    set(test, body::pillar_height, pillar, 2 * (u32)RADIUS);
    set_vector(test, line + body::LINE_FROM, from.x, from.y, from.z);
    set_vector(test, line + body::LINE_TO, from.x + along.x * LENGTH / (s32)ONE, from.y + along.y * LENGTH / (s32)ONE, from.z + along.z * LENGTH / (s32)ONE);
    set_vector(test, line + body::LINE_DIRECTION, along.x, along.y, along.z);
    set(test, body::length, line, (u32)LENGTH);
}

void pillar_and_line(RoutineCase& test) {
    const std::vector<u32> things = body_and_line(test, body::PILLAR);
    if (!test.skipped() && test.chance(20)) graze_pillar(test, things[0] + thing::BODY, things[1] + thing::BODY);
    if (!test.skipped()) load_matrix_of(angles_set(test, things[0] + thing::BODY));
}
void box_and_line(RoutineCase& test) { body_and_line(test, body::BOX); }

void body_and_two_places(RoutineCase& test) {
    const std::vector<u32> things = body_and_line(test, test.pick({body::BALL, body::PILLAR, body::BOX, body::BOX, body::NONE}));
    if (test.skipped()) return;
    const u32 line = things[1] + thing::BODY;
    test.argument(0, things[0] + thing::BODY);
    test.argument(1, line + body::LINE_FROM);
    test.argument(2, line + body::LINE_TO);
    test.argument(3, test.chance(30) ? 0 : things[2] + thing::POSITION);
    load_matrix_of(angles_set(test, things[0] + thing::BODY));
}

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

// ---------------------------------------------------------------- the sectors of the map
constexpr s32 SECTOR_SIDE = 4096;

// Along one side of the map: anywhere, about where two sectors meet, or beyond an edge
s32 any_along(RoutineCase& test, u32 half) {
    const s32 to_edge = (s32)half;
    if (test.chance(10)) return (s32)any_16(test);
    if (test.chance(50)) {
        const s32 blocks = 2 * to_edge / SECTOR_SIDE;
        return (s32)test.random((u32)blocks + 1) * SECTOR_SIDE - to_edge + test.random_between(-300, 300);
    }
    return test.random_between(-to_edge, to_edge);
}
void set_any_place(RoutineCase& test, u32 at) {
    const s32 x = any_along(test, MAP_HX), z = any_along(test, MAP_HZ);
    set_vector(test, at, x, test.random_between(-1000, 1000), z);
}
u32 any_sector(RoutineCase& test) { return physics::sector_numbered(test.random(MAP_NS)); }

void any_place(RoutineCase& test) {
    const std::vector<u32> things = different_things(test, 1);
    if (test.skipped()) return;
    set_any_place(test, things[0] + thing::POSITION);
    test.argument(0, things[0] + thing::POSITION);
    test.argument(1, 0);
}

void sector_and_list(RoutineCase& test) {
    const std::vector<u32> things = different_things(test, 1);
    if (test.skipped()) return;
    test.argument(0, any_sector(test));
    test.argument(1, things[0] + thing::POSITION);
}

void place_and_way(RoutineCase& test) {
    const std::vector<u32> things = different_things(test, 3);
    if (test.skipped()) return;
    set_any_place(test, things[0] + thing::POSITION);
    set_any_vector(test, things[1] + thing::POSITION, 6000);
    test.argument(0, things[2] + thing::POSITION);
    test.argument(1, things[0] + thing::POSITION);
    test.argument(2, things[1] + thing::POSITION);
}

void place_and_reach(RoutineCase& test) {
    any_place(test);
    if (test.skipped()) return;
    test.argument(1, test.pick({0u, 256u, 1024u, 5000u, 40000u}));
    test.argument(2, different_things(test, 1)[0] + thing::POSITION);
    test.argument(3, test.pick({0u, 1u, 4u, 4u, 9u, 16u}));
}

// One of the things of a kind that the battle has in a sector, or 0
u32 any_of_kind(RoutineCase& test, u32 kind) {
    std::vector<u32> found;
    for (u32 i = 0; i < MAP_NS; i++)
        for (u32 one = sector::first(physics::sector_numbered(i), kind); one; one = thing::next_in_sector(one)) found.push_back(one);
    return found.empty() ? 0 : test.pick(found);
}

// A place about as near to a thing of this kind as counts. The thing itself often is moved near the side of its sector, so
// that the place is in another one
u32 place_near(RoutineCase& test, u32 kind) {
    const u32 one = any_of_kind(test, kind);
    const std::vector<u32> things = different_things(test, 2);
    if (!one || test.skipped()) return test.skip(), 0;
    const u32 place = (things[0] == one ? things[1] : things[0]) + thing::POSITION;
    Vector at = shots::vector_at(one + thing::POSITION);
    if (test.chance(60)) {
        const auto to_side = [&](s32 along, u32 half) {
            const s32 from_edge = along + (s32)half;
            const s32 side = from_edge / SECTOR_SIDE * SECTOR_SIDE + (test.chance(50) ? SECTOR_SIDE - 1 : 0);
            return side - (s32)half + (side ? test.random_between(-20, 20) : 0);
        };
        if (test.chance(60)) at.x = to_side(at.x, MAP_HX);
        else at.z = to_side(at.z, MAP_HZ);
        set_vector(test, one + thing::POSITION, at.x, at.y, at.z);
        set_vector(test, one + thing::BODY + body::POSITION, at.x, at.y, at.z);
    }
    const auto near = [&](s32 middle) { return middle + (test.chance(30) ? 0 : test.random_between(-280, 280)); };
    set_vector(test, place, near(at.x), near(at.y), near(at.z));
    test.argument(0, place);
    return one;
}

void place_near_crate(RoutineCase& test) {
    const u32 one = place_near(test, KIND_CRATE);
    if (test.skipped()) return;
    set(test, crate::state, one, test.pick({0u, 0u, 0u, 0u, crate::CARRIED, crate::LOOSE}));
    if (test.chance(10)) set(test, crate::flags, one, crate::PARACHUTE);
}

// The battle seldom has an item on the ground: a crate is put in the list of the items
void place_near_item(RoutineCase& test) {
    const u32 one = place_near(test, KIND_CRATE);
    if (test.skipped()) return;
    const u32 its_sector = thing::sector(one);
    for (u32 i = 0; i < MAP_NS; i++)
        if (its_sector == physics::sector_numbered(i)) set(test, sector::first, its_sector, KIND_TOY, one);
}

void sector_with_scenery(RoutineCase& test) {
    const u32 one = any_of_kind(test, KIND_SCENERY);
    if (!one) return test.skip();
    test.argument(0, thing::sector(one));
    if (test.chance(30)) set(test, scenery::flags, one, scenery::NO_TARGET);
    if (test.chance(60)) set(test, scenery_type::flags, scenery::type(one), test.random(256));
    if (test.chance(10)) test.set32(one, 0xFFFFFFFFu);
}

const u32 NOT_LOOKED_AT = ra(0x800B4508u);                       // of the lines in the sectors: room for an answer

void sector_kinds_and_place(RoutineCase& test) {
    const std::vector<u32> things = different_things(test, 2);
    if (test.skipped()) return;
    test.argument(0, thing::sector(things[0]));
    test.argument(1, test.random(1u << sector::KINDS));
    test.argument(2, things[1] + thing::POSITION);
    test.argument(3, NOT_LOOKED_AT);
}

void sector_scenery_and_place(RoutineCase& test) {
    sector_with_scenery(test);
    if (test.skipped()) return;
    const std::vector<u32> things = different_things(test, 3);
    if (test.skipped()) return;
    const u32 how_far = NOT_LOOKED_AT, which = NOT_LOOKED_AT + 4;
    test.set32(how_far, test.pick({~0u, ~0u, 1000000u}));
    test.set32(which, test.pick({0u, things[2]}));
    test.argument(1, test.pick({0u, 0x40u, 1u << test.random(8), test.random(256)}));
    test.argument(2, things[0] + thing::POSITION);
    test.argument(3, how_far);
    test.argument(4, which);
}

// Scenery, with some parts of its mesh named as those that stand for a shape are
void scenery_and_mesh(RoutineCase& test) {
    const u32 one = any_of_kind(test, KIND_SCENERY);
    if (!one || !thing::skeleton(one)) return test.skip();
    const u32 which = test.chance(80) ? 0 : 1;
    const u32 its_mesh = model::mesh_at(figure::model(thing::skeleton(one)), which);
    if (!its_mesh) return test.skip();
    const u32 names[] = {ra(0x80053720u), ra(0x80053728u), ra(0x80053730u)};
    const u32 share = test.pick({0u, 20u, 100u});
    for (s32 i = 0; i < mesh::part_count(its_mesh); i++) {
        const u32 part = mesh::parts(its_mesh) + (u32)i * mesh_part::SIZE;
        if (test.chance(share)) {
            const u32 name = test.pick({names[0], names[1], names[2]}), at = part + mesh_part::NAME + 4 * test.random(3);
            for (u32 word = 0; word < 8; word += 4) test.set32(at + word, mem_read32(name + word));
            set(test, mesh_part::half_50, part, test.chance(90));
        }
        if (test.chance(30))
            for (u32 along = 0; along < 3; along++) {
                set(test, mesh_part::low_corner, part, along, (u32)test.random_between(-3000, 3000));
                set(test, mesh_part::high_corner, part, along, (u32)test.random_between(-3000, 3000));
            }
    }
    test.argument(0, one);
    test.argument(1, which);
}

void sector_and_line(RoutineCase& test) {
    test.argument(0, any_sector(test));
    test.argument(1, 9);
    test.argument(2, test.random(65536));                        // any number: the list only keeps it
    const u32 first_free = list_ends::first(ra(0x800B4500u));
    if (test.chance(10)) set(test, line_link::next, first_free, 0);   // it is the last that was left
}

void sector_and_kind(RoutineCase& test) {
    test.argument(0, any_sector(test));
    test.argument(1, test.random(sector::KINDS));
}

void sector_kind_and_thing(RoutineCase& test) {
    sector_and_kind(test);
    const std::vector<u32> things = different_things(test, 1);
    if (!test.skipped()) test.argument(2, things[0]);
}

void its_sector_and_thing(RoutineCase& test) {
    const std::vector<u32> things = different_things(test, 1);
    if (test.skipped()) return;
    test.argument(0, thing::sector(things[0]));
    test.argument(1, things[0]);
}

// It has moved, or it is in no sector yet, or it goes
void moved_thing(RoutineCase& test) {
    const std::vector<u32> things = different_things(test, 1);
    if (test.skipped()) return;
    if (test.chance(80)) set_any_place(test, things[0] + thing::POSITION);
    if (test.chance(20)) set(test, thing::sector, things[0], 0);
    test.argument(0, things[0]);
    test.argument(1, test.chance(20));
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
    {"level_bodies_begin", ra(0x80081480u), ANSWERS, nothing},
    {"level_bodies_shrink", ra(0x8008152Cu), NO_ANSWER, nothing},
    {"body_of_mesh", ra(0x800815E8u), ANSWERS, scenery_and_mesh},
    {"body_make_single", ra(0x80081BE0u), NO_ANSWER, thing_with_body},
    {"bodies_follow", ra(0x80081BE8u), NO_ANSWER, thing_with_body},
    {"bodies_follow_turned", ra(0x80081CDCu), NO_ANSWER, thing_with_body},
    {"ball_and_ball", ra(0x8007CC2Cu), ANSWERS, two_balls},
    {"ball_and_pillar", ra(0x8007F7BCu), ANSWERS, ball_and_pillar},
    {"ball_and_box", ra(0x8007FA10u), ANSWERS, ball_and_box},
    {"ball_and_line", ra(0x8007D0C8u), ANSWERS, ball_and_line},
    {"pillar_and_pillar", ra(0x8007CCD0u), ANSWERS, two_pillars},
    {"pillar_and_box", ra(0x8007DFC0u), ANSWERS, pillar_and_box},
    {"pillar_and_line", ra(0x8007FCB8u), ANSWERS, pillar_and_line},
    {"line_and_box", ra(0x8007D318u), ANSWERS, box_and_line},
    {"box_and_box", ra(0x8007E664u), ANSWERS, two_boxes},
    {"line_meets_body", ra(0x80080DE0u), ANSWERS, body_and_two_places},
    {"sector_of_place", ra(0x8006C3B8u), ANSWERS, any_place},
    {"sector_nearest", ra(0x8006C434u), ANSWERS, any_place},
    {"crate_at_place", ra(0x8006C4C8u), ANSWERS, place_near_crate},
    {"item_at_place", ra(0x8006C708u), ANSWERS, place_near_item},
    {"sector_list_around", ra(0x8006C948u), ANSWERS, sector_and_list},
    {"sector_ahead", ra(0x8006DF48u), NO_ANSWER, place_and_way},
    {"sector_list_within", ra(0x8006E5E8u), ANSWERS, place_and_reach},
    {"scenery_around", ra(0x8006E73Cu), ANSWERS, sector_with_scenery},
    {"sector_add_line", ra(0x8006E974u), NO_ANSWER, sector_and_line},
    {"sector_add", ra(0x8006E9D4u), NO_ANSWER, sector_kind_and_thing},
    {"sector_remove", ra(0x8006EA2Cu), NO_ANSWER, its_sector_and_thing},
    {"sector_count", ra(0x8006EC58u), ANSWERS, sector_and_kind},
    {"nearest_in_sector", ra(0x8006F38Cu), ANSWERS, sector_kinds_and_place},
    {"nearest_scenery_in_sector", ra(0x8006F454u), ANSWERS, sector_scenery_and_place},
    {"thing_change_sector", ra(0x80075994u), NO_ANSWER, moved_thing},
    {"thing_change_to_nearest_sector", ra(0x80075A48u), NO_ANSWER, moved_thing},
    // the last: with it a map larger than the game's stops being one until the next is loaded (map_size_reset). On such a map
    // only one step can be tried
    {"sectors_begin", ra(0x8006C32Cu), NO_ANSWER, nothing},
});

}  // namespace
