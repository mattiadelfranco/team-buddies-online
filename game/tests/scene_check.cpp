// scene_check.cpp - test harness: the port's scene of a view (scene.h) beside what the game's own drawing of it writes.
//
// TB_SCENE_CHECK=FILE: with the HD look on, each view's squares and things are compared as its drawing ends. When the game
// quits the file tells how many both have, how many only the game has (missing) and how many only the scene has (extra),
// and the first ones of each kind. The parts of the models are compared one by one (scene_check_scenery.h). Nothing of it changes
// the game's memory or what is drawn.
#include "scene_check.h"
#include "scene_check_parts.h"
#include "game/battle/map/ground.h"
#include "game/battle/map/ground_look.h"
#include "game/recompiled/rec.h"
#include "game/recompiled/region.h"
#include "game/hd/scene/scene.h"
#include "game/hd/scene/scene_buddies.h"
#include "scene_check_effects.h"
#include "scene_check_packets.h"
#include "scene_check_scenery.h"
#include "scene_check_vehicles.h"
#include "game/hd/scene/scene_crates.h"
#include "game/hd/scene/scene_figures.h"
#include "game/hd/scene/scene_items.h"
#include "game/hd/scene/scene_pose.h"
#include "game/hd/scene/scene_scenery.h"
#include "game/hd/scene/scene_shots.h"
#include "game/battle/teams/teams.h"
#include "game/battle/camera/view_frame.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

extern u64 g_dbg_frames;                     // sched.cpp: vblanks

namespace {

const char* report_path() {
    static const char* const path = getenv("TB_SCENE_CHECK");
    return path;
}
bool is_on() { return report_path() && *report_path(); }

u32 next_packet() {
    const u32 PACKET_BUFFER = ra(0x80042F50u);   // -> the frame buffer's record; its first word: where the next packet goes
    return mem_read32(mem_read32(PACKET_BUFFER)) & RAM_MASK;
}

// ---------------------------------------------------------------- the view being drawn
struct SquareDrawn {
    bool is_folded, has_other_fold;
    terrain::SquarePicture picture;
    terrain::SquareLight light;
};
struct ThingDrawn { u32 kind; bool has_mesh; };

struct View {
    scene::Scene scene;
    std::map<u32, SquareDrawn> squares;      // by number, as they were when the game wrote them
    std::map<u32, SquareDrawn> at_first;     // the scene's, as they were when the view began: the port draws those
    std::map<u32, ThingDrawn> things;        // by address
    u32 thing = 0, first_packet = 0;         // the one being written, 0 none, and where its packets begin
    bool has_mesh = false;
    EffectsWritten effects;
    std::vector<PartDrawn> parts;            // of it, if it is a Buddy
    std::vector<scene::PlacedMesh> meshes;   // what the port draws of it, asked for before the game does
};
View s_view;
bool s_in_view;
scene::PartsCheck s_parts;

// The list of its sector it is in tells its kind; to ask the thing itself would run a routine of the game's
u32 kind_now() {
    const u32 its_sector = thing::sector(s_view.thing);
    for (u32 kind = 0; its_sector && kind < sector::KINDS; kind++)
        for (u32 one = sector::first(its_sector, kind); one; one = thing::next_in_sector(one))
            if (one == s_view.thing) return kind;
    return sector::KINDS;
}

// The kinds of things of which the port knows what it draws
std::vector<scene::PlacedMesh> meshes_of(u32 kind, u32 one) {
    if (kind == KIND_CRATE) return scene::meshes_of_crate(one);
    if (kind == KIND_TOY) return scene::with_meshes(scene::parts_of_item(one, s_view.scene.camera));
    if (kind == KIND_SHOT) return scene::with_meshes(scene::parts_of_shot(one));
    if (kind == KIND_UNIT && scene::is_figure(one)) return scene::with_meshes(scene::parts_of_figure(one));
    if (kind == KIND_VEHICLE) return meshes_of_vehicle(one);
    return {};
}

void compare_faces();
void compare_buddy();

void thing_ends() {
    if (!s_view.thing) return;
    compare_faces();
    compare_buddy();
    if (next_packet() != s_view.first_packet) s_view.things[s_view.thing] = {kind_now(), s_view.has_mesh};
    s_view.thing = 0;
}

// ---------------------------------------------------------------- the counts
constexpr const char* OUTCOME_NAMES[OUTCOMES] = {"both", "missing", "extra beyond the picture", "extra in the picture", "different"};
struct Count { u64 times[OUTCOMES] = {}; };
std::map<std::string, Count> s_counts;       // by what it is
std::vector<std::string> s_first_ones;
std::map<std::string, u32> s_examples;       // how many of those of each kind and outcome
u64 s_scenes;
double s_furthest_part;                      // of all parts of units, how far ours was from the game's, in its units
constexpr u32 AXES = 3, MOVE = 3;

} // namespace

