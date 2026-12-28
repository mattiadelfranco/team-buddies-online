// scene_shadow.h - the round shadow that lies on the ground under a thing, the same for all things
#pragma once
#include "scene.h"
#include "scene_drawing.h"
#include "shots.h"

namespace scene {

enum class Shade {
    FULL,                                      // paler the higher the thing is over the ground, and none from some way up
    FAINT                                      // as pale at any height: of a thing that the one the view is of cannot see
};

// `at`: where the thing is. width: of the game's own picture of the shadow, 0 it has none
struct Shadow { shots::Vector at; float width; Shade shade = Shade::FULL; };

void add_shadow(const Scene& scene, Drawing& drawing, const Who& who, const Shadow& shadow);

}
