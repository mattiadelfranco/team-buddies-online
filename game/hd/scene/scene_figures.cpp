// scene_figures.cpp - the units that have no Buddy's body, as they are drawn (scene_figures.h). The game does it in
// ENG 8009CFAC, called by ENG 8009916C.
#include "scene_figures.h"
#include "game/battle/pictures/team_colour_rows.h"
#include "game/hd/buddies/hd_buddy.h"
#include "scene_buddies.h"
#include "scene_mesh_look.h"
#include "scene_model_drawing.h"
#include "scene_pose.h"
#include "scene_shadow.h"
#include "game/battle/teams/teams.h"

namespace scene {
namespace {

const u32 TEMPERATURE = ra(0x800B57C8u);       // of the place, in degrees

bool is_cold(u32 one) {
    constexpr s32 A_DEGREE = 64;
    return unit::warmth(one) < (s32)mem_read32(TEMPERATURE) * A_DEGREE;
}

// The animals that the teams of a Capture battle are after
bool can_be_captured(u32 one) {
    constexpr u32 FIRST = 58, LAST = 61;
    const u32 number = unit_type::number(unit::type(one));
    return number >= FIRST && number <= LAST;
}
// They stand in groups, one for each team in the teams' order
u32 colour_of_its_catcher(u32 one) { return colour_of_team(team::number(unit::team(one)) - FIRST_GROUP); }

// Port change: the game looks the catcher up where the records of the teams no longer are (team_table.h)
Dress dress_of_back(u32 one) {
    Dress dress;
    dress.flash = unit::flashes(one);
    if (!is_cold(one) && can_be_captured(one)) dress.team_colour = colour_of_its_catcher(one);
    return dress;
}

PlacedPart back_of(u32 one, const Who& who, u32 part, const Place& place) {
    PlacedPart back = placed_part(who, part, place, dress_of_back(one));
    // In the cold the game takes the row of colours of its own team
    if (is_cold(one) && !unit::flashes(one)) back.look.picture_colours = team_colour_rows::in_colour(back.look.picture, back.look.picture_colours, unit::own_colour(one));
    return back;
}

// The same for a model of the port's
Tint tint_of_back(u32 one, const Look& look) {
    Tint tint;
    tint.is_white = unit::flashes(one);
    if (tint.is_white) tint.flash = hd_flash_of(look.plain_colour);
    tint.is_cold = is_cold(one);
    if (!can_be_captured(one)) return tint;
    const u8 (&of_catcher)[2][3] = hd_buddy_team((int)colour_of_its_catcher(one));
    std::copy(of_catcher[0], of_catcher[0] + 3, tint.cloth);
    std::copy(of_catcher[1], of_catcher[1] + 3, tint.band);
    return tint;
}

void add_part_of_figure(u32 one, const PlacedPart& part, Drawing& drawing) {
    const Tint tint = part.who.part == unit::back_bone(one) ? tint_of_back(one, part.look) : Tint{};
    if (!add_port_model(part, NO_WEAPON, tint, drawing)) add_mesh(drawing, part, {});
}

} // namespace

bool is_figure(u32 one) { return !is_buddy(one); }

// Only its back, which is its body and mostly its head too, flashes and has a team's colours
std::vector<PlacedPart> parts_of_figure(u32 one) {
    std::vector<PlacedPart> parts;
    const u32 its_mesh = model::mesh(figure::model(unit::skeleton(one)));
    const UnitPose pose(one);
    for (u32 number = 0; number < (u32)mesh::part_count(its_mesh); number++) {
        const u32 part = mesh::parts(its_mesh) + number * mesh_part::SIZE;
        if (!mem_read32(mesh_part::polygons(part))) continue;
        const Who who = {one, number};
        const Place place = pose.of_own(number);
        parts.push_back(number == unit::back_bone(one) ? back_of(one, who, part, place) : placed_part(who, part, place, {}));
    }
    return parts;
}

// They have no shadow, but for the one that shows where an unseen one is
void add_figures(const Scene& scene, Drawing& drawing) {
    constexpr u32 ITS_SHADOW = 900;                // a number that none of its parts has
    const effect_shapes::Watcher watcher(scene.camera);
    for (const Thing& one : scene.things) {
        if (one.kind != KIND_UNIT || !is_figure(one.at)) continue;
        if (one.is_only_shadow) {
            add_shadow({one.at, ITS_SHADOW}, shots::vector_at(one.at + thing::POSITION), WIDTH_OF_UNSEEN_UNIT, watcher, drawing, Shade::FAINT);
            continue;
        }
        for (const PlacedPart& part : parts_of_figure(one.at)) add_part_of_figure(one.at, part, drawing);
    }
}

} // namespace scene
