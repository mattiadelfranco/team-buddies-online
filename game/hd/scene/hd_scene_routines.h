// hd_scene_routines.h - where the game draws a view and its models, for the HD look.
// What the recompiled code calls of it (game/recompiled/routines.h)
#pragma once
#include "game/recompiled/rec.h"

// hd_source.cpp (trial, TB_HD): a view's drawing, a square of the ground written, the object whose parts come next, a part
REC_API void hd_src_view(u32 part_of_screen, u32 view);
REC_API void hd_src_view_end(CPU* c);
REC_API void hd_src_park();
REC_API void hd_src_park_end();
REC_API void hd_src_prop();
REC_API void hd_src_square(u32 entry);
REC_API void hd_src_object(u32 object);
REC_API void hd_src_objects_end(CPU* c); // of some kinds
REC_API void hd_src_part();
REC_API void hd_src_part_end(CPU* c);
REC_API void hd_src_mesh(CPU* c);
REC_API void hd_src_view_opens();     // the packet that gives a view its part of the screen comes next
REC_API void hd_src_ground();         // the ground's routine begins: the view's camera is set
REC_API void hd_src_ground_end(CPU* c);
REC_API void hd_src_sky();            // the game's sky of shaded cells begins
REC_API void hd_src_far();            // the game's backdrop, or the strip under the rim, begins...
REC_API void hd_src_far_end(CPU* c);  // ...and ends

// a routine that both the HD look and the marks hook has one return hook: the ends of both (hd_source.cpp)
REC_API void hd_all_view_end(CPU* c);
REC_API void hd_all_sight_end(CPU* c);