void scene_check_count(const std::string& what, Outcome outcome, const std::string& example) {
    constexpr u32 MOST_EXAMPLES = 12;
    s_counts[what].times[outcome]++;
    if (outcome == BOTH || s_examples[what + OUTCOME_NAMES[outcome]]++ >= MOST_EXAMPLES) return;
    char when[64];
    snprintf(when, sizeof when, "frame %llu, view %llu: ", (unsigned long long)g_dbg_frames, (unsigned long long)s_scenes);
    s_first_ones.push_back(when + what + " " + OUTCOME_NAMES[outcome] + ", " + example);
}

// How far apart two places put the corner of a part that they put furthest from each other
double scene_check_apart(const scene::Place& one, const scene::Place& other, u32 its_part) {
    constexpr u32 CORNERS = 8;
    double most = 0;
    for (u32 corner = 0; corner < CORNERS; corner++) {
        double squares = 0;
        for (u32 row = 0; row < AXES; row++) {
            double between = one.m[row][MOVE] - other.m[row][MOVE];
            for (u32 k = 0; k < AXES; k++) {
                const s16 along = corner >> k & 1 ? mesh_part::high_corner(its_part, k) : mesh_part::low_corner(its_part, k);
                between += (one.m[row][k] - other.m[row][k]) * along;
            }
            squares += between * between;
        }
        most = std::max(most, std::sqrt(squares));
    }
    return most;
}

namespace {

std::string kind_name(u32 kind) {
    static const std::map<u32, std::string> names = {{KIND_UNIT, "unit"}, {KIND_CRATE, "crate"}, {KIND_TOY, "toy"},
                                                     {KIND_VEHICLE, "vehicle"}, {KIND_SHOT, "shot"}, {KIND_SCENERY, "scenery"}};
    const auto name = names.find(kind);
    return name == names.end() ? "kind " + std::to_string(kind) : name->second;
}

// Where a place in the world is seen: how many dots across and down the picture, and how far ahead of the camera
struct Seen { double across, down, ahead; };
Seen seen_at(double x, double y, double z) {
    constexpr double ONE = 4096;
    const SceneCamera& camera = s_view.scene.camera;
    double seen[3];
    for (u32 row = 0; row < 3; row++) seen[row] = camera.m[row][0] * x + camera.m[row][1] * y + camera.m[row][2] * z + camera.m[row][3];
    return {seen[0] / seen[2], seen[1] / seen[2], seen[2] * ONE};
}

// The places that make up something, and whether the picture can have any of what lies between them
struct Places {
    std::string text;
    std::vector<Seen> all;

