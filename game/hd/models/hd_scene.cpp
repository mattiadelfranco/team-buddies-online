// hd_scene.cpp - reads and draws the HD models a level brings with it (hd_scene.h).
#include "hd_scene.h"
#include "game/battle/memory/game_records.h"
#include "hd_simpler.h"
#include "hd_textured.h"
#include "game/recompiled/region.h"
#include "game/hd/scene/scene_drawing.h"
#include "shared/tbmap.h"
#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <deque>
#include <future>
#include <map>
#include <set>

namespace {

const double SQUARE = 512;                 // the game's units along a square of the ground
const double PI = 3.14159265358979;
const u32 VERTICES = ra(0x800BB3E4u);      // -> the ground's corners, 8 bytes each: first how high it is there, down is more
const size_t MOST_PLACED = 8192;           // those out of sight cost next to nothing; of a thousand in one picture each is a drawing of its own
const double MOST_SIZE = 64;               // times the size the model was made in
const double MOST_UP = 64;                 // squares
const double MOST_SIDE = 120;              // squares of the largest map
const double MOST_SHADOW = 1;              // a tree's
const size_t SIMPLE_ENOUGH = 3 * 1000;    // corners: a model of no more is drawn as it is from any distance
const double MODELS_SHARE = 0.75;          // of the card's memory for the HD look (Renderer::hd_memory); the ground needs the rest
const int LEAST_PICTURE = 64;              // pixels: a model's picture is not made smaller than that
const char* const LIST = "models.json";

struct Vec { double x, y, z; };

// How a model stands, beside where: what the list says of it
struct Pose {
    int model = -1;                        // in s_models
    double size = 1, turn = 0, up = 0;     // times; degrees, seen from above against the clock; squares above the ground
};
struct Placed {
    Pose pose;
    double x = 0, down = 0;                // squares from the map's corner, as the level's terrain file counts them
    float shadow = 0;
    double z() const { return hd_side() - down; } // the game counts from the other side once it has read that file
};

std::map<std::string, std::vector<u8>> s_files;  // the picked level's, until its models are first needed
std::string s_level;
bool s_unread = false;
struct Model {
    HdSolid solid;                         // without points: of a level played before, and gone
    size_t too_fine = 0;                   // so many of its versions are to go, for want of memory
};
std::deque<Model> s_models;                // their numbers stay: a view kept for in-between frames may still name one that is gone
std::map<u64, int> s_known;                // those there are, by their files' hash: a level picked again has them
std::future<std::vector<HdSimpler>> s_simpler; // being made for the model before s_next_simpler
size_t s_next_simpler = 0;                 // the first of s_models whose simpler versions are not begun
std::map<std::string, Pose> s_instead;     // by the name of the level's object
std::vector<Placed> s_placed;

// ---------------------------------------------------------------- the list
bool number(const tbmap::Json& of, const char* key, double least, double most, double& value) { // false: it is there, and wrong
    const tbmap::Json* v = of.get(key);
    if (!v) return true;
    if (v->kind != tbmap::Json::NUM || !(v->num >= least && v->num <= most)) return false;
    value = v->num;
    return true;
}
std::string words(const tbmap::Json& of, const char* key) {
    const tbmap::Json* v = of.get(key);
    return v && v->kind == tbmap::Json::STR ? v->str : "";
}

// ---------------------------------------------------------------- the card's memory
// What a model's shape will take once its simpler versions are there: about as many corners again; without the finest, half of all
u64 shape_bytes(const Model& model) { return hd_textured_shape_bytes(model.solid) * 2 >> model.too_fine; }

// Too much for the card together: what takes most is made half as large, a picture at once, a shape when its simpler versions
// are there. So nothing is left out, and what is small stays as it is.
void make_room() {
    const u64 most = (u64)((double)g_renderer->hd_memory() * MODELS_SHARE);
    for (;;) {
        u64 all = 0, largest = 0;
        Model* of = nullptr;
        bool picture = false;
        for (Model& model : s_models) {
            if (model.solid.points.empty()) continue;
            const u64 shown = hd_textured_picture_bytes(model.solid), shape = shape_bytes(model);
            all += shown + shape;
            const bool can_halve = std::min(model.solid.picture->w, model.solid.picture->h) > LEAST_PICTURE;
            const bool can_drop = model.solid.versions.size() == 1 && shape > SIMPLE_ENOUGH * sizeof(HdBodyPoint);
            if (can_halve && shown > largest) { largest = shown; of = &model; picture = true; }
            if (can_drop && shape > largest) { largest = shape; of = &model; picture = false; }
        }
        if (all <= most || !of) return;
        if (picture) hd_textured_halve_picture(of->solid);
        else of->too_fine++;
        plog("hd scene: %s: too much for the graphics card, %s of model %d made simpler\n", s_level.c_str(), picture ? "the picture" : "the shape",
             (int)(std::find_if(s_models.begin(), s_models.end(), [&](const Model& m) { return &m == of; }) - s_models.begin()));
    }
}

// The models of other levels go
void forget_others() {
    std::set<u64> needed;
    for (const auto& [name, file] : s_files) needed.insert(tbmap::fnv(file.data(), file.size()));
    for (auto it = s_known.begin(); it != s_known.end();) {
        if (needed.count(it->first)) { ++it; continue; }
        s_models[(size_t)it->second].solid = {};
        it = s_known.erase(it);
    }
}

// The number in s_models of the model in that file, read when it is first asked for; -1: it cannot be drawn
int model_of(const std::string& name, std::map<std::string, int>& known) {
    const auto had = known.find(name);
    if (had != known.end()) return had->second;
    int& number_of = known[name];
    number_of = -1;
    const auto file = s_files.find(name + ".tbht");
    if (file == s_files.end()) {
        plog("hd scene: %s: there is no model %s\n", s_level.c_str(), name.c_str());
        return -1;
    }
    const u64 hash = tbmap::fnv(file->second.data(), file->second.size());
    if (const auto had_it = s_known.find(hash); had_it != s_known.end()) return number_of = had_it->second;
    HdSolid solid;
    std::string why;
    const bool good = hd_textured_read(file->second, solid, why);
    if (!good) {
        plog("hd scene: %s: the model %s: %s\n", s_level.c_str(), name.c_str(), why.c_str());
        return -1;
    }
    number_of = (int)s_models.size();
    s_models.push_back({std::move(solid)});
    s_known[hash] = number_of;
    make_room();
    return number_of;
}

bool read_pose(const tbmap::Json& entry, std::map<std::string, int>& known, Pose& pose) {
    const bool right = number(entry, "size", 0.01, MOST_SIZE, pose.size) && number(entry, "turn", -360, 360, pose.turn) &&
                       number(entry, "up", -MOST_UP, MOST_UP, pose.up);
    if (!right) return false;
    pose.model = model_of(words(entry, "model"), known);
    return pose.model >= 0;
}

bool read_placed(const tbmap::Json& entry, std::map<std::string, int>& known, Placed& placed) {
    const tbmap::Json* at = entry.get("at");
    if (!at || at->kind != tbmap::Json::ARR || at->arr.size() != 2) return false;
    for (const tbmap::Json& v : at->arr) if (v.kind != tbmap::Json::NUM || !(v.num >= 0 && v.num <= MOST_SIDE)) return false;
    placed.x = at->arr[0].num;
    placed.down = at->arr[1].num;
    double shadow = 0;
    if (!number(entry, "shadow", 0, MOST_SHADOW, shadow)) return false;
    placed.shadow = (float)shadow;
    return read_pose(entry, known, placed.pose);
}

template <class Each> void each_of(const tbmap::Json& list, const char* key, const Each& each) {
    const tbmap::Json* entries = list.get(key);
    if (!entries || entries->kind != tbmap::Json::ARR) return;
    for (size_t i = 0; i < entries->arr.size(); i++)
        if (!each(entries->arr[i])) plog("hd scene: %s: entry %zu of \"%s\" is left out\n", s_level.c_str(), i + 1, key);
}

// The files are read when a view of the HD look first asks: a level played without it costs nothing
void read_files() {
    if (!s_unread) return;
    s_unread = false;
    const auto text = s_files.find(LIST);
    tbmap::Json list;
    if (text == s_files.end() || !tbmap::json_read(std::string(text->second.begin(), text->second.end()), list)) {
        plog("hd scene: %s: hd/%s is missing or not JSON\n", s_level.c_str(), LIST);
        s_files.clear();
        return;
    }
    forget_others();
    std::map<std::string, int> known;
    each_of(list, "instead_of", [&](const tbmap::Json& entry) {
        std::string object = words(entry, "object");
        for (char& letter : object) letter = (char)toupper((unsigned char)letter); // as the game keeps it
        Pose pose;
        if (object.empty() || !read_pose(entry, known, pose)) return false;
        s_instead[object] = pose;
        return true;
    });
    each_of(list, "placed", [&](const tbmap::Json& entry) {
        Placed placed;
        if (s_placed.size() >= MOST_PLACED || !read_placed(entry, known, placed)) return false;
        s_placed.push_back(placed);
        return true;
    });
    plog("hd scene: %s: %zu models, %zu objects changed, %zu decorations\n", s_level.c_str(), known.size(), s_instead.size(), s_placed.size());
    s_files.clear();
}

// Simpler versions of the models are made while the battle goes on, one model after the other, and used once they are there
void make_simpler() {
    if (s_simpler.valid()) {
        if (s_simpler.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return;
        Model& model = s_models[s_next_simpler - 1];
        const std::vector<HdSimpler> simpler = s_simpler.get();
        if (!model.solid.points.empty()) {
            hd_textured_add(model.solid, simpler);
            hd_textured_drop(model.solid, model.too_fine);
        }
    }
    while (s_next_simpler < s_models.size()) {
        const HdSolid& solid = s_models[s_next_simpler++].solid;
        const std::vector<u32> faces(solid.order.begin() + solid.outline, solid.order.end());
        if (faces.size() <= SIMPLE_ENOUGH) continue;
        s_simpler = std::async(std::launch::async, [points = solid.points, faces] { return hd_simpler_versions(points, faces); });
        return;
    }
}

// ---------------------------------------------------------------- where they stand
// How high the ground is, in the game's units (down is more); x, z in squares
double ground_at(double x, double z) {
    const int side = hd_side();
    const int left = std::clamp((int)std::floor(x), 0, side - 1), top = std::clamp((int)std::floor(z), 0, side - 1);
    const double right = std::clamp(x - left, 0.0, 1.0), down = std::clamp(z - top, 0.0, 1.0);
    const auto corner = [&](int cx, int cz) { return (double)(s16)mem_read16(mem_read32(VERTICES) + (u32)(cz * (side + 1) + cx) * 8); };
    const double far_side = corner(left, top) * (1 - right) + corner(left + 1, top) * right;
    const double near_side = corner(left, top + 1) * (1 - right) + corner(left + 1, top + 1) * right;
    return far_side * (1 - down) + near_side * down;
}

// `turned`: how what it stands for is turned, null: not at all
HdStanding stand(const Pose& pose, double x, double z, const double (*turned)[3]) {
    const double angle = pose.turn * PI / 180, c = std::cos(angle) * pose.size, s = std::sin(angle) * pose.size;
    const double own[3][3] = {{c, 0, -s}, {0, pose.size, 0}, {s, 0, c}};
    HdStanding o;
    o.model = pose.model;
    for (int row = 0; row < 3; row++) for (int column = 0; column < 3; column++) {
        o.place.m[row][column] = turned ? 0 : own[row][column];
        for (int k = 0; turned && k < 3; k++) o.place.m[row][column] += turned[row][k] * own[k][column];
    }
    o.place.m[0][3] = (x - hd_mid()) * SQUARE;
    o.place.m[1][3] = ground_at(x, z) - pose.up * SQUARE;
    o.place.m[2][3] = (z - hd_mid()) * SQUARE;
    return o;
}

} // namespace

void hd_scene_level(const std::vector<std::pair<std::string, std::vector<u8>>>& files, const std::string& level) {
    s_instead.clear();
    s_placed.clear();
    s_files = {files.begin(), files.end()};
    s_level = level;
    s_unread = !files.empty();
}

bool hd_scene_instead(const char* name, u32 object, HdStanding& standing) {
    if (!g_renderer->hd_textured()) return false;
    read_files();
    const auto found = s_instead.find(name);
    if (found == s_instead.end()) return false;
    double turned[3][3];
    for (int k = 0; k < 9; k++) turned[k / 3][k % 3] = scenery::turned(object, k) / 4096.0;
    const double x = hd_mid() + scenery::x(object) / SQUARE, z = hd_mid() + scenery::z(object) / SQUARE;
    standing = stand(found->second, x, z, turned);
    return true;
}

const HdSolid& hd_scene_solid(const HdStanding& standing) { return s_models[(size_t)standing.model].solid; }

void hd_scene_draw(const HdView& view, float ox, float oy, const GpuDrawState& st) {
    if (view.islands || view.strip || view.reach <= 0 || !g_renderer->hd_textured()) return;
    read_files();
    make_simpler();
    if (s_placed.empty()) return;
    scene::Drawing drawing(view);
    for (const Placed& placed : s_placed)
        if (placed.x <= hd_side() && placed.down <= hd_side()) {
            const HdStanding standing = stand(placed.pose, placed.x, placed.z(), nullptr);
            drawing.solid({}, standing.place, hd_scene_solid(standing));
        }
    drawing.show(ox, oy, st);
}

void hd_scene_shades(const std::function<void(float x, float z, float size)>& found) {
    if (!g_renderer->hd_textured()) return;
    read_files();
    for (const Placed& placed : s_placed) if (placed.shadow > 0) found((float)placed.x, (float)placed.z(), placed.shadow);
}
