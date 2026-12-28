// hd_solid.h - trial of the HD look (TB_HD): vectors, and the power-ups as solids (hd_solid.cpp) for hd_effect.cpp
#pragma once
#include "hd_kept.h"
#include <array>
#include <cmath>
#include <vector>

namespace hd {

struct V3 { float x, y, z; };
struct Rgb { float r, g, b; };
inline V3 operator+(V3 a, V3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline V3 operator-(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline V3 operator*(V3 a, float k) { return {a.x * k, a.y * k, a.z * k}; }
inline float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline V3 cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline float len(V3 a) { return std::sqrt(dot(a, a)); }
inline V3 unit(V3 a) { const float l = len(a); return l > 0 ? a * (1 / l) : V3{0, 0, 1}; }
inline Rgb mix(Rgb a, Rgb b, float t) { return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t}; }
inline Rgb hex(unsigned c) { return {(float)(c >> 16 & 255), (float)(c >> 8 & 255), (float)(c & 255)}; }

using P2 = std::array<float, 2>;
struct Tri { V3 p[3], n[3], face; int part; bool ink; }; // face: its plane's direction; ink: the far side of a part grown, seen from inside
struct Part { Rgb c; float low; };                       // its colour, and the light where it is turned away
struct Hull { std::vector<V3> p, out; std::vector<std::array<int, 3>> t; std::vector<V3> face; }; // corners and where each moves when the part grows
struct Node { std::vector<int> t; V3 n; float d; int front = -1, back = -1; }; // triangles in one plane; what lies on either side
struct Solid {
    std::vector<Tri> t;
    std::vector<Part> parts;
    std::vector<Hull> hulls;
    std::vector<Node> tree;                              // far to near from any eye, exactly
    void order(V3 eye, std::vector<int>& out) const;
};

Solid slab(const std::vector<P2>& outline, float depth, float bevel);
enum Power { SPEED_UP, GUN_FRENZY, PUMPED_UP, AMMO_CACHE, SHIELD, JET_PACK, ROCKET_BOOTS, BIG_SLAP, BASE_REPAIR, TELEPORTER, SUPER_VISION, RANDOM, HEART, AMMO, ROUND,
    BANANA_SKIN, DROPPINGS, NEWSPAPERS, CAN, // the rubbish of That's Rubbish, in the order the game counts it
    STAR, SPIKE, BOLT, ROCKET, GRENADE, BULLET, POWERS }; // and what effects have: 1 high the first ones
// What is drawn of a solid, which has to outlive that, `seen` like that and looked at from `eye` in its own axes: a line round all
// of it, then its faces from far to near. false: some of it is not before the camera, and nothing is
bool solid_show(const Solid& solid, const HdBodySeen& seen, V3 eye, HdShown& shown);
const Solid& power_up(int which); // about 2 units high, its middle at 0, its front to +z, up +y

} // namespace hd
