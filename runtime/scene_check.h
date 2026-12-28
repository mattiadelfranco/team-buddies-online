// scene_check.h - scene_check.cpp: test harness, whether the port's scene (scene.h) has all that the game's drawing of the
// same view writes (TB_SCENE_CHECK=FILE)
#pragma once
#include "psx.h"
#include "scene.h"

// ---- while the game draws a view (hd_source.cpp)
void scene_check_view_begins(const scene::Scene& scene);
void scene_check_view_ends();
void scene_check_square(u32 number, bool is_folded, bool has_other_fold);   // it writes one, or a triangle of it
void scene_check_object(u32 object);         // what it writes from here on is of this thing, 0: of none
void scene_check_mesh(u32 polygons);         // it writes a part of a model (mesh_part::polygons), by the geometry unit's matrix

void scene_check_report();                   // the game quits
