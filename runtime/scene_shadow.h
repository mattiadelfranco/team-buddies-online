// scene_shadow.h - the soft round shadow under something that is off the ground, or that moves
#pragma once
#include "effect_shapes.h"
#include "scene_place.h"

namespace scene {

enum class Shade {
    FULL,
    FAINT                                          // of a unit that the one the view is of cannot see: its shadow is all there is of it
};

// size: of the game's own picture of a shadow for it (ENG 8008EDC0), in its units. Nothing is drawn of one that is too high up
void add_shadow(const Who& who, const shots::Vector& place, float size, const effect_shapes::Watcher& watcher, Drawing& drawing,
                Shade shade = Shade::FULL);
// On the ground round a place, as far as that to each side of it along x and z. darkness: 1 is a whole shadow's
void add_shade(effect_shapes::Shapes& shapes, effect_shapes::V3 at, float along_x, float along_z, float darkness = 1);

}
