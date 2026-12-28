// scene_scenery.cpp - the scenery of a view (scene_scenery.h)
#include "scene_scenery.h"
#include "game_records.h"
#include <algorithm>
#include <iterator>

namespace scene {
namespace {

constexpr Place AS_IT_IS = {{{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}}};

// A blow or the wind pushes it over about its foot: the higher something of it is, the further it goes along x and z
Place bent(u32 one) {
    constexpr double ONE = 4096;               // as far as it is high
    Place place = AS_IT_IS;
    place.m[0][1] = scenery::bend(one, 0) / ONE;
    place.m[2][1] = scenery::bend(one, 1) / ONE;
    return place;
}

Place place_of(u32 one) {
    return place_at(shots::vector_at(one + thing::POSITION)) * bent(one) * place_turned(thing::turned.at(one, 0), {});
}

s32 colour_shown(u32 one) {
    const u32 flags = scenery::flags(one);
    const u32 IN_ITS_TEAMS_COLOUR = scenery::BASE | scenery::GRAVESTONE | scenery::SHOWS_COLOUR;
    const bool shows_it = flags & scenery::BASE_SIGN || (flags & IN_ITS_TEAMS_COLOUR && !(flags & scenery::NO_TEAM_COLOUR));
    return shows_it ? scenery::own_colour(one) : (s16)0;
}

// ---------------------------------------------------------------- the hangar
// Its door is two parts that slide apart along its own x, its shutter two that fold away from each other about its z
Place slid(s32 way) { return place_at({way, 0, 0}); }
Place folded(s32 angle) { return place_by_angles({0, 0, angle}, {}); }

std::vector<PlacedPart> parts_of_hangar(u32 one, u32 its_mesh, const Dress& dress) {
    const s32 door = scenery::door_open(one), shutter = scenery::shutter_open(one);
    const struct { u32 number; Place moved; } moving[] = {
        {scenery::door_parts(one, 0), slid(-door)}, {scenery::door_parts(one, 1), slid(door)},
        {scenery::shutter_parts(one, 0), folded(-shutter)}, {scenery::shutter_parts(one, 1), folded(shutter)}};
    const Place place = place_of(one);
    std::vector<PlacedPart> parts = parts_at_rest(one, its_mesh, AS_IT_IS, dress);
    for (PlacedPart& part : parts) {
        const auto moves = std::find_if(std::begin(moving), std::end(moving), [&](const auto& each) { return each.number == part.who.part; });
        part.place = place * (moves == std::end(moving) ? AS_IT_IS : moves->moved) * part.place;
    }
    return parts;
}

// ----------------------------------------------------------------
std::vector<PlacedPart> parts_of(u32 one) {
    const u32 flags = scenery::flags(one), its_model = figure::model(thing::skeleton(one));
    const Dress dress = {colour_shown(one), thing::flash(one)};
    if (flags & scenery::HANGAR && !(flags & scenery::BASE_SIGN)) return parts_of_hangar(one, model::mesh(its_model), dress);
    const u32 WHOLE = 0, WRECKED = 1;
    return parts_at_rest(one, model::mesh_at(its_model, flags & scenery::WRECKED ? WRECKED : WHOLE), place_of(one), dress);
}

} // namespace

std::vector<PlacedPart> scenery_of(const Scene& scene) {
    std::vector<PlacedPart> all;
    for (const Thing& one : scene.things) {
        if (one.kind != KIND_SCENERY) continue;
        const std::vector<PlacedPart> parts = parts_of(one.at);
        all.insert(all.end(), parts.begin(), parts.end());
    }
    return all;
}

} // namespace scene
