// scene_scenery.cpp - the scenery of a view (scene_scenery.h)
#include "scene_scenery.h"
#include "game/battle/memory/game_records.h"
#include "game/hd/models/hd_scene.h"
#include "game/hd/buddies/hd_buddy.h"
#include "game/hd/ground/hd_world.h"
#include "game/hd/models/hd_canvas.h"
#include "shared/team_colours.h"
#include "scene_face_look.h"
#include "scene_mesh_look.h"
#include "scene_model_drawing.h"
#include "scene_scenery_effects.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <string>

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

u32 colour_shown(u32 one) {
    const u32 flags = scenery::flags(one);
    const u32 IN_ITS_TEAMS_COLOUR = scenery::BASE | scenery::GRAVESTONE | scenery::SHOWS_COLOUR;
    const bool shows_it = flags & scenery::BASE_SIGN || (flags & IN_ITS_TEAMS_COLOUR && !(flags & scenery::NO_TEAM_COLOUR));
    return shows_it ? (u32)scenery::own_colour(one) : 0;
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
    Dress dress;
    dress.flash = thing::flash(one);
    dress.team_colour = colour_shown(one);
    if (flags & scenery::HANGAR && !(flags & scenery::BASE_SIGN)) return parts_of_hangar(one, model::mesh(its_model), dress);
    const u32 WHOLE = 0, WRECKED = 1;
    return parts_at_rest(one, model::mesh_at(its_model, flags & scenery::WRECKED ? WRECKED : WHOLE), place_of(one), dress);
}

// ---------------------------------------------------------------- what it looks like
// What a thing of the scenery is goes by its model's name
std::string name_of(u32 one) {
    constexpr u32 MOST_LETTERS = 32;
    const u32 its_name = figure::model(thing::skeleton(one)) + model::NAME;
    std::string name;
    while (name.size() < MOST_LETTERS && mem_read8(its_name + (u32)name.size())) name += (char)mem_read8(its_name + (u32)name.size());
    return name;
}

// A tree of two parts, trunk and crown, in plain colours. Its wood is the brown of the game's picture of it; the park's trees
// are lighter the smaller they are
struct Tree { const char* begins; const char* has; HdOnCrown on_crown; u32 wood; };
constexpr Tree TREES[] = {
    {"INF_TREE_APPLE", "", ON_CROWN_APPLES, 0xB57159}, {"INF_TREE_LEMON", "", ON_CROWN_LEMONS, 0xA86400},
    {"INF_TREE_FLOWER", "", ON_CROWN_FLOWERS, 0xB07048}, {"INF_TREE_", "", ON_CROWN_NOTHING, 0xA86400},
    {"FRN_TREELONG_", "LARGE", ON_CROWN_CAP, 0xB06818}, {"FRN_TREELONG_", "MEDIUM", ON_CROWN_CAP, 0xC88028}, {"FRN_TREELONG_", "", ON_CROWN_CAP, 0xE0A040},
    {"FRN_TREE_ROUND", "LARGE", ON_CROWN_CAP, 0xB06818}, {"FRN_TREE_ROUND", "MEDIUM", ON_CROWN_CAP, 0xC88028}, {"FRN_TREE_ROUND", "", ON_CROWN_CAP, 0xE0A040}};
// The others stand as their pictures have them, and burnt down leave a stump of this wood
struct PicturedTree { const char* begins; u32 wood; };
constexpr PicturedTree PICTURED_TREES[] = {{"FRN_TREE", 0xC88830}, {"FRN_FIRTREE", 0xC88830}, {"JAP_TREE", 0xA06800}, {"JAP_WILLOW", 0xA06800}};
constexpr u32 TRUNK = 0;                       // which part of a tree that is; of what is left of it, the stump

MeshStyle style_of(const std::string& name, u32 part, bool is_wrecked) {
    const auto begins = [&](const char* with) { return name.rfind(with, 0) == 0; };
    MeshStyle style;
    style.is_of_the_map = true;
    for (const Tree& tree : TREES) {
        if (!begins(tree.begins) || name.find(tree.has) == std::string::npos) continue;
        style.plain = is_wrecked ? LOOK_STUMP : part == TRUNK ? LOOK_TRUNK : LOOK_CROWN;
        style.wood = tree.wood;
        if (style.plain == LOOK_CROWN) style.on_crown = tree.on_crown;
        return style;
    }
    for (const PicturedTree& tree : PICTURED_TREES) {
        if (!is_wrecked || part != TRUNK || !begins(tree.begins)) continue;
        style.plain = LOOK_STUMP;
        style.wood = tree.wood;
        return style;
    }
    if (begins("FRN_B_ROCK")) style.plain = LOOK_ROCK;
    if (begins("FRN_SNOW_ROCK")) style.plain = LOOK_SNOW_ROCK;
    return style;
}

