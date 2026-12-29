// scene_model.h - what is drawn of a thing that has one of the disc's models: each part of the model, where it is and what
// it looks like. All of it comes from the game's memory; nothing here writes, or asks the console's geometry unit.
#pragma once
#include "scene_mesh.h"
#include "scene_place.h"

namespace scene {

// ---------------------------------------------------------------- one part
struct Look {
    u16 picture_page, picture_palette;         // where in the video memory its picture and the palette of that are
    u8 picture_x, picture_y;                   // where in its page the picture begins
    u32 plain_colour;                          // of the faces without a picture: red, green and blue, 8 bits each, red lowest
    bool is_see_through;
};

struct PlacedPart {
    Who who;
    Place place;
    u32 polygons;                              // -> what is drawn of it (mesh_at)
    Look look;
};

// The colours a thing has over those of its model
struct Dress {
    s32 palettes_on = 0;                       // so many palettes after the model's own
    u32 flash = 0;                             // thing::flash: all of it in one colour, 0 not
    u32 team_colour = 0;                       // the team whose colours it has; the model's own are the first one's
};

PlacedPart placed_part(const Who& who, u32 part, const Place& place, const Dress& dress);   // -> mesh_part
// Every part of a mesh as it is at rest, in a thing that is at `place`; those that have nothing to draw are left out
std::vector<PlacedPart> parts_at_rest(u32 thing, u32 its_mesh, const Place& place, const Dress& dress);

// ---------------------------------------------------------------- ready to be drawn
struct PlacedMesh {
    Who who;
    Place place;
    Mesh mesh;
    Look look;
};
std::vector<PlacedMesh> with_meshes(const std::vector<PlacedPart>& parts);

}
