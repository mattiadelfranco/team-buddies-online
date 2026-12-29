// scene_model.cpp - what is drawn of a thing that has one of the disc's models (scene_model.h)
#include "scene_model.h"
#include "game/battle/map/team_palettes.h"
#include "game/battle/memory/game_records.h"
#include "game/recompiled/region.h"

namespace scene {
PlacedPart placed_part(const Who& who, u32 part, const Place& place, const Dress& dress) {
    const u32 PALETTE_OF_FLASHES = ra(0x8004A698u);        // u16: where the palette of one colour is
    const u32 COLOURS_OF_FLASHES = ra(0x800BCB74u);        // a colour for each thing::flash, as mesh_part::plain_colour
    constexpr s32 PALETTE_APART = 64;                      // from one palette to the one below it in the video memory
    constexpr u32 SEE_THROUGH = 0x02000000, ITS_COLOURS = 0xFFFFFF;   // of a plain colour

    PlacedPart placed = {who, place, mesh_part::polygons(part), {}};
    Look& look = placed.look;
    look.picture_page = mesh_part::picture_page(part);
    look.picture_palette = mesh_part::picture_palette(part);
    look.picture_x = (u8)mesh_part::picture_begins(part);
    look.picture_y = (u8)(mesh_part::picture_begins(part) >> 8);
    u32 colour = mesh_part::plain_colour(part);
    if (mesh_part::half_50(part)) {
        const u32 in_team_colour = team_palettes::in_colour(look.picture_palette, dress.team_colour);
        look.picture_palette = (u16)(in_team_colour + dress.palettes_on * PALETTE_APART);
    }
    if (dress.flash) {
        look.picture_palette = mem_read16(PALETTE_OF_FLASHES);
        colour = mem_read32(COLOURS_OF_FLASHES + (dress.flash - 1) * 4);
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
