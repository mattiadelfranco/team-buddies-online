// scene_mesh_look.h - the port's own look of the disc's models: from the shape of a part (scene_mesh.h) and its picture and
// palette, a solid of the port's with a sheet of our pictures on it, kept as long as it is seen (HdSolid).
//
// A face whose picture the port has a drawing of (hd_picture_of) shows that; one of a plain colour is plain; any other - a level
// can bring its own scenery and vehicles - shows the picture that is there. A picture that the level brings in place of the disc's
// comes before all these. All have the same light and the same black line.
#pragma once
#include "game/hd/ground/hd_world.h"
#include "scene_drawing.h"
#include "scene_model.h"
#include <array>

namespace scene {

enum HdLook { LOOK_NONE, LOOK_CROWN, LOOK_TRUNK, LOOK_STUMP, LOOK_ROCK, LOOK_SNOW_ROCK };
enum HdOnCrown { ON_CROWN_NOTHING, ON_CROWN_APPLES, ON_CROWN_LEMONS, ON_CROWN_FLOWERS, ON_CROWN_CAP };   // cap: a paler top, in petals

// What the look of a part depends on besides its picture
struct MeshStyle {
    HdLook plain = LOOK_NONE;                  // of a tree or a rock: in plain colours, whatever its picture
    HdOnCrown on_crown = ON_CROWN_NOTHING;     // with LOOK_CROWN: what grows on it
    std::array<float, 3> up = {0, -1, 0};      // of a tree: the way it grows, along one of the part's own axes
    u32 wood = 0;                              // with LOOK_TRUNK and LOOK_STUMP: its colour, 0xRRGGBB
    bool is_of_the_map = false;                // its colours are as strong as those of the ground around it (hd_env_tone)
    HdPaint paint = {};                        // of a vehicle in colours of its own
};

// Adds the part to what is drawn. To be asked while the video memory has the part's picture
void add_mesh(Drawing& drawing, const PlacedPart& part, const MeshStyle& style);
void add_mesh(Drawing& drawing, const PlacedMesh& mesh, const MeshStyle& style);   // the same for a shape that is not the disc's
bool shows_pictures_of_level(const PlacedPart& part);   // it has some in place of the disc's: they are made for the disc's shape
void forget_unseen_meshes();                   // once a picture: solids not seen for long go

}