    void add(double x, double y, double z) {
        const Seen seen = seen_at(x, y, z);
        char where[96];
        snprintf(where, sizeof where, "; dots %.2f %.2f, %.0f ahead", seen.across, seen.down, seen.ahead);
        text += where;
        all.push_back(seen);
    }
    Outcome extra() const {
        constexpr double ROUNDING = 0.5;     // the game's numbers are whole ones
        const double wide = 2 * s_view.scene.camera.middle[0], high = 2 * s_view.scene.camera.middle[1];
        const auto each = [&](auto is) { return std::all_of(all.begin(), all.end(), is); };
        const bool is_beyond = each([](const Seen& seen) { return seen.ahead <= 0; }) ||
                               each([](const Seen& seen) { return seen.across < ROUNDING; }) ||
                               each([&](const Seen& seen) { return seen.across > wide - ROUNDING; }) ||
                               each([](const Seen& seen) { return seen.down < ROUNDING; }) ||
                               each([&](const Seen& seen) { return seen.down > high - ROUNDING; });
        return is_beyond ? EXTRA_BEYOND : EXTRA_IN_PICTURE;
    }
};

Places of_thing(u32 one);

// The faces the game has written of the thing, and those the port has for it
void compare_faces() {
    const u32 kind = kind_now();
    const bool is_figure = kind == KIND_UNIT && scene::is_figure(s_view.thing);
    if (kind != KIND_CRATE && kind != KIND_TOY && kind != KIND_SHOT && kind != KIND_VEHICLE && !is_figure) return;
    if (kind == KIND_TOY && s_view.meshes.empty()) return;   // it is seen as a picture
    const std::string what = is_figure ? "face of a figure of type " + std::to_string(unit_type::number(unit::type(s_view.thing))) : "face of a " + kind_name(kind);
    const FacesCompared faces = compare_packets(s_view.first_packet, next_packet(), s_view.meshes, s_view.scene.camera);
    s_counts[what].times[BOTH] += faces.alike;
    for (const std::string& face : faces.missing) scene_check_count(what, MISSING, face + " of " + of_thing(s_view.thing).text);
}

Places of_square(u32 number) {
    Places places;
    places.text = "square " + std::to_string(number);
    for (s32 corner = 0; corner < (s32)ground_square::CORNERS; corner++) {
        const terrain::Cell at = {(s32)(number % MAP_W) + (corner & 1), (s32)(number / MAP_W) + (corner >> 1)};
        const s32 height = ground_corner_point::height(terrain::corner(at));
        places.add(at.column * terrain::SQUARE - (s32)MAP_HX, height, at.row * terrain::SQUARE - (s32)MAP_HZ);
    }
    return places;
}

Places of_thing(u32 one) {
    char text[16];
    snprintf(text, sizeof text, "%08X", one);
    Places places;
    places.text = text;
    places.add(thing::x(one), thing::y(one), thing::z(one));
    return places;
}

// ---------------------------------------------------------------- where the parts of a unit are
// What the game's geometry unit turns and moves the corners of a mesh by now: from their own axes to the camera's
scene::Place place_in_geometry_unit() {
    constexpr double ONE = 4096;
    scene::Place place;
    for (u32 k = 0; k < AXES * AXES; k++) {
        const u32 word = gte_read_ctrl(k / 2);
        place.m[k / AXES][k % AXES] = (s16)(k & 1 ? word >> 16 : word) / ONE;
    }
    for (u32 row = 0; row < AXES; row++) place.m[row][MOVE] = gte_fine_tr((int)row);
    return place;
}

// Which of the unit's own parts has these polygons, NOT_OWN: what it holds or wears is of another model
constexpr s32 NOT_OWN = -1;
s32 own_part(u32 its_mesh, u32 polygons) {
    for (s32 part = 0; part < mesh::part_count(its_mesh); part++)
        if (mesh_part::polygons(mesh::parts(its_mesh) + (u32)part * mesh_part::SIZE) == polygons) return part;
    return NOT_OWN;
}

void compare_part(u32 one, u32 polygons) {
    const u32 its_mesh = model::mesh(figure::model(unit::skeleton(one)));
    const s32 part = own_part(its_mesh, polygons);
    if (part == NOT_OWN) return;
    const scene::Place ours = scene::place_of_bone(view_ours::WORLD_TO_PICTURE) * scene::UnitPose(one).of_own((u32)part);
    const double apart = scene_check_apart(ours, place_in_geometry_unit(), mesh::parts(its_mesh) + (u32)part * mesh_part::SIZE);
    s_furthest_part = std::max(s_furthest_part, apart);
    char text[128];
    snprintf(text, sizeof text, "%08X, part %d: %.1f apart", one, part, apart);
    const std::string what = "place of a part of a unit of type " + std::to_string(unit_type::number(unit::type(one)));
    scene_check_count(what, apart <= PART_ROUNDING ? BOTH : DIFFERENT, text);
}

void compare_buddy() {
    if (!s_view.parts.empty()) s_furthest_part = std::max(s_furthest_part, scene_check_buddy(s_view.thing, s_view.parts));
    s_view.parts.clear();
}

SquareDrawn square_now(u32 number) {
    const terrain::Cell cell = {(s32)(number % MAP_W), (s32)(number / MAP_W)};
    const u32 shape = ground_square::shape(terrain::square(cell));
    return {(shape & ground_square::FOLDED) != 0, (shape & ground_square::OTHER_FOLD) != 0, terrain::picture_of(cell), terrain::light_of(cell)};
}

void compare_squares() {
    std::map<u32, SquareDrawn> left = s_view.squares;
    for (const scene::Square& square : s_view.scene.squares) {
        const auto drawn = left.find(square.number);
        if (drawn == left.end()) {
            const Places places = of_square(square.number);
            scene_check_count("square", places.extra(), places.text);
            continue;
        }
        const bool is_alike = drawn->second.is_folded == square.is_folded && drawn->second.has_other_fold == square.has_other_fold;
        const SquareDrawn& at_first = s_view.at_first[square.number];
        const bool has_same_picture = at_first.picture == drawn->second.picture && at_first.light == drawn->second.light;
        scene_check_count("square", is_alike ? BOTH : DIFFERENT, of_square(square.number).text);
        scene_check_count("picture of a square", has_same_picture ? BOTH : DIFFERENT, of_square(square.number).text);
        left.erase(drawn);
    }
    for (const auto& [number, square] : left) scene_check_count("square", MISSING, of_square(number).text);
}

void compare_things() {
    std::map<u32, ThingDrawn> left = s_view.things;
    for (const scene::Thing& one : s_view.scene.things) {
        const bool can_hide = one.kind == KIND_UNIT || one.kind == KIND_VEHICLE;
        // One on its way by the teleport shrinks or is under the ground, and then the game writes nothing of it
        const bool teleports = one.kind == KIND_UNIT && unit::effect_flags(one.at) & unit::TELEPORTS;
        const std::string what = kind_name(one.kind) + (one.is_only_shadow ? ", only its shadow" : "") + (teleports ? ", teleporting" : "");
        const auto drawn = left.find(one.at);
        if (drawn == left.end()) {
            const Places places = of_thing(one.at);
            scene_check_count(what, places.extra(), places.text);
            continue;
        }
        const bool is_alike = !can_hide || drawn->second.has_mesh != one.is_only_shadow;
        scene_check_count(what, is_alike ? BOTH : DIFFERENT, of_thing(one.at).text);
        left.erase(drawn);
    }
    for (const auto& [one, drawn] : left) scene_check_count(kind_name(drawn.kind), MISSING, of_thing(one).text);
}

// What is special about a thing of the scenery, so that the counts tell whether each such case has been seen
std::string scenery_case(u32 one) {
    const u32 flags = scenery::flags(one);
    const struct { bool is; const char* name; } cases[] = {
        {(flags & scenery::HANGAR) && scenery::door_open(one), "a hangar's open door"},
        {(flags & scenery::HANGAR) && scenery::shutter_open(one), "a hangar's open shutter"},
        {(flags & scenery::HANGAR) != 0, "a hangar"},
        {thing::flash(one) != 0, "flashing"},
        {scenery::bend(one, 0) || scenery::bend(one, 1), "bent"},
        {(flags & scenery::WRECKED) != 0, "wrecked"},
        {(flags & scenery::BASE_SIGN) != 0, "a base's sign"},
        {(flags & scenery::BASE) != 0, "a base"},
        {(flags & (scenery::SHOWS_COLOUR | scenery::GRAVESTONE)) != 0, "in a team's colour"}};
    for (const auto& each : cases)
        if (each.is) return std::string(", ") + each.name;
    return "";
}

void compare_parts() {
    s_parts.compare([](scene::PartFound found, u32 one, const std::string& text) {
        const Outcome outcome = found == scene::PartFound::SAME ? BOTH : found == scene::PartFound::DIFFERENT ? DIFFERENT
                              : found == scene::PartFound::NOT_OURS ? MISSING : of_thing(one).extra();
        scene_check_count("part of the scenery" + scenery_case(one), outcome, text);
    });
}

void compare_all_effects() {
    for (const EffectCompared& one : compare_effects(s_view.scene, s_view.effects)) {
        Places places;                       // one of which no more than the border is seen counts as beyond
        places.text = one.text;
        places.add(one.place[0], one.place[1], one.place[2]);
        scene_check_count(one.what, !one.is_in_scene ? MISSING : one.is_written ? BOTH : places.extra(), places.text);
    }
}

} // namespace

