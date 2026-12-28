// scene_things.h - who draws what of a battle's view. The one place where each family of things puts its own in the view's drawing.
#pragma once

namespace scene {

struct Scene;
struct Thing;
class Drawing;

// A view begins: the battle's memory is its own, and scene says what it shows. The drawing goes out with the view's list, up to a
// picture later: a model given to it has to last until then.
void add_things(const Scene& scene, Drawing& drawing);

// How much of what the game itself draws of a thing is left out, because the port draws it from the scene
enum PortDraws {
    NOTHING,
    ITS_MODEL,                                 // the lights round it are the game's still (hd_effect.cpp), and its shadow unless port_draws_shadow
    ALL_OF_IT
};
PortDraws port_draws(const Thing& thing);
bool port_draws_shadow(const Thing& thing);

}
