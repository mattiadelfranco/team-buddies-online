// scene_things.h - who draws what of a battle's view. The one place where each family of things puts its own in the view's drawing.
#pragma once

namespace scene {

struct Scene;
struct Thing;
class Drawing;

// A view begins: the battle's memory is its own, and scene says what it shows. The drawing goes out with the view's list, up to a
// picture later: a model given to it has to last until then.
void add_things(const Scene& scene, Drawing& drawing);

// What of a thing is among them: what the game itself draws of that is left out. A thing whose shadow and lights still come with
// the game's packets (hd_effect.cpp) has only its
// model there, or that and its shadow
enum class PortDraws { NOTHING, ITS_MODEL, ITS_MODEL_AND_SHADOW, ALL_OF_IT };
PortDraws port_draws(const Thing& thing);

}
