// view_distance.h - a view may be drawn from farther behind its camera than where the rules have it: each player chooses how far
// (game/hd/scene/drawn_distance.h), so two PCs of a match may draw the same view from two places. The rules never know which. They
// take every view to see as much as from the farthest of those places (VIEW_FARTHEST), and so it is the same on every PC.
#pragma once
#include "game/recompiled/rec.h"

namespace view_ours {

// Not when it shows a face from near, nor from so high that from farther the ground would be out of sight
bool can_be_farther(u32 the_camera);
// How much farther behind than the camera the farthest of the places is, in the map's units
s32 farthest_behind(u32 the_camera);

// While there is one, the view's matrices (view_frame.h) are those of an eye so far straight behind the camera: what is seen is as
// much farther ahead, and that is all there is to it
class SeenFromBehind {
public:
    explicit SeenFromBehind(s32 behind);
    ~SeenFromBehind();
    SeenFromBehind(const SeenFromBehind&) = delete;
    SeenFromBehind& operator=(const SeenFromBehind&) = delete;
private:
    const s32 camera_ahead_, picture_ahead_;   // as they were
};

}
