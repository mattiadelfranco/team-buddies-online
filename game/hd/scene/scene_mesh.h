// scene_mesh.h - the shape of a part of one of the disc's models, read from the game's memory: its corners and the faces
// between them. Nothing here writes, or asks the console's geometry unit.
#pragma once
#include "game/console/psx.h"
#include "game/battle/weapons/shots.h"
#include <array>
#include <vector>

namespace scene {

struct MeshCorner {
    shots::Vector at;                          // in the part's own axes and the game's units
    shots::Vector normal;                      // which way the surface faces there, 4096 long
};

struct MeshFace {
    struct PicturePoint { u8 x, y; };

    u32 corner_count;                          // 3, or 4: two triangles, one of its first three corners and one of its last three
    std::array<u32, 4> corners;                // which of the mesh's
    bool has_picture;                          // or else it is in the part's plain colour
    std::array<PicturePoint, 4> picture;       // the point of the picture at each corner, from where the part's picture begins
};

struct Mesh {
    std::vector<MeshCorner> corners;
    std::vector<MeshFace> faces;               // in the order the game draws them
};

Mesh mesh_at(u32 its_polygons);                // -> what is drawn of a part of a model (polygons), 0 nothing

}
