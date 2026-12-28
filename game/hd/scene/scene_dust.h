// scene_dust.h - the ring of dust round a crate that has just come to rest on the ground
#pragma once
#include "scene.h"
#include "scene_drawing.h"

namespace scene {

void note_landing(u32 the_crate);                  // by the rules, as it comes to rest
void add_dust(const Scene& scene, Drawing& drawing);

}
