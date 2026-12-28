// scene_named_picture.h - one of the game's named pictures, as it is in video memory, on a square that faces the camera: for what
// the port has no drawing for
#pragma once
#include "game/hd/effects/effect_shapes.h"
#include "scene_drawing.h"

namespace scene {

struct PictureOnCard {
    u32 number;                                // of the picture (named_picture)
    effect_shapes::V3 at;                      // its middle
    float size;                                // half as wide as it
    u32 colour;                                // it is taken times this one, 128 is full: red, green and blue, red lowest
    bool is_half_seen;
    u32 blend;                                 // then: which of the console's four ways
};
Pictured picture_on(const effect_shapes::Watcher::Card& card, const PictureOnCard& picture);

}
