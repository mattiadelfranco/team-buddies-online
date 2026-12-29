// wide_picture.h - the port's wide picture: how much more a view shows to the left and to the right than the game's own, which is 4:3.
//
// The rules ask what is in view, so online every PC has the same: the session's settings say whether it is on, and the share is
// always the one of 16:9.
#pragma once
#include "game/recompiled/rec.h"

namespace wide_picture {

extern bool is_on;
// By how much the world is narrowed across, so that more of it fits: WHOLE is not at all, 3/4 of it 16:9, less a wider window
constexpr s32 WHOLE = 65536;
extern s32 share;

// A length across the picture, as the game has it, in the wide one
inline s64 narrowed(s64 across) { return is_on ? across * share / WHOLE : across; }
inline double narrowed(double across) { return is_on ? across * share / WHOLE : across; }

// Turns the left and the right side of the view that is made ready (view_frame.h) outwards, to where the wide picture ends
void open_sides();

}
