// scene_painted_solid.h - a solid of the port's made of painted faces (scene_face_look.h): the faces with their paintings on one
// sheet, and the black line around them.
#pragma once
#include "scene_face_look.h"
#include <memory>
#include <vector>

namespace scene {

// The triangles of a face of 3 or 4 corners, by its corners' numbers: a face has two fewer than it has corners. The faces are
// seen from the side where these go around as HdSolid::one_sided says; their corners' normals do not tell it: on a sharp edge
// some of the disc's point away from their own face
struct Triangle { u32 corners[3]; };
constexpr Triangle TRIANGLES[2] = {{{0, 2, 1}}, {{2, 3, 1}}};

std::unique_ptr<HdSolid> solid_of_faces(std::vector<PaintedFace> faces, Paintings& paintings);

}
