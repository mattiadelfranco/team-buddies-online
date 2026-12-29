// scene_named_picture.cpp - one of the battle's pictures on a square that faces the camera (scene_named_picture.h; ENG 8008F188)
#include "scene_named_picture.h"
#include "game/battle/memory/game_records.h"
#include "game/hd/models/picture_part.h"
#include "game/recompiled/region.h"
#include <set>

namespace scene {

Pictured picture_on(const effect_shapes::Watcher::Card& card, const PictureOnCard& picture) {
    const thing_pictures::Number number = thing_pictures::number_of(ra(0x80049964u) + picture.number * named_picture::SIZE);
    const thing_pictures::Picture& its = thing_pictures::picture(number);
    static std::set<u32> told;                       // PROBE, never merged
    if (told.insert(number).second) plog("probe card %s\n", its.name.c_str());
    const PicturePart whole = {number, its.first_row, 0, 0, (int)its.width - 1, (int)its.height - 1};
    const float right = 1 - 1 / (float)its.width, bottom = 1 - 1 / (float)its.height;   // where its last dots begin: the game lays them on the edge
    const auto corner = [&](float across, float up, const HdPictured::Place& on) {
        const effect_shapes::V3 at = picture.at + card.right * (across * picture.size) + card.up * (up * picture.size);
        const u32 colour = picture.colour;
        return PicturedCorner{{at.x, -at.y, at.z}, {(u8)colour, (u8)(colour >> 8), (u8)(colour >> 16)}, on};
    };
    const PicturedCorner corners[4] = {corner(-1, 1, {0, 0}), corner(1, 1, {right, 0}), corner(-1, -1, {0, bottom}), corner(1, -1, {right, bottom})};
    Pictured pictured;
    for (const u32 one : {0u, 1u, 2u, 1u, 3u, 2u}) pictured.corners.push_back(corners[one]);
    pictured.how_mixed = picture.blend;
    pictured.picture = kept_cut_out(whole, picture.is_half_seen ? Dots::WHOLLY_THERE : Dots::ALL);
    if (picture.is_half_seen) pictured.half_seen = kept_cut_out(whole, Dots::HALF_SEEN);
    return pictured;
}

} // namespace scene
