// physics_meet_test.cpp - test harness: the cases on which the routines of physics_meet.cpp, physics_line.cpp and
// physics_sight.cpp are compared with the game's own (routine_test.h): what a body, a place or a way meets in the battle.
#include "game/battle/physics/physics.h"
#include "game/recompiled/region.h"
#include "routine_test.h"
#include "game/battle/teams/teams.h"
#include <algorithm>

using shots::Vector;

namespace {

const u32 LINES_FREE = ra(0x800B4508u);                          // line_link, 300: what is not in use lies at the beginning
const u32 GROUND_END = ra(0x800BE7E4u), GROUND_SHAPES = ra(0x800BFED8u);
constexpr u32 LIST_BYTES = 4 * TOUCHES_MOST;
constexpr u32 ALL_KINDS = (1u << sector::KINDS) - 1;

template <class T> void set(RoutineCase& test, const Field<T>& field, u32 record, u32 value) {
    if constexpr (sizeof(T) == 2) test.set16(record + field.offset, value);
    else test.set32(record + field.offset, value);
}

void set_vector(RoutineCase& test, u32 at, const Vector& v) {
    test.set16(at, (u32)v.x);
    test.set16(at + 2, (u32)v.y);
    test.set16(at + 4, (u32)v.z);
}

Vector near(RoutineCase& test, const Vector& v, s32 along_ground, s32 up) {
    const auto apart = [&](s32 most) { return test.chance(20) ? 0 : test.random_between(-most, most); };
    const s32 x = apart(along_ground), y = apart(up), z = apart(along_ground);
    return {v.x + x, v.y + y, v.z + z};
}

u32 any_kinds(RoutineCase& test) {
    return test.chance(40) ? ALL_KINDS : test.chance(50) ? 1u << test.random(sector::KINDS) : test.random(ALL_KINDS + 1);
}

// Upright: a tilted pillar and a line are not as in the game (axis_of, physics_touch_line.cpp)
void set_upright_shape(RoutineCase& test, u32 the_body, s32 size) {
    const u32 shape = test.pick({body::BALL, body::PILLAR, body::BOX, body::BOX, body::NONE});
    const auto any = [&] { return 2 * test.random((u32)size); };
    set(test, body::shape, the_body, shape);
    set_vector(test, body::angles.at(the_body, 0), {0, test.chance(50) ? 0 : (s32)test.random(4096), 0});
    if (shape == body::BOX) {
        const s32 wide = (s32)any(), high = (s32)any(), deep = (s32)any();
        set_vector(test, body::box_sides.at(the_body, 0), {wide, high, deep});
    } else {
        const u32 radius = any() / 2;
        set(test, body::radius, the_body, radius);
        set(test, body::radius_squared, the_body, radius * radius);
        set(test, body::pillar_height, the_body, any());
    }
}

// A few things stand in the sector of this body, near it, and nothing is anywhere else. They are so few that the lists, in
// which each can be with every part it has, never get full: the game goes on writing then, and ours stops (TOUCHES_MOST)
void pile_up(RoutineCase& test, u32 the_body) {
    const u32 its_sector = physics::sector_at(physics::middle_of(the_body));
    if (!its_sector) return test.skip();
    std::vector<u32> all;
    for (u32 i = 0; i < MAP_NS; i++) {
        physics::for_each_in(physics::sector_numbered(i), ALL_KINDS, [&](u32 one) { all.push_back(one); });
        for (u32 kind = 0; kind < sector::KINDS; kind++) test.set32(sector::first.at(physics::sector_numbered(i), kind), 0);
    }
    constexpr size_t A_FEW = TOUCHES_MOST / 4;
    all.resize(std::min(all.size(), A_FEW));
    const u32 kind = test.random(sector::KINDS);
    u32 next = 0;
    for (const u32 one : all) {
        set(test, thing::next_in_sector, one, next);
        next = one;
        if (one + thing::BODY != the_body) set_vector(test, one + thing::BODY + body::POSITION, near(test, physics::middle_of(the_body), 100, 100));
    }
    test.set32(sector::first.at(its_sector, kind), next);
}

// The body of a thing as the second argument, brought near that of another. Some touch much
std::vector<u32> body_among_things(RoutineCase& test) {
    const std::vector<u32> things = different_things(test, 4);
    if (test.skipped()) return things;
    const u32 one = things[0] + thing::BODY, other = things[1] + thing::BODY;
    set_vector(test, one + body::POSITION, near(test, physics::middle_of(other), 700, 300));
    if (test.chance(80)) set_upright_shape(test, one, test.pick({200, 600, 600, 16000}));
    for (u32 i = 1; i < 4; i++)
        if (test.chance(30)) set_upright_shape(test, things[i] + thing::BODY, 500);
    if (test.chance(30)) {                                       // two more bodies as its parts, off their own things
        set(test, body::next, one, things[2] + thing::BODY);
        set(test, body::next, things[2] + thing::BODY, test.chance(50) ? things[3] + thing::BODY : 0);
        for (u32 i = 2; i < 4; i++) set_vector(test, things[i] + thing::BODY + body::POSITION, near(test, physics::middle_of(other), 700, 300));
    }
    if (test.chance(10)) pile_up(test, one);
    test.argument(0, any_kinds(test));
    test.argument(1, one);
    test.argument(2, LINES_FREE);
    return things;
}

void body_and_list(RoutineCase& test) { body_among_things(test); }

void body_list_and_parts(RoutineCase& test) {
    const std::vector<u32> things = body_among_things(test);
    if (test.skipped()) return;
    test.argument(3, test.random(2));
    if (test.chance(10) && shots::kind_of_thing(&g_cpu, things[0]) == KIND_UNIT)
        set(test, unit_type::number, unit::type(things[0]), unit_type::BUDDY_GHOST);
}

void body_and_two_lists(RoutineCase& test) {
    body_among_things(test);
    test.argument(3, LINES_FREE + LIST_BYTES);
    test.argument(4, test.chance(95) ? 3 : test.random(5));
}

void place_list_and_thing(RoutineCase& test) {
    const std::vector<u32> things = different_things(test, 3);
    if (test.skipped()) return;
    const u32 place = things[1] + thing::POSITION;
    set_vector(test, place, near(test, physics::middle_of(things[0] + thing::BODY), test.pick({10, 100, 9000}), 50));
    if (test.chance(10)) pile_up(test, things[0] + thing::BODY);
    test.argument(0, any_kinds(test));
    test.argument(1, place);
    test.argument(2, LINES_FREE);
    test.argument(3, test.pick({0u, 0u, things[0], things[2]}));
}

// ---------------------------------------------------------------- ways
// One of the corners at which the ground ends, with the shape it is of and its place
struct Corner { u32 shape = 0, corner = 0; Vector place = {0, 0, 0}; };
Corner any_corner(RoutineCase& test) {
    std::vector<u32> lines;
    for (u32 i = 0; i < MAP_NS; i++)
        for (u32 link = list_ends::first(physics::sector_numbered(i) + sector::LINES); link; link = line_link::next(link)) lines.push_back(line_link::line(link));
    if (lines.empty()) return {};
    const u32 line = test.pick(lines);
    if (!ground_line::count(line)) return {};
    const u32 shape = mem_read32(GROUND_SHAPES) + ground_line::shape(line) * ground_shape::SIZE;
    const u32 corner = line + ground_line::CORNERS + test.random(ground_line::count(line)) * ground_corner::SIZE;
    return {shape, corner, shots::vector_at(ground_shape::points(shape) + ground_corner::point(corner) * position::SIZE)};
}

// A square of high ground of our own around a place, for the maps that have none: its record, its corners and the ways off it
// are where the links that are not in use lie. -> one of the corners
Corner raise_ground(RoutineCase& test, const Vector& middle) {
    constexpr u32 CORNERS = 4;
    const u32 its_sector = physics::sector_at(middle);
    if (!its_sector) return {};
    const u32 shape = LINES_FREE, points = shape + 32, outwards = points + CORNERS * position::SIZE;
    const u32 line = outwards + CORNERS * position::SIZE, links = line + 32;
    const s32 half = test.pick({500, 3000, 9000});
    const s32 corner_x[CORNERS] = {-1, 1, 1, -1}, corner_z[CORNERS] = {-1, -1, 1, 1};
    const s32 out_x[CORNERS] = {0, 1, 0, -1}, out_z[CORNERS] = {-1, 0, 1, 0};
    const auto on_map = [](s32 v, u32 half_map) { return std::clamp(v, -(s32)half_map, (s32)half_map - 1); };
    const auto place_of = [&](u32 i) {
        return Vector{on_map(middle.x + corner_x[i] * half, MAP_HX), 0, on_map(middle.z + corner_z[i] * half, MAP_HZ)};
    };
    test.set32(GROUND_SHAPES, shape);
    set(test, ground_shape::points, shape, points);
    set(test, ground_shape::outwards, shape, outwards);
    test.set32(line, CORNERS << 16);                             // ground_line: the first shape, so many corners
    for (u32 i = 0; i < CORNERS; i++) {
        set_vector(test, points + i * position::SIZE, place_of(i));
        set_vector(test, outwards + i * position::SIZE, {out_x[i] * 4096, 0, out_z[i] * 4096});
        test.set32(line + ground_line::CORNERS + i * ground_corner::SIZE, i | (i + 1) % CORNERS << 8);
    }
    const physics::Sectors around = physics::sectors_around(its_sector);
    for (u32 i = 0; i < around.count; i++) {
        const u32 link = links + i * line_link::SIZE;
        set(test, line_link::next, link, 0);
        set(test, line_link::line, link, line);
        set(test, list_ends::first, around.at[i] + sector::LINES, link);
        set(test, list_ends::last, around.at[i] + sector::LINES, link);
    }
    const u32 any = test.random(CORNERS);
    return {shape, line + ground_line::CORNERS + any * ground_corner::SIZE, place_of(any)};
}

// A tilted pillar and a line are not as in the game (axis_of, physics_touch_line.cpp): none is left in the battle
void stand_pillars_upright(RoutineCase& test) {
    for (u32 i = 0; i < MAP_NS; i++)
        physics::for_each_in(physics::sector_numbered(i), ALL_KINDS, [&](u32 one) {
            const u32 the_body = one + thing::BODY;
            if (body::shape(the_body) == body::PILLAR && physics::is_tilted(the_body)) set_vector(test, body::angles.at(the_body, 0), {0, 0, 0});
        });
}

// Two places as the second and third argument, with something between them or not
struct Way { std::vector<u32> things; Corner corner; };
Way any_way(RoutineCase& test, u32 first_argument) {
    const std::vector<u32> things = different_things(test, 4);
    if (test.skipped()) return {};
    const u32 from = things[2] + thing::POSITION, to = things[3] + thing::POSITION;
    stand_pillars_upright(test);
    const Vector goal = physics::middle_of(things[0] + thing::BODY);
    Corner corner = any_corner(test);
    if (!corner.corner) corner = raise_ground(test, goal);
    Vector begins = near(test, goal, test.pick({1500, 6000, 6000, 30000}), 400), ends = near(test, goal, test.pick({300, 6000, 15000}), 400);
    if (corner.corner && test.chance(50)) {
        const Vector there = corner.place;
        begins = near(test, there, 3000, 0);
        ends = test.chance(50) ? Vector{2 * there.x - begins.x + test.random_between(-300, 300), 0, 2 * there.z - begins.z} : near(test, there, 3000, 0);
        if (test.chance(10)) ends.x = begins.x;
        if (test.chance(10)) ends.z = begins.z;
    }
    set_vector(test, from, begins);
    set_vector(test, to, ends);
    for (u32 i = 0; i < 2; i++)
        if (test.chance(30)) set_upright_shape(test, things[i] + thing::BODY, 500);
    if (test.chance(20)) set(test, body::next, things[0] + thing::BODY, things[1] + thing::BODY);
    test.argument(first_argument, from);
    test.argument(first_argument + 1, to);
    return {things, corner};
}

void kinds_way_and_thing(RoutineCase& test) {
    const std::vector<u32> things = any_way(test, 1).things;
    if (test.skipped()) return;
    test.argument(0, any_kinds(test) | (test.chance(30) ? physics::AS_HIGH_AS_IT_IS : 0));
    test.argument(3, test.pick({0u, 0u, things[0]}));
    test.argument(4, (u32)test.pick({-512, -100, 0}));
}

// It follows the high ground that is noted, one that the way crosses more often than not
void way_past_ground_end(RoutineCase& test) {
    const Corner corner = any_way(test, 0).corner;
    if (test.skipped()) return;
    if (!corner.corner) return test.skip();
    set(test, ground_end::shape, GROUND_END, corner.shape);
    set(test, ground_end::from_share, GROUND_END, test.pick({0u, 100u, 600u, 0x7FFFu}));
    set(test, ground_end::to_share, GROUND_END, test.pick({0u, 100u, 300u, 0x8000u}));
}

// ---------------------------------------------------------------- the picture
// The game's routine finds how the last view was made ready in the console's geometry unit
void make_ready_as_last(u32 the_view) {
    constexpr u32 MIDDLE_X = 24, MIDDLE_Y = 25, DISTANCE = 26, A_DOT = 0x10000;
    const u32 part = view::picture(the_view);
    gte_write_ctrl(MIDDLE_X, (u32)(view_picture::wide(part) / 2) * A_DOT);
    gte_write_ctrl(MIDDLE_Y, (u32)(view_picture::high(part) / 2) * A_DOT);
    gte_write_ctrl(DISTANCE, view_picture::distance(part));
}

void view_kinds_and_place(RoutineCase& test) {
    const std::vector<u32> things = different_things(test, 2);
    if (test.skipped()) return;
    const u32 the_view = view_at(0), one = things[0], place = things[1] + thing::POSITION;
    make_ready_as_last(the_view);
    const Vector middle = physics::middle_of(one + thing::BODY);
    set_vector(test, place, near(test, middle, 800, 100));
    if (test.chance(80)) {                                       // the camera sees it more or less ahead
        const u32 the_camera = view::camera(the_view);
        set_vector(test, the_camera + camera::POSITION, {middle.x + test.random_between(-100, 100), middle.y - 100, middle.z - 1500});
        set_vector(test, camera::angles.at(the_camera, 0), {0, 0, 0});
    }
    const u32 hidden = test.random(5);
    const u32 kind = shots::kind_of_thing(&g_cpu, one);
    if (kind == KIND_UNIT && !hidden) set(test, unit::effect_flags, one, unit::OUT_OF_SIGHT);
    if (kind == KIND_UNIT && hidden == 1) set(test, unit::body_flags, one, 0);
    if (kind == KIND_VEHICLE && !hidden) set(test, vehicle::effect_flags, one, unit::OUT_OF_SIGHT);
    if (kind == KIND_SCENERY && !hidden) set(test, scenery::flags, one, scenery::NO_TARGET);
    if (kind == KIND_CRATE && !hidden) set(test, crate::holder, one, one);
    test.argument(0, test.chance(97) ? the_view : 0);
    test.argument(1, any_kinds(test));
    test.argument(2, place);
}

const RoutineTests tests(OURS_PHYSICS, {
    {"things_touched", ra(0x8006CA58u), ANSWERS, body_and_list},
    {"bodies_touched", ra(0x8006CD34u), ANSWERS, body_list_and_parts},
    {"pairs_touched", ra(0x8006D21Cu), ANSWERS, body_and_two_lists},
    {"things_at_place", ra(0x8006DAACu), ANSWERS, place_list_and_thing},
    {"thing_on_line", ra(0x8006E120u), ANSWERS, kinds_way_and_thing},
    {"first_on_way", ra(0x8006E238u), ANSWERS, kinds_way_and_thing},
    {"ground_ends_on_way", ra(0x8006E4C4u), NO_ANSWER, way_past_ground_end},
    {"thing_in_sight", ra(0x8006DBBCu), ANSWERS, view_kinds_and_place},
});

}  // namespace