// ---------------------------------------------------------------- while the game draws
void scene_check_view_begins(const scene::Scene& scene) {
    if (!is_on()) return;
    s_view = View();
    s_view.scene = scene;
    for (const scene::Square& square : scene.squares) s_view.at_first[square.number] = square_now(square.number);
    s_scenes++;
    s_parts.view_begins(scene::scenery_of(s_view.scene));
    s_in_view = true;
}

void scene_check_view_ends() {
    if (!s_in_view) return;
    thing_ends();
    compare_squares();
    compare_things();
    compare_parts();
    compare_all_effects();
    s_in_view = false;
}

void scene_check_square(u32 number) {
    if (s_in_view) s_view.squares[number] = square_now(number);
}

void scene_check_object(u32 object) {
    if (!s_in_view) return;
    thing_ends();
    s_view.thing = object;
    s_view.first_packet = next_packet();
    s_view.has_mesh = false;
    s_view.meshes = object ? meshes_of(kind_now(), object) : std::vector<scene::PlacedMesh>();
}

void scene_check_effect(u32 record) {
    if (s_in_view) s_view.effects.begins(record, next_packet());
}

void scene_check_effect_ends() {
    if (s_in_view) s_view.effects.ends(next_packet());
}

void scene_check_mesh(CPU* c) {
    if (!s_in_view) return;
    s_view.has_mesh = true;
    if (!s_view.thing) return;
    s_parts.part_is_drawn(c, s_view.thing);
    if (kind_now() != KIND_UNIT) return;
    if (scene::is_buddy(s_view.thing)) s_view.parts.push_back({c->r[4], place_in_geometry_unit()});
    else compare_part(s_view.thing, c->r[4]);
}

// ---------------------------------------------------------------- the report
void scene_check_report() {
    if (!is_on()) return;
    FILE* const file = fopen(report_path(), "w");
    if (!file) {
        plog("scene check: can't write %s\n", report_path());
        return;
    }
    fprintf(file, "map %u, %u views, %llu scenes\n", setup::map(MATCH_SETUP), setup::views(MATCH_SETUP), (unsigned long long)s_scenes);
    fprintf(file, "the same parts are at most %.2f of the game's units apart\n", s_parts.most_apart());
    fprintf(file, "parts of units: at most %.1f from where the game drew them\n", s_furthest_part);
    for (const auto& [what, counted] : s_counts) {
        fprintf(file, "%s:", what.c_str());
        for (u32 outcome = 0; outcome < OUTCOMES; outcome++)
            fprintf(file, "%s %s %llu", outcome ? "," : "", OUTCOME_NAMES[outcome], (unsigned long long)counted.times[outcome]);
        fprintf(file, "\n");
    }
    for (const std::string& one : s_first_ones) fprintf(file, "%s\n", one.c_str());
    fclose(file);
}
