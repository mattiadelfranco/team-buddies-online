// view_camera.h - shared by the files of the view family (view_*.cpp): how a view's camera moves.
#pragma once
#include "game/battle/weapons/shots.h"   // Vector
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
void set_mode(u32 the_camera, u32 mode);           // camera::Mode
// One step of a camera (camera) after what it follows, 0 for nothing. It leaves the view's matrices as well.
void move_camera(CPU* c, u32 the_camera, u32 followed, Picture picture);

// ---- the whole view (view_step.cpp)
// Goes on by one picture: its camera moves after its unit, its part of the screen is made ready, and with NOT_DRAWN
// nothing is drawn. Once for each picture and never again for the same one: each time a camera goes part of the way to its
// unit, and one that shakes takes four random numbers of the battle's.
void go_on(CPU* c, u32 part_of_screen, u32 its_camera, u32 view, Picture picture);

// ---- the views as a battle begins (view_start.cpp)
void give_views(CPU* c);                           // to the teams that have a part of the screen

// ---- the pad (view_controller.cpp)
void run_motors(u32 view);                         // one step of the motors of the pad a view's player holds

}
