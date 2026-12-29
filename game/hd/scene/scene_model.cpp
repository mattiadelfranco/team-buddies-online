// scene_model.cpp - what is drawn of a thing that has one of the disc's models (scene_model.h)
#include "scene_model.h"
#include "game/battle/memory/game_records.h"
#include "game/battle/pictures/team_colour_rows.h"
#include "game/data/model_numbers.h"

namespace scene {
PlacedPart placed_part(const Who& who, u32 part, const Place& place, const Dress& dress) {
    constexpr u32 SEE_THROUGH = 0x02000000, ITS_COLOURS = 0xFFFFFF;   // of a plain colour

    PlacedPart placed = {who, place, mesh_part::polygons(part), {}};
    Look& look = placed.look;
    look.picture = mesh_part::picture(part);
    look.picture_colours = mesh_part::picture_colours(part);
    u32 colour = mesh_part::plain_colour(part);
    if (mesh_part::half_50(part)) {
        look.picture_colours = team_colour_rows::in_colour(look.picture, look.picture_colours, dress.team_colour) + (u32)dress.rows_on;
    }
    look.is_hit = dress.flash != 0;
    if (look.is_hit) {
        look.picture_colours = thing_pictures::WHITE_ROW;
        colour = model_numbers().colour_of_flash[dress.flash - 1];
    }
    look.plain_colour = colour & ITS_COLOURS;
    look.is_see_through = (colour & SEE_THROUGH) != 0;
    return placed;
}

std::vector<PlacedPart> parts_at_rest(u32 thing, u32 its_mesh, const Place& place, const Dress& dress) {
    std::vector<PlacedPart> parts;
    if (!its_mesh) return parts;
    for (u32 number = 0; number < (u32)mesh::part_count(its_mesh); number++) {
        const u32 part = mesh::parts(its_mesh) + number * mesh_part::SIZE;
        if (!mem_read32(mesh_part::polygons(part))) continue;
        parts.push_back(placed_part({thing, number}, part, place * place_of_bone(part + mesh_part::AT_REST), dress));
    }
    return parts;
}

std::vector<PlacedMesh> with_meshes(const std::vector<PlacedPart>& parts) {
    std::vector<PlacedMesh> meshes;
    for (const PlacedPart& part : parts) meshes.push_back({part.who, part.place, mesh_at(part.polygons), part.look});
    return meshes;
}

} // namespace scene
