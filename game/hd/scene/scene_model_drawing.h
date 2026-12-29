// scene_model_drawing.h - puts the parts of a thing's model (scene_model.h) in what is drawn of a view
#pragma once
#include "scene_drawing.h"
#include "scene_model.h"

namespace scene {

constexpr int NO_WEAPON = -1;

// The port's own model for a part, in the colours of the battle's set of weapons, or the one that set brings for it. None where
// the level has pictures of its own for the part: those are shown on the disc's shape
struct PortModel {
    static constexpr int NONE = -1;
    int number;                                // of the drawing (hd_arms.cpp), NONE
    bool is_of_set;                            // the set of weapons changes it
};
// of_weapon: the number of the weapon that lies there, or of the one that fired the shot; what a Buddy holds is known by the Buddy
PortModel port_model_of(const PlacedPart& part, int of_weapon);
// false: there is none, and nothing was added
bool add_port_model(const PlacedPart& part, int of_weapon, const Tint& tint, Drawing& drawing);
// The port's own model, or else the disc's or the level's shape in the port's look (scene_mesh_look.h)
void add_part(const PlacedPart& part, int of_weapon, Drawing& drawing, const Tint& tint = {});   // tint: of the port's own

}
