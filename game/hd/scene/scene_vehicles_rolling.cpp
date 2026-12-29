// scene_vehicles_rolling.cpp - what goes round on a vehicle that moves (scene_vehicles_rolling.h)
#include "scene_vehicles_rolling.h"
#include "game/battle/memory/game_records.h"
#include "game/battle/weapons/shots.h"
#include <algorithm>
#include <cmath>
#include <unordered_map>

namespace scene {
namespace {

constexpr u32 AXES = 3, MOVE = 3, HEIGHT = 1, AHEAD = 2;

bool is_wheel(u32 one, u32 part) {
    const u32 species = vehicle::species(one);
    if (species != vehicle::TWO_WHEELS && species != vehicle::FOUR_WHEELS) return false;
    for (u32 wheel = 0; wheel < vehicle_type::wheel_parts.count; wheel++)
        if ((s32)part == vehicle_type::wheel_parts(vehicle::type(one), wheel)) return true;
    return false;
}

// How far a vehicle's wheels have rolled, back is less. The game does not count it, so it is kept here from picture to picture: the one
// thing of the drawing that is, and nothing else reads it
double wheels_gone(u32 one) {
    struct Way { shots::Vector last; double gone; };
    static std::unordered_map<u32, Way> s_ways;    // by its place in the memory, of which there are only so many
    const shots::Vector now = shots::vector_at(one + thing::POSITION);
    const Place turned = place_turned(thing::turned.at(one, 0), now);
    Way& way = s_ways.insert({one, {now, 0}}).first->second;
    const double moved[AXES] = {(double)now.x - way.last.x, (double)now.y - way.last.y, (double)now.z - way.last.z};
    double ahead = 0;
    for (u32 row = 0; row < AXES; row++) ahead += moved[row] * turned.m[row][AHEAD];
    constexpr double LEAP = 512;                   // it was put there: another vehicle, another battle
    constexpr double MOST = 48;                    // faster, and the marks on a tyre would seem to go back, as a cart's in a film
    if (std::fabs(ahead) < LEAP) way.gone += std::clamp(ahead, -MOST, MOST);
    way.last = now;
    return way.gone;
}

}

Place rolled(const PlacedPart& part) {
    if (!is_wheel(part.who.at, part.who.part)) return part.place;
    const u32 its_mesh = model::mesh_at(figure::model(vehicle::model(part.who.at)), 0);
    const Place at_rest = place_of_bone(mesh::parts(its_mesh) + mesh_part::SIZE * part.who.part + mesh_part::AT_REST);
    const double radius = std::fabs(at_rest.m[HEIGHT][MOVE]);   // it stands on the ground, where the model's height is 0
    constexpr double LEAST = 32;                   // a ski lies there: it slides
    if (radius < LEAST) return part.place;
    const double angle = wheels_gone(part.who.at) / radius, sine = std::sin(angle), cosine = std::cos(angle);
    const double roll[AXES][AXES] = {{1, 0, 0}, {0, cosine, sine}, {0, -sine, cosine}};   // in the vehicle's axes: its top goes ahead
    Place in_part = place_at({0, 0, 0});           // the same turn in the axes of the wheel's own model
    for (u32 row = 0; row < AXES; row++) for (u32 column = 0; column < AXES; column++) {
        in_part.m[row][column] = 0;
        for (u32 i = 0; i < AXES; i++) for (u32 j = 0; j < AXES; j++)
            in_part.m[row][column] += at_rest.m[i][row] * roll[i][j] * at_rest.m[j][column];
    }
    return part.place * in_part;
}

double track_gone(const PlacedPart& part) {
    constexpr double SLOWER = 3;                   // a tank goes on by about a pad in a step: they would seem to stand still
    const u32 one = part.who.at;
    if (vehicle::species(one) != vehicle::TRACKS) return 0;
    for (u32 track = 0; track < vehicle_type::track_parts.count; track++)
        if ((s32)part.who.part == vehicle_type::track_parts(vehicle::type(one), track)) return tracked::at(one, track) / SLOWER;
    return 0;
}

}
