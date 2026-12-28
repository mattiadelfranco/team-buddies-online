// scene_mesh.cpp - the shape of a part of one of the disc's models (scene_mesh.h)
#include "scene_mesh.h"
#include "game/battle/memory/game_records.h"

namespace scene {
namespace {

// Which of the mesh's corners each of the game's numbers stands for, as the records are read one after the other
using KeptCorners = std::array<u32, polygons::NUMBERS>;

MeshCorner corner_of(u32 record, u32 which) {
    MeshCorner corner;
    corner.at.x = polygon_corners::x(record, which);
    corner.at.y = polygon_corners::y(record, which);
    corner.at.z = which ? polygon_corners::z_of_others(record, which - 1) : polygon_corners::z_of_first(record);
    corner.normal.x = polygon_corners::normal_x(record, which);
    corner.normal.y = polygon_corners::normal_y(record, which);
    corner.normal.z = which ? polygon_corners::normal_z_of_others(record, which - 1) : polygon_corners::normal_z_of_first(record);
    return corner;
}

void add_corners(Mesh& mesh, KeptCorners& kept, u32 record) {
    const u32 first_word = mem_read32(record);
    for (u32 which = 0; which < polygon_corners::CORNERS; which++) {
        kept[polygons::number_in(first_word, which)] = (u32)mesh.corners.size();
        mesh.corners.push_back(corner_of(record, which));
    }
}

MeshFace face_of(const KeptCorners& kept, u32 record) {
    const u32 first_word = mem_read32(record);
    const bool has_fourth = polygons::number_in(first_word, 3) != polygon_face::NO_FOURTH;
    MeshFace face = {};
    face.corner_count = has_fourth ? 4 : 3;
    face.has_picture = first_word & polygons::HAS_PICTURE;
    for (u32 which = 0; which < face.corner_count; which++) {
        face.corners[which] = kept[polygons::number_in(first_word, which)];
        if (face.has_picture) face.picture[which] = {polygon_face::picture_x(record, which), polygon_face::picture_y(record, which)};
    }
    return face;
}

} // namespace

Mesh mesh_at(u32 its_polygons) {
    Mesh mesh;
    if (!its_polygons) return mesh;
    KeptCorners kept = {};
    u32 record = its_polygons;
    while (const u32 first_word = mem_read32(record)) {
        if (first_word & polygons::IS_FACE) {
            mesh.faces.push_back(face_of(kept, record));
            record += first_word & polygons::HAS_PICTURE ? polygon_face::PICTURE_SIZE : polygon_face::PLAIN_SIZE;
        } else {
            add_corners(mesh, kept, record);
            record += polygon_corners::SIZE;
        }
    }
    return mesh;
}

} // namespace scene
