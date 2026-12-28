// hd_squares.h - the HD ground of a view (hd_squares.cpp): the squares its scene has (scene.h), and where a camera sees them
#pragma once
#include "game/console/psx.h"
#include "game/hd/scene/scene_camera.h"
#include <functional>
#include <memory>
#include <vector>

namespace scene { struct Scene; }              // scene.h

// A corner of a square is told by a number: bit 0 one column on, bit 1 one row on (as k_hd_corners has them)
struct HdSquare {
    s16 number;
    u8 far_corner;                             // it is drawn as two triangles, and this corner is of the first of them only
    s16 height[4];                             // of its corners; up is negative
};
struct HdSquares { std::vector<HdSquare> all; }; // the farthest first: those drawn later cover the ones before

std::shared_ptr<const HdSquares> hd_squares_of(const scene::Scene& scene);

struct HdWorldPlace { double x, y, z; };            // in the game's units
struct HdSeen { double x, y, w; };             // in the view's own dots; w: how far ahead, not above 0: beside the camera or behind it
HdSeen hd_seen_by(const SceneCamera& camera, const HdWorldPlace& place);
HdWorldPlace hd_eye_of(const SceneCamera& camera); // where it is
float hd_ground_height(float x, float z);      // up is negative
HdWorldPlace hd_middle_of(const HdSquare& square);

using HdSeenAt = std::function<HdSeen(const HdWorldPlace&)>;
struct HdStretch { size_t from, until; };      // squares that follow one another
void hd_squares_draw(const HdSquares& squares, HdStretch stretch, const HdSeenAt& seen_at, float ox, float oy, const GpuDrawState& state);
