// scene_check.cpp - test harness: the port's scene of a view (scene.h) beside what the game's own drawing of it writes.
//
// TB_SCENE_CHECK=FILE: with the HD look on, each view's squares and things are compared as its drawing ends. When the game
// quits the file tells how many both have, how many only the game has (missing) and how many only the scene has (extra),
// the first ones of each kind, and how long a scene takes. Nothing of it changes the game's memory or what is drawn.
#include "scene_check.h"
#include "ground.h"
#include "rec.h"
#include "region.h"
#include "scene.h"
#include "teams.h"
#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <map>
#include <set>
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

// ---------------------------------------------------------------- what the game says of who is invisible
// Its own routine, which only reads. The time it takes is given back, and no event of the console's can come up in it.
bool is_invisible_to(u32 one, u32 who) {
    const u32 ROUTINE_INVISIBLE_TO = ra(0x8007848Cu);
    const CPU registers = g_cpu;
    const u64 cycles = g_cycles, next_event = g_next_event;
    g_next_event = ~0ull;
    g_cpu.r[4] = one;
    g_cpu.r[5] = who;
    rt_call(&g_cpu, ROUTINE_INVISIBLE_TO);
    const bool invisible = g_cpu.r[2] != 0;
    g_cpu = registers;
    g_cycles = cycles;
    g_next_event = next_event;
    return invisible;
}

// ---------------------------------------------------------------- the view being drawn
struct SquareDrawn { bool is_folded, has_other_fold; };
struct ThingDrawn { u32 kind; bool has_mesh; };

struct View {
    scene::Scene scene;
    std::map<u32, SquareDrawn> squares;      // by number
    std::map<u32, ThingDrawn> things;        // by address
    u32 thing = 0, first_packet = 0;         // the one being written, 0 none, and where its packets begin
    bool has_mesh = false;
    std::set<u32> effects;                   // the effects and small effects, by address
    u32 effect = 0, effect_packet = 0;       // as thing and first_packet
};
View s_view;
bool s_in_view;

// The list of its sector it is in tells its kind; to ask the thing itself would run a routine of the game's
u32 kind_now() {
    const u32 its_sector = thing::sector(s_view.thing);
    for (u32 kind = 0; its_sector && kind < sector::KINDS; kind++)
        for (u32 one = sector::first(its_sector, kind); one; one = thing::next_in_sector(one))
            if (one == s_view.thing) return kind;
    return sector::KINDS;
}

void thing_ends() {
    if (s_view.thing && next_packet() != s_view.first_packet) s_view.things[s_view.thing] = {kind_now(), s_view.has_mesh};
    s_view.thing = 0;
}

// ---------------------------------------------------------------- the counts
enum Outcome { BOTH, MISSING, EXTRA_BEYOND, EXTRA_IN_PICTURE, DIFFERENT, OUTCOMES };
constexpr const char* OUTCOME_NAMES[OUTCOMES] = {"both", "missing", "extra beyond the picture", "extra in the picture", "different"};
struct Count { u64 times[OUTCOMES] = {}; };
std::map<std::string, Count> s_counts;       // by what it is
std::vector<std::string> s_first_ones;
std::map<std::string, u32> s_examples;       // how many of those of each kind and outcome
u64 s_scenes;
double s_all_time, s_longest_time;           // in thousandths of a second

void count(const std::string& what, Outcome outcome, const std::string& example) {
    constexpr u32 MOST_EXAMPLES = 12;
    s_counts[what].times[outcome]++;
    if (outcome == BOTH || s_examples[what + OUTCOME_NAMES[outcome]]++ >= MOST_EXAMPLES) return;
    char when[64];
    snprintf(when, sizeof when, "frame %llu, view %llu: ", (unsigned long long)g_dbg_frames, (unsigned long long)s_scenes);
    s_first_ones.push_back(when + what + " " + OUTCOME_NAMES[outcome] + ", " + example);
}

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

