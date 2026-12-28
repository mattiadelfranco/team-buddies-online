// scene_views.h - each view of a battle as the port draws it from the battle's memory: everything is gathered while the memory
// is the view's own, and shown when the game's list goes to the graphics card, up to a picture later.
#pragma once
#include "psx.h"

namespace scene {

// number: of the view, counted since the start (hd_src_views). It changes nothing in the game's memory
void gather_view(int number, u32 part_of_screen, u32 view);

// Once all that the game's list still has of that view is drawn. ox, oy: the view's place in video memory
void show_view(int number, float ox, float oy, const GpuDrawState& state);

// Whether it is the port that draws one of the game's effects (seen_effect). Not a mark over a thing (hd_over_has), nor one with a
// picture the port has no drawing for
bool draws_effect(u32 effect);

}
