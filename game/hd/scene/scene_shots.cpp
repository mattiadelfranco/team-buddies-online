// scene_shots.cpp - the shots of a view (scene_shots.h)
#include "scene_shots.h"
#include "game/battle/memory/game_records.h"
#include <algorithm>
#include <iterator>

namespace scene {
namespace {

using shots::Vector, shots::vector_at;

// The types of shots that are lines of light even though they have a model
bool is_dart(u32 the_shot) {
    constexpr u32 DARTS[] = {18, 22, 41, 63};
    const u32 its_type = shot::type(the_shot);     // 0: it is a blow
    return its_type && std::find(std::begin(DARTS), std::end(DARTS), shot_type::number(its_type)) != std::end(DARTS);
}

u32 mesh_of(u32 the_shot) {
    const u32 its_figure = shot::model(the_shot), its_model = its_figure ? figure::model(its_figure) : 0;
    return its_model ? model::mesh(its_model) : 0;
}

} // namespace

std::vector<PlacedPart> parts_of_shot(u32 the_shot) {
    if (is_dart(the_shot)) return {};
    const Place place = place_turned(shot::turned.at(the_shot, 0), vector_at(shot::place.at(the_shot, 0)));
    const u32 its_type = shot::type(the_shot);
    Dress dress;
    dress.palettes_on = its_type ? shot_type::palettes_on(its_type) : 0;
    return parts_at_rest(the_shot, mesh_of(the_shot), place, dress);
}

LineOfLight line_of_shot(u32 the_shot) {
    constexpr s32 DART_SHARE = 16;                 // of a step's way, so much to each side
    const Vector place = vector_at(shot::place.at(the_shot, 0));
    if (is_dart(the_shot)) {
        const Vector heading = vector_at(shot::heading.at(the_shot, 0));
        const Vector half = {heading.x / DART_SHARE, heading.y / DART_SHARE, heading.z / DART_SHARE};
        return {LineOfLight::DART, {place.x - half.x, place.y - half.y, place.z - half.z}, {place.x + half.x, place.y + half.y, place.z + half.z}};
    }
    if (mesh_of(the_shot)) return {LineOfLight::NONE, place, place};
    return {LineOfLight::TRACER, place, vector_at(shot::last_place.at(the_shot, 0))};
}

} // namespace scene