void compare_squares() {
    std::map<u32, SquareDrawn> left = s_view.squares;
    for (const scene::Square& square : s_view.scene.squares) {
        const auto drawn = left.find(square.number);
        if (drawn == left.end()) {
            const Places places = of_square(square.number);
            count("square", places.extra(), places.text);
            continue;
        }
        const bool is_alike = drawn->second.is_folded == square.is_folded && drawn->second.has_other_fold == square.has_other_fold;
        count("square", is_alike ? BOTH : DIFFERENT, of_square(square.number).text);
        left.erase(drawn);
    }
    for (const auto& [number, square] : left) count("square", MISSING, of_square(number).text);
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
            count(what, places.extra(), places.text);
            continue;
        }
        const bool is_alike = !can_hide || drawn->second.has_mesh != one.is_only_shadow;
        count(what, is_alike ? BOTH : DIFFERENT, of_thing(one.at).text);
        left.erase(drawn);
    }
    for (const auto& [one, drawn] : left) count(kind_name(drawn.kind), MISSING, of_thing(one).text);
}

void compare_effects(const std::string& what, const std::vector<u32>& ours, std::set<u32>& left) {
    for (const u32 one : ours) {
        Places places;                       // where its middle is: one of which no more than the border is seen counts as beyond
        char text[80];
        const bool is_small = what == "small effect";
        snprintf(text, sizeof text, "%08X, routines %08X, look %u", one, is_small ? small_effect::routines(one) : seen_effect::routines(one),
                 is_small ? small_effect::look(one) : seen_effect::look(one));
        places.text = text;
        const shots::Vector at = shots::vector_at(one);
        places.add(at.x, at.y, at.z);
        count(what, left.erase(one) ? BOTH : places.extra(), places.text);
    }
}

void compare_all_effects() {
    std::set<u32> left = s_view.effects;
    compare_effects("effect", s_view.scene.effects, left);
    compare_effects("small effect", s_view.scene.small_effects, left);
    for (const u32 one : left) count("effect of either kind", MISSING, std::to_string(one));
}

} // namespace

// ---------------------------------------------------------------- while the game draws
void scene_check_view_begins(u32 part_of_screen, u32 view) {
    if (!is_on()) return;
    using Clock = std::chrono::steady_clock;
    const Clock::time_point start = Clock::now();
    s_view = View();
    s_view.scene = scene::of_view(part_of_screen, view, is_invisible_to);
    const double time = std::chrono::duration<double, std::milli>(Clock::now() - start).count();
    s_all_time += time;
    s_longest_time = std::max(s_longest_time, time);
    s_scenes++;
    s_in_view = true;
}

void scene_check_view_ends() {
    if (!s_in_view) return;
    thing_ends();
    compare_squares();
    compare_things();
    compare_all_effects();
    s_in_view = false;
}

void scene_check_square(u32 number, bool is_folded, bool has_other_fold) {
    if (s_in_view) s_view.squares[number] = {is_folded, has_other_fold};
}

void scene_check_object(u32 object) {
    if (!s_in_view) return;
    thing_ends();
    s_view.thing = object;
    s_view.first_packet = next_packet();
    s_view.has_mesh = false;
}

void scene_check_effect(u32 record) {
    if (!s_in_view) return;
    s_view.effect = record;
    s_view.effect_packet = next_packet();
}

void scene_check_effect_ends() {
    if (s_in_view && s_view.effect && next_packet() != s_view.effect_packet) s_view.effects.insert(s_view.effect);
    s_view.effect = 0;
}

void scene_check_mesh() { s_view.has_mesh = true; }

// ---------------------------------------------------------------- the report
void scene_check_report() {
    if (!is_on()) return;
    FILE* const file = fopen(report_path(), "w");
    if (!file) {
        plog("scene check: can't write %s\n", report_path());
        return;
    }
    fprintf(file, "map %u, %u views, %llu scenes, %.3f ms each, the longest %.3f ms\n", setup::map(MATCH_SETUP), setup::views(MATCH_SETUP),
            (unsigned long long)s_scenes, s_scenes ? s_all_time / (double)s_scenes : 0, s_longest_time);
    for (const auto& [what, counted] : s_counts) {
        fprintf(file, "%s:", what.c_str());
        for (u32 outcome = 0; outcome < OUTCOMES; outcome++)
            fprintf(file, "%s %s %llu", outcome ? "," : "", OUTCOME_NAMES[outcome], (unsigned long long)counted.times[outcome]);
        fprintf(file, "\n");
    }
    for (const std::string& one : s_first_ones) fprintf(file, "%s\n", one.c_str());
    fclose(file);
}
