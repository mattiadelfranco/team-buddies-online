// hd_scene.cpp - reads and draws the HD models a level brings with it (hd_scene.h).
#include "hd_scene.h"
#include "game_records.h"
#include "hd_simpler.h"
#include "hd_textured.h"
#include "region.h"
#include "tbmap.h"
#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <deque>
#include <future>
#include <map>

namespace {

const double SQUARE = 512;                 // the game's units along a square of the ground
const double PI = 3.14159265358979;
const u32 VERTICES = ra(0x800BB3E4u);      // -> the ground's corners, 8 bytes each: first how high it is there, down is more
const size_t MOST_PLACED = 1024;           // each is a drawing of its own for the card
const double MOST_SIZE = 64;               // times the size the model was made in
const double MOST_UP = 64;                 // squares
const double MOST_SIDE = 120;              // squares of the largest map
const double MOST_SHADOW = 1;              // a tree's
const size_t SIMPLE_ENOUGH = 3 * 1000;    // corners: a model of no more is drawn as it is from any distance
const float NEAREST = 16;                  // the game's units before the camera where the picture begins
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
std::deque<HdSolid> s_models;              // never emptied: what was drawn is kept for in-between frames
std::map<u64, int> s_known;                // those read so far, by their files' hash: a level picked again has them
std::future<std::vector<HdSimpler>> s_simpler; // being made for the model before s_next_simpler
size_t s_next_simpler = 0;                 // the first of s_models whose simpler versions are not begun
u64 s_pixels = 0;                          // of the picked level's models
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
    if (good) s_pixels += solid.picture->rgba.size();
    if (good && s_pixels > tbmap::MAX_LEVEL_PIXELS) why = "the level's models have too much picture together";
    if (!why.empty()) {
        plog("hd scene: %s: the model %s: %s\n", s_level.c_str(), name.c_str(), why.c_str());
        return -1;
    }
    number_of = (int)s_models.size();
    s_models.push_back(std::move(solid));
    s_known[hash] = number_of;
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
        hd_textured_add(s_models[s_next_simpler - 1], s_simpler.get());
    }
    while (s_next_simpler < s_models.size()) {
        const HdSolid& solid = s_models[s_next_simpler++];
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
        o.m[row][column] = turned ? 0 : own[row][column];
        for (int k = 0; turned && k < 3; k++) o.m[row][column] += turned[row][k] * own[k][column];
    }
    o.m[0][3] = (x - hd_mid()) * SQUARE;
    o.m[1][3] = ground_at(x, z) - pose.up * SQUARE;
    o.m[2][3] = (z - hd_mid()) * SQUARE;
    return o;
}

// ---------------------------------------------------------------- how a view sees them
// The view's camera taken apart: the game's own matrix, which turns the world before the camera, without the picture's size in it
struct Camera { double m[3][4]; float light[3]; };
Camera camera_of(const HdView& view) {
    Camera o;
    for (int column = 0; column < 4; column++) {
        const double deep = view.m[2][column] * 4096;
        o.m[0][column] = (view.m[0][column] * 4096 - deep * view.middle[0]) / (view.reach * view.wide);
        o.m[1][column] = (view.m[1][column] * 4096 - deep * view.middle[1]) / view.reach;
        o.m[2][column] = deep;
    }
    hd_model_light(o.m, o.light);
    return o;
}

HdBodySeen seen_by(const Camera& camera, const HdView& view, const HdStanding& standing) {
    HdBodySeen seen = {};
    for (int row = 0; row < 3; row++) {
        double length = 0;
        for (int column = 0; column < 4; column++) {
            double v = column == 3 ? camera.m[row][3] : 0;
            for (int k = 0; k < 3; k++) v += camera.m[row][k] * standing.m[k][column];
            seen.m[row][column] = (float)v;
            if (column < 3) length += v * v;
        }
        seen.row[row] = (float)(1 / std::sqrt(std::max(length, 1e-12)));
        seen.light[row] = camera.light[row];
    }
    const float line = hd_ink() * (float)gpu_display().h / 240; // as gpu.cpp gives it to the port's drawings
    seen.row[3] = std::max(1.5f * line / (float)view.reach * seen.m[2][3] * seen.row[2], 0.f);
    seen.screen[0] = (float)view.middle[0];
    seen.screen[1] = (float)view.middle[1];
    seen.screen[2] = (float)view.reach;
    seen.screen[3] = (float)view.wide;
    return seen;
}

// All of its box lies beyond one side of the picture, or behind the camera
bool out_of_sight(const HdSolid& solid, const HdBodySeen& seen, const float (&picture)[4]) {
    enum { LEFT = 1, RIGHT = 2, ABOVE = 4, BELOW = 8, BEHIND = 16 };
    int beyond = LEFT | RIGHT | ABOVE | BELOW | BEHIND;
    for (int corner = 0; corner < 8; corner++) {
        float c[3];
        for (int row = 0; row < 3; row++) {
            c[row] = seen.m[row][3];
            for (int k = 0; k < 3; k++) c[row] += seen.m[row][k] * (solid.mid[k] + (corner >> k & 1 ? 1.f : -1.f) * (solid.half[k] + seen.row[3] * solid.out));
        }
        const float x = seen.screen[0] * c[2] + c[0] * seen.screen[2] * seen.screen[3], y = seen.screen[1] * c[2] + c[1] * seen.screen[2];
        beyond &= (x < picture[0] * c[2] ? LEFT : 0) | (x > picture[2] * c[2] ? RIGHT : 0) | (y < picture[1] * c[2] ? ABOVE : 0) |
                  (y > picture[3] * c[2] ? BELOW : 0) | (c[2] < NEAREST ? BEHIND : 0);
    }
    return beyond != 0;
}

} // namespace

void hd_scene_level(const std::vector<std::pair<std::string, std::vector<u8>>>& files, const std::string& level) {
    s_instead.clear();
    s_placed.clear();
    s_pixels = 0;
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

void hd_scene_draw(const HdView& view, float ox, float oy, const GpuDrawState& st) {
    if (view.islands || view.strip || view.reach <= 0 || !g_renderer->hd_textured()) return;
    read_files();
    make_simpler();
    if (view.standing.empty() && s_placed.empty()) return;
    const Camera camera = camera_of(view);
    const float picture[4] = {(float)st.clip_x1 - ox, (float)st.clip_y1 - oy, (float)(st.clip_x2 + 1) - ox, (float)(st.clip_y2 + 1) - oy};
    GpuDrawState deep = st;
    deep.hd_deep = DEEP_SOLID;
    deep.hd_thing = 0; // each is a thing of its own
    static HdShown shown;
    const auto draw = [&](const HdStanding& standing) {
        const HdSolid& solid = s_models[(size_t)standing.model];
        const HdBodySeen seen = seen_by(camera, view, standing);
        if (out_of_sight(solid, seen, picture)) return;
        shown.clear();
        hd_textured_show(solid, seen, shown);
        g_renderer->hd_shown(shown, ox, oy, deep);
    };
    for (const HdStanding& standing : view.standing) draw(standing);
    for (const Placed& placed : s_placed)
        if (placed.x <= hd_side() && placed.down <= hd_side()) draw(stand(placed.pose, placed.x, placed.z(), nullptr));
}

void hd_scene_shades(const std::function<void(float x, float z, float size)>& found) {
    if (!g_renderer->hd_textured()) return;
    read_files();
    for (const Placed& placed : s_placed) if (placed.shadow > 0) found((float)placed.x, (float)placed.z(), placed.shadow);
}