Tint tint_when_hit(const Look& look) {
    Tint tint;
    tint.is_white = look.is_hit;
    if (tint.is_white) tint.flash = hd_flash_of(look.plain_colour);
    return tint;
}

void wear(Tint& tint, const painting::Worn& worn) {
    const auto put = [](painting::Rgb colour, float (&on)[3]) { on[0] = colour.r; on[1] = colour.g; on[2] = colour.b; };
    put(worn.cloth, tint.cloth);
    put(worn.band, tint.band);
}

// What the port's model of a thing wears: the colours of the team it shows, or one of its own that is no team's
painting::Worn worn_by(u32 one, const std::string& name) {
    constexpr float BAND = 0.64f;              // of the light of a colour of its own
    const u32 colour = colour_shown(one);
    const auto in = [](u32 its_own) { return painting::Worn{painting::hex(its_own), painting::by(painting::hex(its_own), BAND)}; };
    if (name == "BEACON") return in(colour ? 0x00FF00 : 0x00AD00);     // it blinks
    if (name == "PARK_BENCH_ORANGE") return in(0xFF5200);
    if (name == "PARK_BENCH_YELLOW") return in(0xFFE600);
    return painting::worn_by_team((int)colour);
}

// The port has whole models of its own for the bases of the worlds and for the pole of a base's flag; what tells their teams is on
// them in the colours that the team's Buddies wear
Tint tint_of(u32 one, const std::string& name, const PlacedPart& part, int port_model) {
    constexpr float DARK_BAND = 0.8f;          // the yellow team's band is brown on a Buddy; on a base it is the cloth's, darker
    Tint tint = tint_when_hit(part.look);
    wear(tint, worn_by(one, name));
    if (!hd_arm_world(port_model)) return tint;
    const u32 its_base = scenery::base(one), its_team = its_base ? base::team(its_base) : 0;
    const int colour = its_team ? (int)team::colour(its_team) : team_colours::NOBODY;
    if (!team_colours::is_a_teams(colour)) return tint;
    const u8 (&own)[2][3] = hd_buddy_team(colour);
    for (u32 i = 0; i < 3; i++) {
        tint.cloth[i] = own[0][i];
        tint.band[i] = colour == team_colours::YELLOW ? tint.cloth[i] * DARK_BAND : own[1][i];
    }
    return tint;
}

// The rings of the pole are in its team's plain colour, as the flag's sparks and the team's numbers
Tint tint_of_pole(u32 one, const PlacedPart& part) {
    Tint tint = tint_when_hit(part.look);
    const painting::Rgb rings = painting::hex(team_colours::of((int)colour_shown(one)).plain);
    wear(tint, {rings, rings});
    return tint;
}

// false: the port has no model of its own for that part
bool add_port_scenery(u32 one, const std::string& name, const PlacedPart& part, Drawing& drawing) {
    constexpr u32 POLE = 0x6F32AFB5;           // hd_mesh_hash()
    const PortModel port_model = port_model_of(part, NO_WEAPON);
    if (port_model.number == PortModel::NONE) return false;
    const bool is_pole = hd_mesh_hash(part.polygons) == POLE;
    return add_port_model(part, NO_WEAPON, is_pole ? tint_of_pole(one, part) : tint_of(one, name, part, port_model.number), drawing);
}

// Which of the part's own axes stands upright; the wind bends it a little, that does not count. Above is less y
std::array<float, 3> axis_up(const Place& place) {
    const double (&down)[4] = place.m[1];
    u32 most = 0;
    for (u32 axis = 1; axis < 3; axis++) if (std::fabs(down[axis]) > std::fabs(down[most])) most = axis;
    std::array<float, 3> up = {};
    up[most] = down[most] > 0 ? -1.f : 1.f;
    return up;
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

void add_scenery(const Scene& scene, Drawing& drawing) {
    for (const Thing& one : scene.things) {
        if (one.kind != KIND_SCENERY) continue;
        const std::string name = name_of(one.at);
        const bool is_wrecked = scenery::flags(one.at) & scenery::WRECKED;
        HdStanding instead;                    // the level's own model; of what is broken the game's stays
        if (!is_wrecked && hd_scene_instead(name.c_str(), one.at, instead)) {
            drawing.solid({one.at}, instead.place, hd_scene_solid(instead));
            continue;
        }
        const std::vector<PlacedPart> parts = parts_of(one.at);
        for (const PlacedPart& part : parts) {
            if (add_port_scenery(one.at, name, part, drawing)) continue;
            MeshStyle style = style_of(name, part.who.part, is_wrecked);
            style.up = axis_up(part.place);
            add_mesh(drawing, part, style);
        }
        add_scenery_effects(one.at, parts, drawing);
    }
}

} // namespace scene
