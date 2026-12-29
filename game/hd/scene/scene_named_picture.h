// scene_named_picture.h - one of the battle's pictures (thing_pictures.h), on a square that faces the camera: for what
// the port has no drawing for
#pragma once
#include "game/hd/effects/effect_shapes.h"
#include "scene_drawing.h"

namespace scene {

struct PictureOnCard {
    u32 place;                                 // of the picture among the battle's (thing_pictures::at_place)
    effect_shapes::V3 at;                      // its middle
    float size;                                // half as wide as it
    u32 colour;                                // it is taken times this one, 128 is full: red, green and blue, red lowest
    bool is_half_seen;
    u32 blend;                                 // then: which of the console's four ways
};
Pictured picture_on(const effect_shapes::Watcher::Card& card, const PictureOnCard& picture);

}
