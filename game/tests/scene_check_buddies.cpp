// scene_check_buddies.cpp - the pieces of a Buddy (scene_buddies.h) beside those that the game drew: the same parts of the same
// models, each in the same place.
#include "game/battle/memory/game_records.h"
#include "game/hd/scene/scene_buddies.h"
#include "scene_check_parts.h"
#include "game/battle/camera/view_frame.h"
#include <algorithm>

namespace {

std::string name_of(const scene::BuddyPiece& piece) {
    switch (piece.of) {
    case scene::BuddyPiece::ITS_OWN: return "Buddy: a part of its own";
    case scene::BuddyPiece::HELD: return "Buddy: what it holds";
    case scene::BuddyPiece::WORN: return "Buddy: what it wears";
    case scene::BuddyPiece::BESIDE: return "Buddy: its second model";
    }
    return "";
}

std::string text_of(u32 buddy, u32 polygons, const char* what, double number) {
    char text[128];
    snprintf(text, sizeof text, "%08X of type %u, polygons %08X, %s %.1f", buddy, unit_type::number(unit::type(buddy)), polygons, what, number);
    return text;
}

} // namespace

double scene_check_buddy(u32 buddy, const std::vector<PartDrawn>& drawn) {
    const scene::Place camera = scene::place_of_bone(view_ours::WORLD_TO_PICTURE);
    std::vector<PartDrawn> left = drawn;
    double furthest = 0;
    for (const scene::BuddyPiece& piece : scene::pieces_of_buddy(buddy)) {
        const u32 polygons = mesh_part::polygons(piece.part);
        const auto same = std::find_if(left.begin(), left.end(), [&](const PartDrawn& one) { return one.polygons == polygons; });
        if (same == left.end()) {
            scene_check_count(name_of(piece), EXTRA_IN_PICTURE, text_of(buddy, polygons, "part", piece.number));
            continue;
        }
        const double apart = scene_check_apart(camera * piece.place, same->place, piece.part);
        scene_check_count(name_of(piece), apart <= PART_ROUNDING ? BOTH : DIFFERENT, text_of(buddy, polygons, "apart", apart));
        furthest = std::max(furthest, apart);
        left.erase(same);
    }
    for (const PartDrawn& one : left) scene_check_count("Buddy: any part", MISSING, text_of(buddy, one.polygons, "pieces left", (double)left.size()));
    return furthest;
}
