// scene_shadow.cpp - the shadow under a thing (scene_shadow.h). How dark it is the game says in ENG 8008EDC0; its soft round
// look and its place, a little away from the light, are the port's.
#include "scene_shadow.h"
#include "hd_squares.h"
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

struct OnLevel { float x, z; };

// The game's shadow is a flat picture that faces the camera, half as high as it is wide. On the ground that is a round as wide,
// and as deep as it has to be to look half as high from there
struct Round { float x, z, radius, depth; OnLevel away, across; float dark; };

Round round_seen(const Scene& scene, float x, float z, float height, float radius) {
    constexpr float HIGH = 0.5f, DEEPEST = 2;    // of its radius; seen from low down it would have no end
    const HdWorldPlace eye = hd_eye_of(scene.camera);
    const float to_x = x - (float)eye.x, to_y = height - (float)eye.y, to_z = z - (float)eye.z;
    const float along = std::max(std::hypot(to_x, to_z), 1.f), down = std::max(to_y, 0.f) / std::hypot(along, to_y);
    const OnLevel away = {to_x / along, to_z / along};
    return {x, z, radius, radius * HIGH / std::max(down, HIGH / DEEPEST), away, {away.z, -away.x}, 0};
}

Corner corner_of(const Round& round, const Ring& ring, u32 side) {
    constexpr float TURN = 6.2831853f;
    constexpr float TAKEN[] = {52, 58, 40};      // of red, green and blue, where it is darkest
    const float angle = TURN * (float)(side % SIDES) / SIDES;
    const float across = round.radius * ring.out * std::cos(angle), away = round.depth * ring.out * std::sin(angle);
    const float x = round.x + across * round.across.x + away * round.away.x, z = round.z + across * round.across.z + away * round.away.z;
    Corner corner = {{x, (float)ground_under(x, z), z}, {}};
    for (u32 i = 0; i < std::size(TAKEN); i++) corner.rgb[i] = (u8)(TAKEN[i] * round.dark * ring.dark);
    return corner;
}

} // namespace

void add_shadow(const Scene& scene, Drawing& drawing, const Who& who, const Shadow& shadow) {
    constexpr float RADIUS = 0.6f, ASIDE = 0.14f;             // of the width; of the radius
    constexpr OnLevel FROM_LIGHT = {0.8915f, 0.4529f};      // the light of the HD look (hd_model.cpp) on the level ground
    const float x = (float)shadow.at.x, z = (float)shadow.at.z, radius = shadow.width * RADIUS;
    const s32 ground = ground_under(x, z);
    const float dark = darkness(shadow.at, ground, shadow.shade);
    if (radius <= 0 || dark <= 0) return;
    Round round = round_seen(scene, x + FROM_LIGHT.x * ASIDE * radius, z + FROM_LIGHT.z * ASIDE * radius, (float)ground, radius);
    round.dark = dark;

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
