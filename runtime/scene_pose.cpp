// scene_pose.cpp - where each part of a unit is (scene_pose.h). The game puts the same together as it draws: ENG 80097B58 for a
// Buddy, ENG 8009CFAC for the other bodies.
#include "scene_pose.h"
#include "game_records.h"
#include "region.h"
#include "units.h"
#include <cmath>

namespace scene {
namespace {

constexpr u32 AXES = 3, MOVE = 3;              // the column of a matrix that moves
constexpr double ONE = 4096;                   // 1 in the game's matrices and shares
constexpr Place AS_IT_IS = {{{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}}};

Place turned_by(const Fields<s16>& turn, u32 record) {
    Place place = AS_IT_IS;
    for (u32 k = 0; k < AXES * AXES; k++) place.m[k / AXES][k % AXES] = turn(record, k) / ONE;
    return place;
}

Place moved(double x, double y, double z) { return {{{1, 0, 0, x}, {0, 1, 0, y}, {0, 0, 1, z}}}; }
Place stretched(double x, double y, double z) { return {{{x, 0, 0, 0}, {0, y, 0, 0}, {0, 0, z, 0}}}; }

// Two types of unit float: they go up and down in the air, only in the picture
double floats_at(u32 a_unit) {
    const u32 FLOATING[] = {5, 39};
    const u32 kind = unit_type::number(unit::type(a_unit));
    if (kind != FLOATING[0] && kind != FLOATING[1]) return 0;
    const u32 BATTLE_TIME = ra(0x800C0490u);   // in thousandths of a second
    constexpr double TURN = 4096, TURN_OF_A_MILLISECOND = 2, HALF_THE_WAY = 64, RADIANS = 2 * 3.14159265358979323846;
    const double angle = std::fmod(mem_read32(BATTLE_TIME) * TURN_OF_A_MILLISECOND, TURN) / TURN * RADIANS;
    return -(std::sin(angle) + 1) * HALF_THE_WAY;
}

// Pulled up it gets thin, and flat it gets wide
Place pulled_up(u32 a_unit) {
    const double up = unit::lean(a_unit, unit::LEAN_UP) / ONE;
    return stretched(1 - up, 1 + up, 1 - up);
}

// Pulled over to a side, unless it is pulled up
Place pulled_over(u32 a_unit) {
    Place place = AS_IT_IS;
    if (unit::lean(a_unit, unit::LEAN_UP)) return place;
    place.m[0][1] = unit::lean(a_unit, unit::LEAN_X) / ONE;
    place.m[2][1] = unit::lean(a_unit, unit::LEAN_Z) / ONE;
    return place;
}

// The way a body grows as it is pumped up, in the axes of the unit
Place pumped_up(u32 a_unit, u32 sort) {
    const double more = unit::swollen(a_unit) / ONE;
    if (!more) return AS_IT_IS;
    const double size = 1 + more;
    if (sort == moveset::BUDDY_BODY) return stretched(size, more > 1 ? (1 + more) / 2 : 1, size);
    return sort == moveset::OTHER_BODY ? stretched(size, 1, size) : stretched(size, size, 1);
}

// Tilted round a point that stays where it is
Place tilted_round(const Place& tilt, const Fields<s16>& point, u32 record) {
    const double x = point(record, 0), y = point(record, 1), z = point(record, 2);
    return combined(moved(x, y, z), combined(tilt, moved(-x, -y, -z)));
}

bool is_leg(u32 bone) { return bone >= LEFT_HEEL && bone <= RIGHT_TOES; }

} // namespace

Place combined(const Place& outer, const Place& inner) {
    Place both;
    for (u32 row = 0; row < AXES; row++) {
        for (u32 column = 0; column <= AXES; column++) {
            both.m[row][column] = column == MOVE ? outer.m[row][MOVE] : 0;
            for (u32 k = 0; k < AXES; k++) both.m[row][column] += outer.m[row][k] * inner.m[k][column];
        }
    }
    return both;
}

Place place_at(u32 its_matrix) {
    Place place = turned_by(matrix::turn, its_matrix);
    for (u32 row = 0; row < AXES; row++) place.m[row][MOVE] = matrix::move(its_matrix, row);
    return place;
}

UnitPose::UnitPose(u32 a_unit) : unit_(a_unit) {
    const u32 its_figure = unit::skeleton(a_unit);
    own_parts_ = mesh::parts(model::mesh(figure::model(its_figure)));
    bones_ = figure::bones(its_figure);
    const u32 sort = moveset::body_sort(unit_type::moves(unit::type(a_unit)));
    is_buddy_ = sort == moveset::BUDDY_BODY;

    const double height = is_buddy_ ? floats_at(a_unit) : 0;
    const Place stands = combined(moved(unit::x(a_unit), unit::y(a_unit) + height, unit::z(a_unit)), pulled_up(a_unit));
    const Place leans = combined(stands, pulled_over(a_unit));
    legs_ = combined(is_buddy_ ? stands : leans, turned_by(unit::turned, a_unit));   // a Buddy's feet stay under it
    chest_ = is_buddy_ ? combined(leans, turned_by(unit::body_turn, a_unit)) : legs_;
    body_ = combined(chest_, pumped_up(a_unit, sort));
    aiming_arm_ = chest_;
    if (is_buddy_) {
        const u32 its_palm = own_parts_ + RIGHT_PALM * mesh_part::SIZE;
        aiming_arm_ = combined(chest_, tilted_round(turned_by(unit::aim_tilt, a_unit), mesh_part::middle, its_palm));
    }
}

// What makes no move lies as it does at rest. The legs of a Buddy make moves of their own
bool UnitPose::has_bone(u32 bone) const {
    if (!bones_) return false;
    return is_buddy_ && is_leg(bone) ? unit::busy(unit_, unit::LEGS) != 0 : unit::frame(unit_, unit::UPPER) >= 0;
}

const Place& UnitPose::frame_of(u32 bone) const {
    if (!is_buddy_) return bone == unit::back_bone(unit_) ? body_ : legs_;
    if (is_leg(bone)) return legs_;
    if (bone == BODY_BONE) return body_;
    return bone == RIGHT_PALM || bone == RIGHT_FINGERS ? aiming_arm_ : chest_;
}

Place UnitPose::of(u32 bone, u32 its_part) const {
    return combined(frame_of(bone), place_at(has_bone(bone) ? bones_ + bone * bone::SIZE : its_part + mesh_part::AT_REST));
}

Place UnitPose::of_own(u32 part) const { return of(part, own_parts_ + part * mesh_part::SIZE); }

// It goes by the bones as soon as the upper body makes a move, the legs' too
Place UnitPose::of_second_model(u32 bone, u32 its_part) const {
    const bool makes_a_move = bones_ && unit::frame(unit_, unit::UPPER) >= 0;
    const Place stands = combined(moved(unit::x(unit_), unit::y(unit_), unit::z(unit_)), turned_by(unit::turned, unit_));
    return combined(stands, place_at(makes_a_move ? bones_ + bone * bone::SIZE : its_part + mesh_part::AT_REST));
}

} // namespace scene
