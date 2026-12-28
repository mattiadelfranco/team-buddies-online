// scene_check_parts.h - what the files of the scene's check share (scene_check.cpp): its counts, and how the parts of a thing
// are compared. A family of things has a file of its own, scene_check_<family>.cpp.
#pragma once
#include "game/hd/scene/scene_drawing.h"
#include <string>
#include <vector>

enum Outcome { BOTH, MISSING, EXTRA_BEYOND, EXTRA_IN_PICTURE, DIFFERENT, OUTCOMES };
void scene_check_count(const std::string& what, Outcome outcome, const std::string& example);

// A part of a model as the game drew it
struct PartDrawn {
    u32 polygons;                                  // -> what is drawn of it (mesh_part::polygons)
    scene::Place place;                            // from its own axes to the camera's
};
constexpr double PART_ROUNDING = 4;                // so many of its units the game's own rounding moves one: after each matrix, of up to five
double scene_check_apart(const scene::Place& one, const scene::Place& other, u32 its_part);   // at the corner that they put furthest apart

// scene_check_buddies.cpp: a Buddy that was drawn. Gives back how far the furthest part was from where the game had it
double scene_check_buddy(u32 buddy, const std::vector<PartDrawn>& drawn);
