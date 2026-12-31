// scene_shots.h - what a view draws of the shots, from the battle's memory
#pragma once
#include "scene.h"
#include "scene_drawing.h"
#include "scene_model.h"

namespace scene {

std::vector<PlacedPart> parts_of_shot(u32 the_shot);       // -> shot: none for one that is seen as a line of light

// A shot that is seen as a straight line of light. That of a dart runs as far before it as behind; of any other it goes from
// where it is to where it was a step ago
struct LineOfLight {
    enum Kind { NONE, DART, TRACER } kind;
    shots::Vector from, to;
};
LineOfLight line_of_shot(u32 the_shot);

void add_shots(const Scene& scene, Drawing& drawing);

}
