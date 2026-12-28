// scene_check_scenery.cpp - test harness: the parts of the models of a view beside those the game draws (scene_check_scenery.h)
#include "scene_check_scenery.h"
#include "game/battle/memory/game_records.h"
#include "game/recompiled/rec.h"
#include "game/battle/camera/view_frame.h"
#include <algorithm>
#include <cmath>
#include <set>

namespace scene {
namespace {

constexpr double ONE = view_ours::ONE;
constexpr u32 AXES = 3, MOVE = 3;

Place world_before_camera() {
    Place place;
    for (u32 row = 0; row < AXES; row++) {
        for (u32 column = 0; column < AXES; column++) place.m[row][column] = matrix::turn(view_ours::WORLD_TO_PICTURE, row * AXES + column) / ONE;
        place.m[row][MOVE] = matrix::move(view_ours::WORLD_TO_PICTURE, row);
    }
    return place;
}

// What the geometry unit holds as a part of a model is about to be drawn
Place place_in_geometry_unit() {
    Place place;
    for (u32 number = 0; number < AXES * AXES; number++) {
        const u32 both = gte_read_ctrl(number / 2);    // two numbers of 16 bits in each of its registers
        place.m[number / AXES][number % AXES] = (s16)(number & 1 ? both >> 16 : both) / ONE;
    }
    for (u32 row = 0; row < AXES; row++) place.m[row][MOVE] = gte_fine_tr((int)row);
    return place;
}

// How far apart two places put the same part: the most that any of its corners is moved, in the game's units
double apart(const Place& one, const Place& other, const Mesh& mesh) {
    double most = 0;
    for (const MeshCorner& corner : mesh.corners) {
        for (u32 row = 0; row < AXES; row++) {
            const auto along = [&](const Place& place) {
                const double (&m)[4] = place.m[row];
                return m[0] * corner.at.x + m[1] * corner.at.y + m[2] * corner.at.z + m[MOVE];
            };
            most = std::max(most, std::fabs(along(one) - along(other)));
        }
    }
    return most;
}

std::string words_of(const Look& look) {
    char words[96];
    snprintf(words, sizeof words, "colour %06X%s palette %04X page %04X from %u, %u", look.plain_colour, look.is_see_through ? " see-through" : "",
             look.picture_palette, look.picture_page, look.picture_x, look.picture_y);
    return words;
}

} // namespace

void PartsCheck::view_begins(std::vector<PlacedPart> parts) {
    parts_ = std::move(parts);
    drawn_.clear();
    world_ = world_before_camera();
}

void PartsCheck::part_is_drawn(CPU* c, u32 thing) {
    constexpr u32 POLYGONS = 4, PICTURE = 5, PAGE = 6, COLOUR = 7;   // the registers with what the routine is given
    constexpr u32 SEE_THROUGH = 0x02000000, ITS_COLOURS = 0xFFFFFF;
    const Look look = {(u16)c->r[PAGE], (u16)(c->r[PICTURE] >> 16), (u8)c->r[PICTURE], (u8)(c->r[PICTURE] >> 8), c->r[COLOUR] & ITS_COLOURS,
                       (c->r[COLOUR] & SEE_THROUGH) != 0};
    drawn_.push_back({thing, c->r[POLYGONS], place_in_geometry_unit(), look});
}

void PartsCheck::compare(const Tell& tell) {
    constexpr double ROUNDING = 3;             // the console rounds four times on the way to a part, and a square of the ground is 512
    std::set<u32> things;
    for (const PlacedPart& part : parts_) {
        things.insert(part.who.at);
        char text[300];
        snprintf(text, sizeof text, "%08X part %u", part.who.at, part.who.part);
        const auto same = std::find_if(drawn_.begin(), drawn_.end(), [&](const Drawn& drawn) { return drawn.thing == part.who.at && drawn.polygons == part.polygons; });
        if (same == drawn_.end()) {
            tell(PartFound::NOT_DRAWN, part.who.at, text);
            continue;
        }
        const double distance = apart(same->before_camera, world_ * part.place, mesh_at(part.polygons));
        const std::string ours = words_of(part.look), its = words_of(same->look);
        const bool is_same = ours == its && distance <= ROUNDING;
        if (is_same) most_apart_ = std::max(most_apart_, distance);
        snprintf(text + strlen(text), sizeof text - strlen(text), ": %.2f apart; %s, the game's %s", distance, ours.c_str(), its.c_str());
        tell(is_same ? PartFound::SAME : PartFound::DIFFERENT, part.who.at, text);
        drawn_.erase(same);
    }
    for (const Drawn& drawn : drawn_) {
        if (!things.count(drawn.thing)) continue;
        char text[64];
        snprintf(text, sizeof text, "%08X polygons %08X", drawn.thing, drawn.polygons);
        tell(PartFound::NOT_OURS, drawn.thing, text);
    }
}

} // namespace scene
