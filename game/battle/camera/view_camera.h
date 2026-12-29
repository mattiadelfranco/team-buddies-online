// view_camera.h - shared by the files of the view family (view_*.cpp): how a view's camera moves.
#pragma once
#include "game/battle/weapons/shots.h"   // Vector
#include <optional>

// A function with a CPU* still calls a routine of the game by its address. It loses it with the last of those.
namespace view_ours {

// ---- the ground (view_ground.cpp)
bool is_on_map(const shots::Vector& place);        // its very edge does not count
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

// Which blocks of the map the view sees once its camera has moved, drawn or not: the rules and the sounds ask for them (view_blocks.cpp)
void find_what_is_seen(u32 view);

// ---- the views, the cameras and the parts of the screen as a battle begins (view_start.cpp)
void clear_views();                                // the game's code comes into memory: nothing is in them
void begin_first_view();                           // no view has a player yet,
void clear_parts_of_screen();                      // no part of the screen has a view,
void set_cameras_back();                           // and every camera is free, over the middle of the map
void give_views();                                 // to the teams that have a part of the screen

// ---- a camera as its player wants it (view_start.cpp)
void set_mode_of_player(u32 view);                 // to the mode chosen in the options, which can be another in a vehicle
// The player turns it away from the unit: how far the pad is pushed (ONE: to its end), and how far it may look from there
void look_about(u32 the_camera, s32 pushed_x, s32 pushed_z, u32 farthest);

// ---- the pad (view_controller.cpp)
// What a view's unit is told to do (orders) is written there; 0: only the pad's motors run
void read_controller(CPU* c, u32 view, u32 write_orders_at);
void run_motors(u32 view);                         // one step of the motors of the pad a view's player holds

}
