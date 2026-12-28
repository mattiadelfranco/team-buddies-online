// scene_named_picture.cpp - a picture from video memory on a square that faces the camera (scene_named_picture.h; ENG 8008F188)
#include "scene_named_picture.h"
#include "game/battle/memory/game_records.h"
#include "game/recompiled/region.h"

namespace scene {

Pictured picture_on(const effect_shapes::Watcher::Card& card, const PictureOnCard& picture) {
    const u32 PICTURES = ra(0x80049964u), PALETTES = ra(0x8004815Cu);
    constexpr u32 PAGE_WORDS = 64, PIXELS_A_WORD = 4, BLEND_AT = 5;   // all these pictures have 16 colours
    const u32 its_picture = PICTURES + picture.number * named_picture::SIZE;
    const u32 its_palette = PALETTES + (u32)named_picture::palette(its_picture) * palette::SIZE;
    const u32 left = (u32)named_picture::x(its_picture) % PAGE_WORDS * PIXELS_A_WORD, top = (u8)named_picture::y(its_picture);
    const u32 right = left + named_picture::wide(its_picture) * PIXELS_A_WORD - 1, bottom = top + named_picture::high(its_picture) - 1;
    const auto corner = [&](float across, float up, u32 u, u32 v) {
        const effect_shapes::V3 at = picture.at + card.right * (across * picture.size) + card.up * (up * picture.size);
        const u32 colour = picture.colour;
        return PicturedCorner{{at.x, -at.y, at.z}, {(u8)colour, (u8)(colour >> 8), (u8)(colour >> 16)}, (u8)u, (u8)v};
    };
    const PicturedCorner corners[4] = {corner(-1, 1, left, top), corner(1, 1, right, top), corner(-1, -1, left, bottom), corner(1, -1, right, bottom)};
    Pictured pictured;
    for (const u32 one : {0u, 1u, 2u, 1u, 3u, 2u}) pictured.corners.push_back(corners[one]);
    pictured.page = (u16)(named_picture::page(its_picture) | picture.blend << BLEND_AT);
    pictured.palette = palette::number(its_palette);
    pictured.is_half_seen = picture.is_half_seen;
    return pictured;
}

} // namespace scene
