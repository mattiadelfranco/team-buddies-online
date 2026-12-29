// scene_place.cpp - where a thing of the scene is (scene_place.h)
#include "scene_place.h"
#include "game/battle/memory/game_records.h"
#include "game/battle/weapons/shots.h"
#include <cmath>

namespace scene {
namespace {

constexpr double ONE = 4096;
constexpr u32 AXES = 3, WHERE = 3;                 // the rows, the first columns; the last column

}

Place place_at(const shots::Vector& position) {
    return {{{1, 0, 0, (double)position.x}, {0, 1, 0, (double)position.y}, {0, 0, 1, (double)position.z}}};
}

Place place_turned(u32 its_turn, const shots::Vector& position) {
    Place place = place_at(position);
    for (u32 row = 0; row < AXES; row++)
        for (u32 column = 0; column < AXES; column++) place.m[row][column] = matrix::turn(its_turn, row * AXES + column) / ONE;
    return place;
}

Place place_of_bone(u32 bone) { return place_turned(bone, {matrix::move(bone, 0), matrix::move(bone, 1), matrix::move(bone, 2)}); }

Place operator*(const Place& outer, const Place& inner) {
    Place place;
    for (u32 row = 0; row < AXES; row++) {
        const double (&from)[4] = outer.m[row];
        for (u32 column = 0; column <= WHERE; column++)
            place.m[row][column] = from[0] * inner.m[0][column] + from[1] * inner.m[1][column] + from[2] * inner.m[2][column];
        place.m[row][WHERE] += from[WHERE];
    }
    return place;
}

Place place_by_angles(const shots::Vector& angles, const shots::Vector& position) {
    constexpr double TO_RADIANS = 2 * 3.14159265358979323846 / ONE;   // a whole turn is 4096
    const double sine_x = std::sin(angles.x * TO_RADIANS), cosine_x = std::cos(angles.x * TO_RADIANS);
    const double sine_y = std::sin(angles.y * TO_RADIANS), cosine_y = std::cos(angles.y * TO_RADIANS);
    const double sine_z = std::sin(angles.z * TO_RADIANS), cosine_z = std::cos(angles.z * TO_RADIANS);
    const Place around_x = {{{1, 0, 0, (double)position.x}, {0, cosine_x, -sine_x, (double)position.y}, {0, sine_x, cosine_x, (double)position.z}}};
    const Place around_y = {{{cosine_y, 0, sine_y, 0}, {0, 1, 0, 0}, {-sine_y, 0, cosine_y, 0}}};
    const Place around_z = {{{cosine_z, -sine_z, 0, 0}, {sine_z, cosine_z, 0, 0}, {0, 0, 1, 0}}};
    return around_x * around_y * around_z;
}

Place place_upright(const Direction& position, double angle) {
    const double sine = std::sin(angle), cosine = std::cos(angle);
    return {{{cosine, 0, sine, position.x}, {0, -1, 0, position.y}, {sine, 0, -cosine, position.z}}};
}

Place place_pointing(const Direction& position, const Direction& way) {
    constexpr double NEARLY_UPRIGHT = 0.95;        // then the other axes are taken from the map's side, not from the height
    const Direction beside = std::fabs(way.y) < NEARLY_UPRIGHT ? Direction{0, -1, 0} : Direction{1, 0, 0};
    const auto across = [](const Direction& a, const Direction& b) { return Direction{b.y * a.z - b.z * a.y, b.z * a.x - b.x * a.z, b.x * a.y - b.y * a.x}; };
    Direction right = across(way, beside);
    const double length = std::sqrt(right.x * right.x + right.y * right.y + right.z * right.z);
    right = {right.x / length, right.y / length, right.z / length};
    const Direction front = across(way, right);
    return {{{right.x, way.x, front.x, position.x}, {right.y, way.y, front.y, position.y}, {right.z, way.z, front.z, position.z}}};
}

Place enlarged(Place place, double times) {
    for (auto& row : place.m)
        for (u32 column = 0; column < AXES; column++) row[column] *= times;
    return place;
}

Place moved(Place place, const Direction& way) {
    place.m[0][WHERE] += way.x;
    place.m[1][WHERE] += way.y;
    place.m[2][WHERE] += way.z;
    return place;
}

// The camera's rows hold its three axes, mixed with the middle of the picture and how far away it lies (camera_of, scene.cpp).
// An axis is not one long: the game draws half as many lines as a square picture would need. So it is divided by its length twice
Direction as_seen(const SceneCamera& camera, const Direction& way) {
    double axes[AXES][AXES];                       // to the right, down, away
    for (u32 column = 0; column < AXES; column++) {
        const double away = camera.m[2][column] * ONE;
        axes[0][column] = (camera.m[0][column] * ONE - away * camera.middle[0]) / (camera.reach * camera.wide);
        axes[1][column] = (camera.m[1][column] * ONE - away * camera.middle[1]) / camera.reach;
        axes[2][column] = away;
    }
    const double so_far[AXES] = {way.x, way.y, way.z};
    double along[AXES] = {};
    for (u32 axis = 0; axis < AXES; axis++) {
        const double (&its)[AXES] = axes[axis];
        const double squared = its[0] * its[0] + its[1] * its[1] + its[2] * its[2];
        for (u32 column = 0; column < AXES; column++) along[column] += its[column] * so_far[axis] / squared;
    }
    return {along[0], along[1], along[2]};
}

} // namespace scene
