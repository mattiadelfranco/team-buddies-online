// scene_numbers.cpp - see scene_numbers.h; ENG 80097690 (the barrel) and 80097720 (the others)
#include "scene_numbers.h"
#include "game/battle/weapons/weapons.h"
#include "game/recompiled/region.h"
#include "scene_buddies.h"
#include <algorithm>
#include <optional>

namespace scene {
namespace {

const u32 SHOT_TYPES = ra(0x8011A698u);            // for each row of PROJECTILES.BIN, -> the type made of it
constexpr u32 STEPS_A_SECOND = 25;
constexpr u32 GREY = 0x808080, ORANGE = 0x005080, RED = 0x101080;   // red lowest, 0x80 is as bright as they come

struct Point { double x, y, z; };                  // in the game's units, up is less

void add_number(std::vector<NumberOver>& numbers, const Scene& scene, u32 seconds, const Point& at, u32 colour) {
    constexpr double NEAREST = 500;
    const OnPicture seen = on_picture(scene.camera, at.x, at.y, at.z);
    if (seen.ahead >= NEAREST) numbers.push_back({(int)seconds, (float)seen.x, (float)seen.y, colour});
}

u32 colour_of(u32 seconds) {
    constexpr u32 LAST = 5, FEW = 10;
    return seconds <= LAST ? RED : seconds <= FEW ? ORANGE : GREY;
}

// The barrel on a Buddy's body, while it counts down
void add_barrel(std::vector<NumberOver>& numbers, const Scene& scene, u32 buddy) {
    constexpr double ALONG_BARREL = 500;           // from its middle, along the first of its own axes
    const u32 the_weapon = unit::in_hand(buddy);
    if (!the_weapon || weapon::number(weapon::type(the_weapon)) != weapons::ARMAGEDDON_BARREL || !weapon::countdown(the_weapon)) return;
    const std::vector<BuddyPiece> pieces = pieces_of_buddy(buddy);
    const auto barrel = std::find_if(pieces.begin(), pieces.end(), [](const BuddyPiece& piece) { return piece.of == BuddyPiece::HELD; });
    if (barrel == pieces.end()) return;
    const auto along = [&](int row) { return barrel->place.m[row][0] * ALONG_BARREL + barrel->place.m[row][3]; };
    add_number(numbers, scene, weapon::countdown(the_weapon) / STEPS_A_SECOND, {along(0), along(1), along(2)}, GREY);
}

// The seconds that a thing has left, where that is shown
std::optional<u32> seconds_left(const Thing& thing) {
    constexpr u32 WITH_A_FUSE = 49, ITS_BLAST = 80;   // a type of unit; a row of PROJECTILES.BIN
    if (thing.kind == KIND_CRATE && crate::flags(thing.at) & crate::STAYS && special_crate::flags(thing.at) & special_crate::TIMED)
        return special_crate::steps_left(thing.at) / STEPS_A_SECOND;
    if (thing.kind == KIND_UNIT && unit_type::number(unit::type(thing.at)) == WITH_A_FUSE)
        return (u32)std::max(0, shot_type::fuse(mem_read32(SHOT_TYPES + 4 * ITS_BLAST)) - quadruped::fuse(thing.at)) / STEPS_A_SECOND;
    return std::nullopt;
}

} // namespace

std::vector<NumberOver> numbers_over_things(const Scene& scene) {
    constexpr double OVER_IT = 512;                // from the middle of its body
    std::vector<NumberOver> numbers;
    for (const Thing& thing : scene.things) {
        if (thing.is_only_shadow) continue;
        if (thing.kind == KIND_UNIT && is_buddy(thing.at)) add_barrel(numbers, scene, thing.at);
        const std::optional<u32> seconds = seconds_left(thing);
        if (!seconds) continue;
        const u32 its_body = thing.at + thing::BODY;
        const Point over = {(double)body::x(its_body), body::y(its_body) - OVER_IT, (double)body::z(its_body)};
        add_number(numbers, scene, *seconds, over, colour_of(*seconds));
    }
    return numbers;
}

} // namespace scene
