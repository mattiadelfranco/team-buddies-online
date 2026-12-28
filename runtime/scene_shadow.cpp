// scene_shadow.cpp - the shadow under a thing (scene_shadow.h). How dark it is the game says in ENG 8008EDC0; its soft round
// look and its place, a little away from the light, are the port's.
#include "scene_shadow.h"
#include "view_camera.h"
#include <algorithm>
#include <cmath>
#include <iterator>

namespace scene {
namespace {

// How dark it is, of all it can be
float darkness(const shots::Vector& at, s32 ground, Shade shade) {
    constexpr s32 DARKEST = 40, FAINT = 12, FADES_FROM = 200, UP_FOR_ONE_LESS = 64;
    if (shade == Shade::FAINT) return (float)FAINT / DARKEST;
    const s32 up = ground - at.y;
    if (up < 0) return 0;
    const s32 lost = up > FADES_FROM ? (up - FADES_FROM) / UP_FOR_ONE_LESS : 0;
    return (float)std::max(DARKEST - lost, 0) / DARKEST;
}

s32 ground_under(float x, float z) {
    const s32 half_width = (s32)MAP_HX, half_depth = (s32)MAP_HZ;
    return view_ours::height_under({std::clamp((s32)std::lround(x), -half_width, half_width - 1), 0,
                                    std::clamp((s32)std::lround(z), -half_depth, half_depth - 1)});
}

// Rings around the middle, each a share of the way out, and how dark the shadow is there
struct Ring { float out, dark; };
constexpr Ring RINGS[] = {{0, 1}, {0.16f, 1}, {0.62f, 0.655f}, {1, 0}};
constexpr u32 SIDES = 24;

struct Round { float x, z, radius, dark; };

Corner corner_of(const Round& round, const Ring& ring, u32 side) {
    constexpr float TURN = 6.2831853f;
    constexpr float TAKEN[] = {52, 58, 40};      // of red, green and blue, where it is darkest
    const float angle = TURN * (float)(side % SIDES) / SIDES, out = round.radius * ring.out;
    const float x = round.x + out * std::cos(angle), z = round.z + out * std::sin(angle);
    Corner corner = {{x, (float)ground_under(x, z), z}, {}};
    for (u32 i = 0; i < std::size(TAKEN); i++) corner.rgb[i] = (u8)(TAKEN[i] * round.dark * ring.dark);
    return corner;
}

} // namespace

void add_shadow(Drawing& drawing, const Who& who, const shots::Vector& at, float width, Shade shade) {
    constexpr float RADIUS = 0.6f, ASIDE = 0.14f;             // of the width; of the radius
    constexpr float FROM_LIGHT_X = 0.8915f, FROM_LIGHT_Z = 0.4529f;   // the light of the HD look (hd_model.cpp) on the level ground
    const float dark = darkness(at, ground_under((float)at.x, (float)at.z), shade);
    if (width <= 0 || dark <= 0) return;
    const float radius = width * RADIUS;
    const Round round = {(float)at.x + FROM_LIGHT_X * ASIDE * radius, (float)at.z + FROM_LIGHT_Z * ASIDE * radius, radius, dark};

    Triangles triangles;
    triangles.blend = Blend::TAKEN_AWAY;
    for (u32 side = 0; side < SIDES; side++)
        for (u32 ring = 0; ring + 1 < std::size(RINGS); ring++) {
            const Corner inner = corner_of(round, RINGS[ring], side), next_inner = corner_of(round, RINGS[ring], side + 1);
            const Corner outer = corner_of(round, RINGS[ring + 1], side), next_outer = corner_of(round, RINGS[ring + 1], side + 1);
            triangles.corners.insert(triangles.corners.end(), {inner, outer, next_outer});
            if (RINGS[ring].out > 0) triangles.corners.insert(triangles.corners.end(), {inner, next_outer, next_inner});
        }
    drawing.on_ground(who, std::move(triangles));
}

} // namespace scene
