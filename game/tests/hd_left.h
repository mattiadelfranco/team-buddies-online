// hd_left.h - hd_left.cpp: test harness, what the HD look still draws with the disc's pictures or colours (TB_HD_LEFT=FILE)
#pragma once
#include "game/hd/ground/hd_world.h"
#include "game/console/psx.h"

bool hd_left_on();

// ---- while the game writes a view's packets (hd_source.cpp)
void hd_left_view_begins();
void hd_left_view_ends();
void hd_left_mesh(u32 mesh, u32 object);     // its packets come from here on; object 0: whose it is is not known
void hd_left_mesh_ends();
bool hd_left_wrote(u32 address);             // watch_hit: a word was written; true: it is seen to here

// ---- while a list is drawn (gpu.cpp)
struct HdLeftPacket {
    u32 address;
    bool textured, see_through;
    bool in_world;                           // it lies at a place in the world; else it was laid on the screen
    int box[4];                              // of the picture, in its page: left, top, right, bottom, the last ones in it too
};
// One polygon as it goes out; `anew`: with a picture or a colour of the port's own
void hd_left_polygon(const HdPacket& is, const HdLeftPacket& packet, const GpuDrawState& state, bool anew);
// A square of the ground of the view's scene (hd_squares.cpp) that is drawn with the game's picture; an in-between frame tells it again
struct HdLeftBox { int left, top, right, bottom; }; // the last ones in it too
void hd_left_square(const HdLeftBox& box, const GpuDrawState& state);
// A rectangle or a line; one of an effect does not come here
void hd_left_other(const HdLeftPacket& packet, const GpuDrawState& state, bool anew);

void hd_left_report();                       // the game quits
