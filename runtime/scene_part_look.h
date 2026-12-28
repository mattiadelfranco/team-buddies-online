// scene_part_look.h - a part of one of the disc's models as the port shows it: by the port's own drawing of it, or by a weapon
// set's, where there is one (hd_arms.cpp); else by its shape with the port's pictures on it (scene_mesh_look.h).
#pragma once
#include "scene_mesh_look.h"

namespace scene {

// Adds the part to what is drawn. To be asked while the video memory has the part's picture and palette
void add_part(Drawing& drawing, const PlacedPart& part, const MeshStyle& style);

}
