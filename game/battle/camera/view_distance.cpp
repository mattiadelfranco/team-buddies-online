// view_distance.cpp - from how far behind its camera a view may be drawn, and what the rules make of it.
#include "view_distance.h"
#include "view_frame.h"
#include "game/battle/maths/calculations.h"
#include "shared/settings.h"

namespace view_ours {
namespace {

constexpr u32 AHEAD_OF_EYE = 2;                    // of a matrix's three axes

} // namespace

bool can_be_farther(u32 the_camera) {
    const u32 mode = camera::mode(the_camera);
    return mode != camera::LOOKS_AT_FACE && mode != camera::FROM_FAR_ABOVE && mode != camera::FLOWN;
}

s32 farthest_behind(u32 the_camera) {
    if (!can_be_farther(the_camera)) return 0;
    const s32 up = camera::up(the_camera), back = camera::back(the_camera);
    return maths::square_root(up * up + back * back) * (VIEW_FARTHEST - VIEW_NEAREST) / VIEW_NEAREST;
}

SeenFromBehind::SeenFromBehind(s32 behind)
    : camera_ahead_(matrix::move(WORLD_TO_CAMERA, AHEAD_OF_EYE)), picture_ahead_(matrix::move(WORLD_TO_PICTURE, AHEAD_OF_EYE)) {
    matrix::move.set(WORLD_TO_CAMERA, AHEAD_OF_EYE, camera_ahead_ + behind);
    matrix::move.set(WORLD_TO_PICTURE, AHEAD_OF_EYE, picture_ahead_ + behind);
}

SeenFromBehind::~SeenFromBehind() {
    matrix::move.set(WORLD_TO_CAMERA, AHEAD_OF_EYE, camera_ahead_);
    matrix::move.set(WORLD_TO_PICTURE, AHEAD_OF_EYE, picture_ahead_);
}

} // namespace view_ours
