// scene_model.h - what is drawn of a thing that has one of the disc's models: each part of the model, where it is and what
// it looks like. All of it comes from the game's memory; nothing here writes, or asks the console's geometry unit.
#pragma once
#include "game/battle/pictures/thing_pictures.h"
#include "scene_mesh.h"
#include "scene_place.h"

namespace scene {

// ---------------------------------------------------------------- one part
struct Look {
    thing_pictures::Number picture;            // NONE: it has none, and its faces are all of the plain colour
    u32 picture_colours;                       // the number of the row of colours that is seen in
    int picture_moved;                         // so many dots further to the right in it than the faces say
    u32 plain_colour;                          // of the faces without a picture: red, green and blue, 8 bits each, red lowest
    bool is_see_through;
    bool is_hit = false;                       // for a moment all of it is in the plain colour, its picture too
};

struct PlacedPart {
    Who who;
    Place place;
    u32 shape;                                 // the number of what is drawn of it (mesh_part::shape)
    u32 its_mesh;                              // -> the mesh it is a part of
    Look look;
};

// The colours a thing has over those of its model
struct Dress {
    s32 rows_on = 0;                           // so many rows of colours after the model's own
    u32 flash = 0;                             // thing::flash: all of it in one colour, 0 not
    u32 team_colour = 0;                       // the team whose colours it has; the model's own are the first one's
};

PlacedPart placed_part(const Who& who, u32 its_mesh, u32 number, const Place& place, const Dress& dress);   // number: which of the mesh's parts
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
