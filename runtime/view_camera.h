// view_camera.h - shared by the files of the view family (view_*.cpp): how a view's camera moves.
#pragma once
#include "shots.h"   // Vector
#include <optional>

namespace view_ours {

// ---- the ground (view_ground.cpp)
s32 height_under(const shots::Vector& place);
// The first ground found that a line from 256 over one place to another goes into
std::optional<shots::Vector> ground_between(const shots::Vector& from, const shots::Vector& to);
void show_ground_in_way(CPU* c, const shots::Vector& ground);

// ---- the camera (view_camera.cpp)
// Whether the picture is drawn: only then the ground in the camera's way is shown
enum Picture { IS_DRAWN, NOT_DRAWN };
// One step of a camera (camera) after what it follows, 0 for nothing. It leaves the view's matrices as well.
void move_camera(CPU* c, u32 the_camera, u32 followed, Picture picture);

}
