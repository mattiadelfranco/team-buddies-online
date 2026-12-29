// hd_model.cpp - trial of the HD look (TB_HD): the models drawn as shapes of the port's own, in place of the game's few
// flat faces, and flat faces with pictures of the port's own.
//
// The routines that write a model's faces are hooked (hd_source.cpp): which model it is (by a hash of its data), the
// matrix it is seen with, the light, the palette. The buddies are hd_buddy.cpp's.
#include "game/hd/buddies/buddy_pose.h"
#include "game/hd/buddies/hd_buddy.h"
#include "hd_kept.h"
#include "game/hd/ground/hd_world.h"
#include "game/battle/vehicles/vehicle_set.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <deque>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <unordered_map>
#include <unordered_set>

extern u64 g_dbg_frames;

namespace {

struct V3 { float x, y, z; };
struct Rgb { float r, g, b; };
V3 operator+(V3 a, V3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
V3 operator-(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
V3 operator*(V3 a, float k) { return {a.x * k, a.y * k, a.z * k}; }
float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
V3 cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
V3 unit(V3 a) { const float l = std::sqrt(dot(a, a)); return l > 0 ? a * (1 / l) : V3{0, 0, 1}; }
float smooth(float a, float b, float x) { const float t = std::clamp((x - a) / (b - a), 0.f, 1.f); return t * t * (3 - 2 * t); }
Rgb mix(Rgb a, Rgb b, float t) { return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t}; }
const Rgb K_INK = {13, 13, 14}, K_WHITE = {255, 255, 255};
Rgb by(Rgb c, float k) { return {std::min(255.f, c.r * k), std::min(255.f, c.g * k), std::min(255.f, c.b * k)}; }
Rgb deep(Rgb c, float k = 1) { auto f = [k](float v) { v /= 255; return 255 * k * (0.52f * v * v + 0.10f * v); }; return {f(c.r), f(c.g), f(c.b)}; } // its own shade: darker and fuller

// ---------------------------------------------------------------- one model as it was drawn
struct Seen {
    bool pole = false, near_ = false; u32 object = 0; int team = -1; int arm = -1; // hd_arms.cpp's
    HdBuddy buddy;
    u32 ridden = 0; int view = 0; // the vehicle it is of or in, and which view it is in
    int group = 0; u32 unit = 0; // the buddy's whose it is, or who has it
    int age = 0, drawn = 0; // where on the screen its view is, 0: not yet
    u32 lo = 0, hi = 0, model = 0, col = 0;
    u16 clut = 0, page = 0; int u = 0, v = 0;
    double m[3][3], at[3];
    V3 light;
    float ox = 0, oy = 0, h = 0, wide = 1, bright = 1;
};
std::vector<Seen> s_built, s_sent;
bool hd_model_disc(const Seen& s) { return s.arm >= 0 && hd_arm_when(s.arm) == HdArm::FIRST; }
struct Limb { u32 lo, hi; double at[3]; bool trunk; int age; bool water = false, bowl = false; };
std::unordered_map<int, HdShown> s_turrets; // those of this list, drawn
std::vector<Limb> s_limbs; // every part of every model, for who sits in a turret
struct Hull { u32 model, ridden; int view, age; double m[3][3], at[3]; };
std::vector<Hull> s_hulls; // the parts of vehicles that somebody is in
Seen s_open;
bool s_on;

u32 hash_of(u32 a) {
    u32 h = 2166136261u;
    for (int guard = 0; guard < 4096; guard++) {
        const u32 w = mem_read32(a);
        const int n = !w ? 1 : !(w >> 31) ? 10 : w >> 30 & 1 ? 3 : 1;
        for (int k = 0; k < n; k++, a += 4) h = (h ^ mem_read32(a)) * 16777619u;
        if (!w) break;
    }
    return h;
}
// each corner of a mesh, as the game reads it (ENG 800AFBF8): three come at once, for the faces after them
template <class Each> void each_corner(u32 mesh, const Each& each) {
    static const u32 PLACE[3][3] = {{4, 6, 36}, {8, 10, 16}, {12, 14, 18}};   // of x, y and z of the three
    const u32 CORNERS_BYTES = 40, TWO_WORDS = 12, ONE_WORD = 4;
    u32 at = mesh;
    for (int guard = 0; guard < 4096; guard++) {
        const u32 word = mem_read32(at);
        if (!word) return;
        if (word >> 31) {   // a face
            at += word >> 30 & 1 ? TWO_WORDS : ONE_WORD;
            continue;
        }
        for (const auto& place : PLACE) each({(s16)mem_read16(at + place[0]), (s16)mem_read16(at + place[1]), (s16)mem_read16(at + place[2])});
        at += CORNERS_BYTES;
    }
}
Rgb texel(const Seen& s, int u, int v) { // of the picture it is drawn with, now
    const u16* vr = gpu_vram();
    u += s.u; v += s.v;
    const int tx = (s.page & 15) * 64, ty = (s.page >> 4 & 1) * 256, cx = (s.clut & 63) * 16, cy = s.clut >> 6 & 511;
    const int i = (s.page >> 7 & 3) == 0 ? vr[((ty + v) & 511) * 1024 + ((tx + u / 4) & 1023)] >> ((u & 3) * 4) & 15
                                         : vr[((ty + v) & 511) * 1024 + ((tx + u / 2) & 1023)] >> ((u & 1) * 8) & 255;
    const u16 c = vr[cy * 1024 + ((cx + i) & 1023)];
    return {(c & 31) * 255 / 31.f, (c >> 5 & 31) * 255 / 31.f, (c >> 10 & 31) * 255 / 31.f};
}
const Rgb TEAMS[9] = {{0, 123, 255}, {189, 107, 66}, {156, 197, 82}, {255, 132, 16}, {255, 82, 82}, {181, 0, 230}, {189, 16, 0}, {239, 255, 0}, {115, 115, 132}};
// the teams' colours, for the PlayStation's plain ones: the cloth's and the darker one of the face's band
void team_of(Rgb c, Rgb& cloth, Rgb& band) {
    struct Team { Rgb game, cloth, band; };
    static const Team T[] = {{{0, 123, 255}, {56, 110, 182}, {34, 66, 130}}, {{255, 0, 0}, {222, 62, 32}, {150, 28, 34}}};
    for (const Team& t : T) if (std::fabs(c.r - t.game.r) + std::fabs(c.g - t.game.g) + std::fabs(c.b - t.game.b) < 100) { cloth = t.cloth; band = t.band; return; }
    cloth = {c.r * 0.76f + 34, c.g * 0.76f + 26, c.b * 0.62f + 26}; // the same step from plain to painted
    band = {cloth.r * 0.64f, cloth.g * 0.52f, cloth.b * 0.72f};
}

// The mock-up's light: one direction in the world, for all; from low where a face is turned away to 1.03. The view's camera
// (hd_source.cpp) says how the world lies in it: its x and z axes; up is square to both.
const V3 LIGHT = {-0.683f, 0.75f, -0.347f};
struct Eye { float ox = 0, oy = 0, x = 0, y = 1; } s_eye; // how many pixels wide and high a thing as big as its distance is
V3 s_light = unit({-0.683f, -0.75f, -0.347f}), s_x, s_up, s_z;
bool s_world = false;
float lit(V3 n, float low) { return low + (1.03f - low) * smooth(-0.35f, 0.85f, dot(n, s_light)); }
V3 seen_at(const HdVertex& v) { return {(v.x - s_eye.ox) * v.w / s_eye.x, (v.y - s_eye.oy) * v.w / s_eye.y, v.w}; } // from the screen back to the view

} // namespace

void hd_model_camera(const HdView& c) {
    if (s_eye.x <= 0) return;
    auto axis = [&](int k) { const double* a[3] = {c.m[0], c.m[1], c.m[2]}; return unit({(float)((a[0][k] - s_eye.ox * a[2][k]) / s_eye.x), (float)((a[1][k] - s_eye.oy * a[2][k]) / s_eye.y), (float)a[2][k]}); };
    s_x = axis(0); s_z = axis(2); s_up = unit(cross(s_x, s_z));
    if (s_up.y > 0) s_up = s_up * -1;
    s_light = unit(s_x * LIGHT.x + s_up * LIGHT.y + s_z * LIGHT.z);
    s_world = true;
    static const bool tell = getenv("TB_HD_DUMP") != nullptr;
    static int told = 0;
    if (tell && told++ % 20000 == 0) plog("axes x %.2f %.2f %.2f up %.2f %.2f %.2f z %.2f %.2f %.2f light %.2f %.2f %.2f\n", s_x.x, s_x.y, s_x.z, s_up.x, s_up.y, s_up.z, s_z.x, s_z.y, s_z.z, s_light.x, s_light.y, s_light.z);
}

void hd_model_light(const double (&world)[3][4], float (&light)[3]) {
    const double from[3] = {LIGHT.x, -LIGHT.y, LIGHT.z}; // in the game's world down is more
    for (int row = 0; row < 3; row++) {
        const double* r = world[row];
        const double length = std::sqrt(r[0] * r[0] + r[1] * r[1] + r[2] * r[2]); // the picture is squeezed through the matrix
        light[row] = length > 0 ? (float)((r[0] * from[0] + r[1] * from[1] + r[2] * from[2]) / length) : 0;
    }
}

// Whose base it is, by the game's number of the colour (hd_buddy_team); -1: not known. The mountain's has no colour of its team in the palette.
static int team_of_base(u32 object) {
    if (!hd_in_ram(object)) return -1;
    const u32 side = mem_read32(object + 0xBC), team = hd_in_ram(side) ? mem_read32(side + 0x144) : 0, colour = hd_in_ram(team) ? mem_read32(team) : 9;
    return colour < 9 ? (int)colour : -1;
}

// The hills in the middle of the story map's islands: 256 high from the bottom of the hole they stand in, 16 sides
static bool hill_of(u32 hash) {
    static const u32 HILL[] = {0x12F3EC19, 0xC7AEB0BF, 0xEAC3C5EB, 0x3B2DF894, 0xA0B00B3C, 0xFF986A3A, 0xDA7D46B6, 0x68626BB2};
    return std::find(std::begin(HILL), std::end(HILL), hash) != std::end(HILL);
}
struct Hill { u32 lo = 0, hi = 0; float at[2][16][2] = {}; int age = 0; double foot[3] = {}; }; // its foot on the screen: below, above; the middle of it
static std::vector<Hill> s_hills;
static bool s_hill_open;

// For who makes a model for a vehicle (tools/hd_textured_obj.py): the hash of each of its meshes and the box it lies in
static void tell_vehicle_part(int number, u32 mesh, u32 hash) {
    static std::set<std::pair<int, u32>> told;
    if (!told.insert({number, hash}).second) return;
    int lowest[3] = {32767, 32767, 32767}, highest[3] = {-32768, -32768, -32768};
    each_corner(mesh, [&](const int (&corner)[3]) {
        for (int k = 0; k < 3; k++) {
            lowest[k] = std::min(lowest[k], corner[k]);
            highest[k] = std::max(highest[k], corner[k]);
        }
    });
    plog("hd: vehicle %d mesh %08X box %d,%d,%d,%d,%d,%d\n", number, hash, lowest[0], lowest[1], lowest[2], highest[0], highest[1], highest[2]);
}

u32 hd_mesh_hash(u32 mesh) { return hash_of(mesh); }
void hd_model_open(u32 model, u32 clut, u32 page, u32 col, u32 pos, u32 object) {
    s_on = false;
    const u32 hash = hash_of(model);
    const HdBuddy buddy = hd_buddy_part(hash);
    static const bool tell = getenv("TB_HD_DUMP") != nullptr;
    if (const int number = tell ? vehicle_of_object(object) : -1; number >= 0) tell_vehicle_part(number, model, hash);
    if (tell) { static std::map<u32, u32> told; if (told.insert({hash, model}).second) plog("model %08X hash %08X buddy %d\n", model, hash, (int)buddy.part); }
    Seen s;
    s.buddy = buddy; s.group = hd_buddy_group(); s.unit = s.group ? object : 0; s.lo = pos; s.model = model; s.col = col & 0xFFFFFF;
    s.clut = (u16)(clut >> 16); s.page = (u16)page; s.u = clut & 255; s.v = clut >> 8 & 255;
    auto half = [](u32 reg, int k) { const u32 w = gte_read_ctrl(reg + (u32)k / 2); return (double)(s16)(k & 1 ? w >> 16 : w); };
    for (int k = 0; k < 9; k++) s.m[k / 3][k % 3] = half(0, k) / 4096;
    for (int k = 0; k < 3; k++) s.at[k] = gte_fine_tr(k);
    buddy_pose(buddy, s.m, s.at);
    s.light = unit({(float)half(8, 0), (float)half(8, 1), (float)half(8, 2)});
    s.ox = (float)((s32)gte_read_ctrl(24) / 65536.0); s.oy = (float)((s32)gte_read_ctrl(25) / 65536.0);
    s.h = (float)(gte_read_ctrl(26) & 0xFFFF);
    s.wide = g_gpu_widescreen_hack ? g_gpu_widescreen_q16 / 65536.f : 1.f;
    // the game squeezes the picture through the matrix, a row for each direction: the rows' lengths say how much
    auto len = [&](int r) { return (float)std::sqrt(s.m[r][0] * s.m[r][0] + s.m[r][1] * s.m[r][1] + s.m[r][2] * s.m[r][2]); };
    if (len(2) > 0) s_eye = {s.ox, s.oy, s.h * s.wide * len(0) / len(2), s.h * len(1) / len(2)};
    s.arm = hd_arm_of_vehicle(hash, object);
    if (s.arm < 0) {
        const int ports = hd_arm_of(hash, model);
        s.arm = hd_arm_painted(ports, model, object, hash, hd_fx_shot_weapon());
        if (s.arm != ports && hd_fx_shot_weapon() >= 0) hd_fx_shot_own();   // a shot in flight with a look of its set: that is drawn, not the effects' own
    }
    s.near_ = hash == 0xC26660ABu;
    s.pole = hash == 0x6F32AFB5u; // a base's flag
    if (s.arm >= 0 && hd_arm_world(s.arm)) { s.object = object; s.team = team_of_base(object); }
    if (s_limbs.size() < 4096) s_limbs.push_back({pos, pos, {s.at[0], s.at[1], s.at[2]}, buddy.part == HdBuddy::BODY, 0, hash == 0x6B7365CEu || hash == 0x3B5C3A05u || hash == 0xDF3DC8B5u, hash == 0x5618E8C5u});
    s.view = hd_src_views();
    s.ridden = hd_buddy_ridden();
    if (s.ridden && !buddy.part && s_hulls.size() < 1024) {
        Hull h{model, s.ridden, s.view, 0, {}, {}};
        for (int r = 0; r < 3; r++) { h.at[r] = s.at[r]; for (int c = 0; c < 3; c++) h.m[r][c] = s.m[r][c]; }
        s_hulls.push_back(h);
    }
    s_hill_open = hill_of(hash);
    if (s_hill_open) {
        Hill h;
        h.lo = pos;
        const double foot = hash == 0x12F3EC19u ? -256 : 0;
        for (int high = 0; high < 2; high++) for (int k = 0; k < 16; k++) {
            const double a = 0.39269908 * k, p[3] = {foot + 256 * high, 767.5 * std::cos(a), 767.5 * std::sin(a)};
            double c[3];
            for (int r = 0; r < 3; r++) c[r] = s.m[r][0] * p[0] + s.m[r][1] * p[1] + s.m[r][2] * p[2] + s.at[r];
            h.at[high][k][0] = c[2] > 0 ? (float)(s.ox + c[0] * s.h * s.wide / c[2]) : 1e6f;
            h.at[high][k][1] = c[2] > 0 ? (float)(s.oy + c[1] * s.h / c[2]) : 1e6f;
        }
        for (int r = 0; r < 3; r++) h.foot[r] = s.m[r][0] * foot + s.at[r];
        s_hills.push_back(h);
    }
    if (s.arm < 0 && !buddy.part) return;
    s_open = s;
    s_on = true;
}

void hd_model_close(u32 pos) {
    if (!s_limbs.empty() && s_limbs.back().hi == s_limbs.back().lo && pos > s_limbs.back().lo) s_limbs.back().hi = pos;
    if (s_hill_open) { s_hills.back().hi = pos; s_hill_open = false; }
    if (!s_on) return;
    s_on = false;
    s_open.hi = pos;
    if (pos > s_open.lo && s_built.size() < 2048) s_built.push_back(s_open);
}

void hd_model_spot(u32 lo, u32 hi) {
    for (auto l = s_limbs.rbegin(); l != s_limbs.rend() && !l->age; ++l) if (l->lo < hi && l->hi > lo) return;
    if (s_limbs.size() < 4096) s_limbs.push_back({lo, hi, {gte_fine_tr(0), gte_fine_tr(1), gte_fine_tr(2)}, false, 0});
}

void hd_model_forget(u32 lo, u32 hi) { // the packets there are written over
    s_built.erase(std::remove_if(s_built.begin(), s_built.end(), [&](const Seen& s) { return s.lo >= lo && s.lo < hi; }), s_built.end());
    s_limbs.erase(std::remove_if(s_limbs.begin(), s_limbs.end(), [&](const Limb& l) { return l.lo >= lo && l.lo < hi; }), s_limbs.end());
}
// How high the opening that a body comes out of is on it: where the body's middle goes through a face of the vehicle, the highest.
// The game sorts the faces of the two, and its body goes down into the hull; the port's, in one piece, ends at the rim.
static float rim_of(const Seen& body) {
    double best = 0;
    for (const Hull& h : s_hulls) {
        if (h.ridden != body.ridden || h.view != body.view) continue;
        double back[3][3], from[3], along[3];
        const double (&m)[3][3] = h.m;
        const double det = m[0][0] * (m[1][1] * m[2][2] - m[1][2] * m[2][1]) - m[0][1] * (m[1][0] * m[2][2] - m[1][2] * m[2][0]) + m[0][2] * (m[1][0] * m[2][1] - m[1][1] * m[2][0]);
        if (std::fabs(det) < 1e-9) continue;
        for (int r = 0; r < 3; r++) for (int c = 0; c < 3; c++) {
            const int a = (c + 1) % 3, e = (c + 2) % 3, d = (r + 1) % 3, f = (r + 2) % 3;
            back[r][c] = (m[a][d] * m[e][f] - m[a][f] * m[e][d]) / det;
        }
        for (int r = 0; r < 3; r++) {
            from[r] = along[r] = 0;
            for (int c = 0; c < 3; c++) { from[r] += back[r][c] * (body.at[c] - h.at[c]); along[r] += back[r][c] * body.m[c][0]; }
        }
        double corner[64][3] = {};
        auto face = [&](int i, int j, int k) {
            double p[3], q[3], n[3], o[3];
            for (int r = 0; r < 3; r++) { p[r] = corner[j][r] - corner[i][r]; q[r] = corner[k][r] - corner[i][r]; o[r] = from[r] - corner[i][r]; }
            for (int r = 0; r < 3; r++) n[r] = along[(r + 1) % 3] * q[(r + 2) % 3] - along[(r + 2) % 3] * q[(r + 1) % 3];
            const double d = p[0] * n[0] + p[1] * n[1] + p[2] * n[2];
            if (std::fabs(d) < 1e-6) return;
            const double u = (o[0] * n[0] + o[1] * n[1] + o[2] * n[2]) / d;
            for (int r = 0; r < 3; r++) n[r] = o[(r + 1) % 3] * p[(r + 2) % 3] - o[(r + 2) % 3] * p[(r + 1) % 3];
            const double v = (along[0] * n[0] + along[1] * n[1] + along[2] * n[2]) / d, x = (q[0] * n[0] + q[1] * n[1] + q[2] * n[2]) / d;
            if (u < 0 || v < 0 || u + v > 1) return;
            if (x < 250) best = std::max(best, x);
        };
        u32 a = h.model; // as the game reads it (ENG 800AFBF8)
        for (int guard = 0; guard < 4096; guard++) {
            const u32 w = mem_read32(a);
            if (!w) break;
            const int f[4] = {(int)(w & 63), (int)(w >> 6 & 63), (int)(w >> 12 & 63), (int)(w >> 18 & 63)};
            if (!(w >> 31)) {
                static const u32 AT[3][3] = {{4, 6, 36}, {8, 10, 16}, {12, 14, 18}};
                for (int k = 0; k < 3; k++) for (int r = 0; r < 3; r++) corner[f[k]][r] = (s16)mem_read16(a + AT[k][r]);
                a += 40;
                continue;
            }
            face(f[0], f[1], f[2]);
            if (f[3]) face(f[1], f[2], f[3]);
            a += w >> 30 & 1 ? 12 : 4;
        }
    }
    return best > 0 ? (float)(std::lround(best / 4) * 4) : 0.f;
}

void hd_model_list() { // a list goes out: which of the models noted are in it is asked packet by packet
    s_sent.clear();
    s_turrets.clear();
    for (Seen& s : s_built) if (s.age < 100) s_sent.push_back(s);
    std::sort(s_sent.begin(), s_sent.end(), [](const Seen& a, const Seen& b) { return a.lo < b.lo; });
    std::unordered_map<int, const Seen*> bodies; // hands move with theirs
    for (const Seen& s : s_sent) if (s.buddy.part == HdBuddy::BODY) bodies[s.buddy.group] = &s;
    if (!s_hulls.empty()) {
        for (Seen& s : s_sent) if (s.buddy.part == HdBuddy::BODY && s.ridden) s.buddy.rim = rim_of(s);
    }
    for (Seen& s : s_sent) {
        auto b = bodies.find(s.buddy.group);
        if (b == bodies.end()) continue;
        s.buddy.rim = b->second->buddy.rim;
        for (int r = 0; r < 3; r++) { s.buddy.bat[r] = b->second->at[r]; for (int c = 0; c < 3; c++) s.buddy.bm[r][c] = b->second->m[r][c]; }
    }
}
HdArm hd_model_arm(int which) {
    const int arm = s_sent[(size_t)which].arm;
    return arm < 0 ? HdArm::NO : hd_arm_when(arm);
}
int hd_model_of(u32 addr) {
    auto s = std::upper_bound(s_sent.begin(), s_sent.end(), addr, [](u32 a, const Seen& b) { return a < b.lo; });
    if (s == s_sent.begin() || addr >= (--s)->hi) return -1;
    s->age = 100;
    return (int)(s - s_sent.begin());
}
bool hd_model_near(int which) { const Seen& s = s_sent[(size_t)which]; return hd_model_disc(s) && s.near_; }
bool hd_model_hill(u32 addr, bool& sunk) {
    sunk = false;
    for (Hill& h : s_hills) {
        if (addr < h.lo || addr >= h.hi) continue;
        h.age = 100;
        u32 at = 0x80000000u | (addr + 4);
        while (mem_read32(at) >> 24 >= 0xE1) at += 4; // its settings come first
        const u32 cmd = mem_read32(at) >> 24, per = 1 + (cmd >> 4 & 1) + (cmd >> 2 & 1);
        int low = 0, on = 0;
        for (u32 k = 0; k < 4 && (cmd & 0xE8) == 0x28; k++) {
            const u32 xy = mem_read32(at + 4 + k * per * 4);
            const float x = (float)((s32)(xy << 21) >> 21), y = (float)((s32)(xy << 5) >> 21);
            for (int high = 0; high < 2; high++) if (std::any_of(std::begin(h.at[high]), std::end(h.at[high]), [&](const float (&p)[2]) { return std::fabs(p[0] - x) < 2 && std::fabs(p[1] - y) < 2; })) { on++; low += !high; break; }
        }
        sunk = on == 4 && low == 2;
        return true;
    }
    return false;
}
int hd_model_hill_face(int which, u32 addr) {
    const Seen& s = s_sent[(size_t)which];
    u32 at = 0x80000000u | (addr + 4);
    while (mem_read32(at) >> 24 >= 0xE1) at += 4;
    const u32 cmd = mem_read32(at) >> 24, tex = cmd >> 2 & 1, per = 1 + (cmd >> 4 & 1) + tex, n = cmd & 8 ? 4 : 3;
    if ((cmd & 0xE0) != 0x20) return HILL_KEPT;
    if (tex) {
        int b[4] = {255, 255, 0, 0};
        for (u32 k = 0; k < n; k++) { const u32 t = mem_read32(at + 8 + k * per * 4); const int u = ((int)(t & 255) - s.u) & 255, v = ((int)(t >> 8 & 255) - s.v) & 255; /* one dune's face ends past the page and shows a crate in the game */ b[0] = std::min(b[0], u); b[1] = std::min(b[1], v); b[2] = std::max(b[2], u); b[3] = std::max(b[3], v); }
        if (!hd_hill_own(s.arm, b[0], b[1], b[2], b[3])) return hd_hill_low(s.arm) ? HILL_UNDER : HILL_KEPT;
    }
    const int m = hd_hill_mounds(s.arm, [&](int corners, const std::array<std::array<float, 3>, 4>& p) {
        if (corners != (int)n) return false;
        for (int j = 0; j < corners; j++) {
            double c[3];
            for (int r = 0; r < 3; r++) c[r] = s.m[r][0] * p[(size_t)j][0] + s.m[r][1] * p[(size_t)j][1] + s.m[r][2] * p[(size_t)j][2] + s.at[r];
            if (c[2] <= 0) return false;
            const double x = s.ox + c[0] * s.h * s.wide / c[2], y = s.oy + c[1] * s.h / c[2];
            bool found = false;
            for (u32 k = 0; k < n && !found; k++) { const u32 xy = mem_read32(at + 4 + k * per * 4); found = std::fabs((float)((s32)(xy << 21) >> 21) - x) < 2 && std::fabs((float)((s32)(xy << 5) >> 21) - y) < 2; }
            if (!found) return false;
        }
        return true;
    });
    return m < 0 ? HILL_GROUND : HILL_RAISED + m;
}
namespace { bool eye_of(const Seen& s, double (&eye)[3]); }
bool hd_model_hill_far(int which, int mound) {
    const Seen& s = s_sent[(size_t)which];
    double eye[3], sum[3] = {};
    if (!eye_of(s, eye)) return false;
    hd_hill_mounds(s.arm, [&](int, const std::array<std::array<float, 3>, 4>& p) { for (int k = 0; k < 3; k++) sum[k] += p[0][(size_t)k]; return false; }, mound);
    return sum[1] * eye[1] + sum[2] * eye[2] < 0;
}
bool hd_model_hill_part(u32 addr) {
    if (s_hills.empty()) return false;
    for (const Seen& s : s_sent) if (s.arm >= 0 && hd_arm_when(s.arm) == HdArm::FIRST && s.near_) return hd_model_stands((int)(&s - &s_sent[0]), addr) == 1;
    return false;
}
bool hd_model_bowl(u32 addr) {
    for (const Limb& l : s_limbs) if (addr >= l.lo && addr < l.hi) return l.bowl;
    return false;
}
bool hd_model_water(u32 addr) { // what lies in a hill's ponds
    for (const Limb& l : s_limbs) if (addr >= l.lo && addr < l.hi) return l.water;
    return false;
}
static void on_island(const Seen& s, const double (&at)[3], double (&p)[3]) { // a place of the camera's, by the island's own axes
    p[0] = p[1] = p[2] = 0;
    for (int r = 0; r < 3; r++) {
        const double len = s.m[r][0] * s.m[r][0] + s.m[r][1] * s.m[r][1] + s.m[r][2] * s.m[r][2];
        if (len > 0) for (int c = 0; c < 3; c++) p[c] += s.m[r][c] * (at[r] - s.at[r]) / len;
    }
}
bool hd_model_flies(int which) {
    for (const Hill& h : s_hills) {
        if (h.age != 100) continue; // of another list
        double p[3];
        on_island(s_sent[(size_t)which], h.foot, p);
        return std::fabs(p[0]) > 4;
    }
    return false;
}
int hd_model_stands(int which, u32 addr) {
    const Seen& s = s_sent[(size_t)which];
    for (const Limb& l : s_limbs) {
        if (addr < l.lo || addr >= l.hi) continue;
        double p[3], eye[3];
        const double none[3] = {};
        on_island(s, l.at, p);
        on_island(s, none, eye);
        const double far_ = std::hypot(p[1], p[2]);
        return far_ < 790 ? 1 : far_ < 1700 && p[1] * eye[1] + p[2] * eye[2] > -250 * std::hypot(eye[1], eye[2]) ? 2 : 0;
    }
    return 0;
}
void hd_model_sent() {
    s_hulls.erase(std::remove_if(s_hulls.begin(), s_hulls.end(), [](Hull& h) { return ++h.age > 2; }), s_hulls.end());
    s_hills.erase(std::remove_if(s_hills.begin(), s_hills.end(), [](Hill& h) { return ++h.age > 2; }), s_hills.end());
    std::unordered_map<u32, bool> gone;
    for (const Seen& s : s_sent) if (s.age == 100) gone[s.lo] = true;
    s_built.erase(std::remove_if(s_built.begin(), s_built.end(), [&](Seen& s) { return gone.count(s.lo) || ++s.age > 2; }), s_built.end());
    s_limbs.erase(std::remove_if(s_limbs.begin(), s_limbs.end(), [&](Limb& l) { return l.lo == l.hi || hd_src_packet(l.lo).obj || ++l.age > 2; }), s_limbs.end());
}

namespace {
bool eye_of(const Seen& s, double (&eye)[3]) { // where the camera is, from the model
    const double (&m)[3][3] = s.m;
    const double det = m[0][0] * (m[1][1] * m[2][2] - m[1][2] * m[2][1]) - m[0][1] * (m[1][0] * m[2][2] - m[1][2] * m[2][0]) + m[0][2] * (m[1][0] * m[2][1] - m[1][1] * m[2][0]);
    if (std::fabs(det) < 1e-9) return false;
    for (int r = 0; r < 3; r++) {
        eye[r] = 0;
        for (int c = 0; c < 3; c++) {
            const int a = (c + 1) % 3, b = (c + 2) % 3, d = (r + 1) % 3, e = (r + 2) % 3;
            eye[r] -= (m[a][d] * m[b][e] - m[a][e] * m[b][d]) / det * s.at[c];
        }
    }
    return true;
}
bool all_white(u16 clut) { // hit, or giving an order: every colour of the palette is white for a moment
    const u16* p = gpu_vram() + (clut >> 6 & 511) * 1024 + (clut & 63) * 16;
    for (int i = 1; i < 16; i++) if ((p[i] & 0x7FFF) != 0x7FFF) return false;
    return true;
}
const u16* palette_at(u16 clut) { return gpu_vram() + (clut >> 6 & 511) * 1024 + (clut & 63) * 16; }
Rgb colour_in(const u16* p, int place) { return {(p[place] & 31) * 255 / 31.f, (p[place] >> 5 & 31) * 255 / 31.f, (p[place] >> 10 & 31) * 255 / 31.f}; }
Rgb team_in(const u16* p, float& how_far) { // the team with a colour of its own in the palette; how_far: from that colour
    Rgb team = TEAMS[0];
    float best = 1e9f;
    for (Rgb t : TEAMS) for (int i = 1; i < 16; i++) {
        const Rgb c = colour_in(p, i);
        const float d = std::fabs(c.r - t.r) + std::fabs(c.g - t.g) + std::fabs(c.b - t.b);
        if (d < best) { best = d; team = t; }
    }
    how_far = best;
    return team;
}
Rgb most_vivid_in(const u16* p) {
    const auto vivid = [](Rgb c) { return std::max({c.r, c.g, c.b}) - std::min({c.r, c.g, c.b}); };
    Rgb most = colour_in(p, 1);
    for (int i = 2; i < 16; i++) if (vivid(colour_in(p, i)) > vivid(most)) most = colour_in(p, i);
    return most;
}
// What the port's drawing `arm` wears for a thing with this palette: its team's colours, and one of ours that is nobody's - a lamp on
// or off, a bench of one park or the other - the colour that its palette is there for
void colours_of_palette(int arm, u16 clut, Rgb& cloth, Rgb& band) {
    constexpr float A_TEAMS = 20;                  // the palettes' rounding of a team's colour is less than that
    const u16* p = palette_at(clut);
    float how_far = 0;
    team_of(team_in(p, how_far), cloth, band);
    if (how_far <= A_TEAMS || !hd_arm_loose(arm)) return;
    cloth = most_vivid_in(p);
    band = by(cloth, 0.64f);
}
// A turret: the barrel comes out of the body, and one that points down goes through the base too. Of the three parts none is before
// another as a whole, so the barrel is cut by the planes of the other two.
void draw_arm(const Seen& s, float line_w, HdPacket::Turn turn, HdShown& out, const std::vector<HdVertex>* stuck = nullptr, const Seen* barrel = nullptr, const Seen* base = nullptr) {
    HdArmView v{s.m, s.at, s.ox, s.oy, s.h, s.wide, {}, {s_light.x, s_light.y, s_light.z}, 1.5f * line_w / s.h * (float)s.at[2], all_white(s.clut), turn, {}};
    Rgb cloth, band;
    colours_of_palette(s.arm, s.clut, cloth, band);
    if (s.team >= 0) { // a world's base is as its buddies are
        const u8 (&own)[2][3] = hd_buddy_team(s.team);
        cloth = {(float)own[0][0], (float)own[0][1], (float)own[0][2]};
        band = s.team == 8 ? by(cloth, 0.8f) : Rgb{(float)own[1][0], (float)own[1][1], (float)own[1][2]}; // the yellow buddies' dark one is brown
    }
    // the rings of a flag's pole: the palette has their colour in its tenth place, and a yellow no team's is
    if (s.pole) cloth = band = colour_in(palette_at(s.clut), 9);
    if (hd_model_disc(s)) { // the story map's eight, a palette each: the icing, and the patches on it
        static const Rgb OF[8][2] = {{{240, 188, 74}, {214, 152, 48}}, {{98, 184, 74}, {60, 146, 62}}, {{244, 248, 253}, {204, 220, 238}}, {{66, 160, 88}, {36, 122, 72}},
                                     {{132, 200, 74}, {82, 162, 58}}, {{178, 206, 70}, {138, 170, 46}}, {{92, 204, 130}, {48, 166, 102}}, {{236, 224, 190}, {206, 188, 148}}};
        const Rgb* c = OF[std::clamp((s.clut >> 6) - (0x54BE >> 6), 0, 7)];
        cloth = c[0]; band = c[1];
    }
    const Rgb* two[2] = {&cloth, &band};
    for (int i = 0; i < 2; i++) { v.team[i][0] = two[i]->r; v.team[i][1] = two[i]->g; v.team[i][2] = two[i]->b; }
    if (!eye_of(s, v.eye)) return;
    std::vector<HdVertex> tris, under;
    if (barrel) {
        HdShown alone;
        draw_arm(*barrel, line_w, HdPacket::WHOLE, alone);
        hd_solid_all(alone, tris);
        if (!alone.seen.empty()) { out.rides = (int)out.seen.size(); out.seen.push_back(alone.seen[0]); }
        if (base) hd_arm_under(s.arm, v, tris, under);
        if (!under.empty()) draw_arm(*base, line_w, HdPacket::WHOLE, out, &under); // it lies under the body, and the camera is above
        stuck = &tris;
    }
    hd_arm_draw(s.arm, v, out, stuck);
}
} // namespace

void hd_arm_colours(int which, u16 palette, float (&cloth)[3], float (&band)[3]) {
    Rgb of_cloth, of_band;
    colours_of_palette(which, palette, of_cloth, of_band);
    cloth[0] = of_cloth.r; cloth[1] = of_cloth.g; cloth[2] = of_cloth.b;
    band[0] = of_band.r; band[1] = of_band.g; band[2] = of_band.b;
}

std::vector<HdLimb> hd_model_limbs(int turret) {
    const Seen& s = s_sent[(size_t)turret];
    std::vector<HdLimb> o;
    double here[3], eye[3];
    if (!eye_of(s, eye)) return o;
    for (const Limb& l : s_limbs) {
        Seen moved = s;
        for (int k = 0; k < 3; k++) moved.at[k] = s.at[k] - l.at[k];
        if (std::fabs(moved.at[2]) > 700 || !eye_of(moved, here)) continue; // the limb's place in the turret's body
        const double up = hd_arm_up(s.arm, here), away = here[0] * here[0] + here[1] * here[1] + here[2] * here[2] - up * up;
        o.push_back({l.lo, l.hi, up, l.trunk && up > 0 && up < 300 && away < 150 * 150});
    }
    return o;
}
bool hd_model_joined(int which) { return which > 0 && hd_model_arm(which) == HdArm::STUCK && hd_model_arm(which - 1) == HdArm::LAST; }

// ---------------------------------------------------------------- what is before what of a buddy and the things it has
static void place_of(Seen& s) {
    HdBuddy& b = s.buddy;
    for (int r = 0; r < 3; r++) { b.at[r] = s.at[r]; for (int c = 0; c < 3; c++) b.m[r][c] = s.m[r][c]; }
    b.ox = s.ox; b.oy = s.oy; b.h = s.h; b.wide = s.wide;
}
namespace {
using Cut = std::vector<std::array<float, 3>>; // the piece where a * x + b * y + c >= 0 on the screen, for each
std::vector<Cut> s_cuts;
std::vector<HdTurn> s_plan; // the parts of buddies in this list, as they are drawn
// One thing to draw. of: what it covers the round parts with where it is seen, before them (> 0) or behind (< 0), by their numbers
const int ROUNDS = 5, MOST = 10;
const int MOST_CUTS = 3; // a thing is cut into pieces no more than so often
struct Spot { float x, y, by[ROUNDS]; };
struct Item { HdTurn t; int round = -1; std::vector<Spot> all; float whole = 0; Cut cut; int cuts = 0; };

// The order that hides the least of what is before and shows the least of what is behind, as near to the game's as it can be;
// what: the items in it, wrong: how much each of them is still on the wrong side
float best_order(const std::vector<Item>& items, const float (&rounds)[ROUNDS][ROUNDS], std::vector<int>& what, std::vector<float>& wrong) {
    const int n = (int)items.size();
    float w[MOST][MOST] = {}, plain[MOST][MOST] = {}; // [a][b]: the price of a drawn before b
    for (int a = 0; a < n; a++) for (int b = 0; b < n; b++) {
        const int ra = items[(size_t)a].round, rb = items[(size_t)b].round;
        if (a == b) continue;
        if (ra >= 0 && rb >= 0) plain[a][b] = rounds[ra][rb];
        else if (rb >= 0) for (const Spot& s : items[(size_t)a].all) plain[a][b] += std::max(s.by[rb], 0.f);
        else if (ra >= 0) for (const Spot& s : items[(size_t)b].all) plain[a][b] += std::max(-s.by[ra], 0.f);
        w[a][b] = plain[a][b] + (a > b ? 20 : 0); // they come in the game's order
    }
    std::vector<float> least((size_t)1 << n, 1e30f);
    std::vector<s8> last((size_t)1 << n, -1);
    least[0] = 0;
    for (u32 have = 0; have < 1u << n; have++) for (int b = 0; b < n; b++) if (!(have >> b & 1)) {
        float c = least[have];
        for (int a = 0; a < n; a++) if (have >> a & 1) c += w[a][b];
        if (float& o = least[have | 1u << b]; c < o) { o = c; last[have | 1u << b] = (s8)b; }
    }
    what.assign((size_t)n, 0);
    wrong.assign((size_t)n, 0);
    float all = 0;
    for (u32 have = (1u << n) - 1, k = (u32)n; k-- > 0;) {
        const int b = last[have];
        what[k] = b;
        have &= ~(1u << b);
        for (int a = 0; a < n; a++) if (have >> a & 1) { wrong[(size_t)a] += plain[a][b]; wrong[(size_t)b] += plain[a][b]; all += plain[a][b]; }
    }
    return all;
}
// A thing that is partly on the wrong side wherever it comes is cut in two there, along a straight line on the screen: neither
// piece's outline lies over the other then. false: no line is of use
bool halve(const Item& it, const std::vector<Item>& items, const std::vector<int>& what, Item (&o)[2]) {
    bool after[ROUNDS] = {}, has[ROUNDS] = {};
    bool past = false;
    for (int i : what) { if (&items[(size_t)i] == &it) past = true; else if (const int r = items[(size_t)i].round; r >= 0) { has[r] = true; after[r] = !past; } }
    struct Bad { float x, y, by; };
    std::vector<Bad> bad; // where it is on the wrong side, and where on the right one (< 0); it does not matter elsewhere
    float most = 0, least = 1e30f, line[3] = {};
    for (const Spot& s : it.all) {
        float by = 0;
        for (int r = 0; r < ROUNDS; r++) if (has[r]) by += after[r] ? -s.by[r] : s.by[r];
        if (by != 0) bad.push_back({s.x, s.y, by});
        most += std::max(by, 0.f);
    }
    std::vector<std::pair<float, float>> along(bad.size());
    for (int k = 0; k < 24; k++) {
        const float a = std::cos((float)k * .26179939f), b = std::sin((float)k * .26179939f);
        for (size_t i = 0; i < along.size(); i++) along[i] = {bad[i].x * a + bad[i].y * b, bad[i].by};
        std::sort(along.begin(), along.end());
        float c = most; // of what stays; from the far end on they go
        for (size_t i = along.size(); i-- > 0;) {
            c -= along[i].second;
            if (c >= least - 1e-4f * it.whole) continue;
            least = c;
            line[0] = a; line[1] = b; line[2] = i ? -(along[i].first + along[i - 1].first) / 2 : 1 - along[i].first;
        }
    }
    if (least > .7f * most) return false;
    for (int h = 0; h < 2; h++) {
        o[h] = {it.t, -1, {}, it.whole, it.cut, it.cuts + 1};
        const float way = h ? -1.f : 1.f;
        o[h].cut.push_back({way * line[0], way * line[1], way * line[2]});
    }
    for (const Spot& s : it.all) o[s.x * line[0] + s.y * line[1] + line[2] < 0].all.push_back(s);
    return true;
}
Item thing_of(const HdTurn& t, const std::vector<HdRound>& parts) {
    const Seen& s = s_sent[(size_t)t.which];
    Item o{t};
    if (hd_arm_textured(s.arm)) o.cuts = MOST_CUTS;
    double eye[3];
    if (parts.empty() || s.at[2] < 16 || !eye_of(s, eye)) return o;
    for (const HdArmDot& d : hd_arm_dots(s.arm)) {
        if (t.turn != HdPacket::WHOLE && (d.at[1] * eye[1] + d.at[2] * eye[2] < 0) != (t.turn == HdPacket::FAR_SIDE)) continue; // the other half's
        const float to[3] = {(float)eye[0] - d.at[0], (float)eye[1] - d.at[1], (float)eye[2] - d.at[2]};
        const float seen = d.area * (to[0] * d.n[0] + to[1] * d.n[1] + to[2] * d.n[2]) / std::sqrt(to[0] * to[0] + to[1] * to[1] + to[2] * to[2]);
        if (seen <= 0) continue;
        float at[3];
        for (int i = 0; i < 3; i++) at[i] = (float)(s.m[i][0] * d.at[0] + s.m[i][1] * d.at[1] + s.m[i][2] * d.at[2] + s.at[i]);
        if (at[2] < 16) continue;
        o.whole += seen;
        Spot p{s.ox + at[0] * s.h * s.wide / at[2], s.oy + at[1] * s.h / at[2], {}};
        float by;
        for (size_t i = 0; i < parts.size(); i++) if (parts[i].before(at, by)) p.by[i] = seen * std::clamp(by / 8, -1.f, 1.f);
        o.all.push_back(p);
    }
    return o;
}
} // namespace

void hd_model_order(std::vector<HdTurn>& turns) {
    s_cuts.clear();
    s_plan.clear();
    std::map<int, std::vector<HdTurn>> groups;
    for (const HdTurn& t : turns) if (const int g = s_sent[(size_t)t.which].group) groups[g].push_back(t);
    turns.erase(std::remove_if(turns.begin(), turns.end(), [](const HdTurn& t) { return s_sent[(size_t)t.which].group != 0; }), turns.end());
    for (auto& g : groups) {
        std::vector<HdTurn>& own = g.second;
        std::stable_sort(own.begin(), own.end(), [](const HdTurn& a, const HdTurn& b) { return a.at < b.at; });
        std::vector<HdRound> parts;
        std::vector<Item> items;
        std::vector<int> round(own.size(), -1);
        HdRound r;
        for (size_t i = 0; i < own.size(); i++) if (Seen& s = s_sent[(size_t)own[i].which]; s.arm < 0 && parts.size() < (size_t)ROUNDS) {
            place_of(s);
            if (hd_buddy_round(s.buddy, r)) { round[i] = (int)parts.size(); parts.push_back(r); }
        }
        float between[ROUNDS][ROUNDS] = {};
        for (size_t a = 0; a < parts.size(); a++) if (!parts[a].body) for (size_t b = 0; b < parts.size(); b++) if (parts[b].body || b > a)
            parts[a].each([&](const float (&at)[3], float much) { float by; if (parts[b].before(at, by)) (by > 0 ? between[a][b] : between[b][a]) += much * std::min(std::fabs(by) / 8, 1.f); });
        for (size_t i = 0; i < own.size() && items.size() < (size_t)MOST; i++) if (round[i] >= 0) { Item o{own[i]}; o.round = round[i]; items.push_back(o); } else if (s_sent[(size_t)own[i].which].arm >= 0) items.push_back(thing_of(own[i], parts));
        std::vector<int> what, next;
        std::vector<float> wrong, then;
        float all = best_order(items, between, what, wrong);
        while (items.size() < (size_t)MOST) {
            int worst = -1;
            for (size_t i = 0; i < items.size(); i++) if (items[i].round < 0 && items[i].cuts < MOST_CUTS && wrong[i] > .01f * items[i].whole && (worst < 0 || wrong[i] > wrong[(size_t)worst])) worst = (int)i;
            if (worst < 0) break;
            Item half[2];
            std::vector<Item> more = items;
            if (halve(items[(size_t)worst], items, what, half)) {
                more[(size_t)worst] = half[0];
                more.insert(more.begin() + worst + 1, half[1]);
                const float now = best_order(more, between, next, then);
                if (now < all - .3f * wrong[(size_t)worst]) { items.swap(more); what.swap(next); wrong.swap(then); all = now; continue; }
            }
            items[(size_t)worst].cuts = MOST_CUTS;
        }
        // where they go in the list: the body stays, the others move as little as that order asks for
        std::vector<HdTurn> o;
        size_t body = 0;
        for (int i : what) {
            Item& it = items[(size_t)i];
            if (it.round >= 0 && parts[(size_t)it.round].body) body = o.size();
            if (!it.cut.empty()) { it.t.cut = (int)s_cuts.size(); s_cuts.push_back(it.cut); }
            o.push_back(it.t);
        }
        for (size_t i = body; i-- > 0;) o[i].at = std::min(o[i].at, o[i + 1].at);
        for (size_t i = body + 1; i < o.size(); i++) o[i].at = std::max(o[i].at, o[i - 1].at);
        for (const HdTurn& t : own) if (std::none_of(o.begin(), o.end(), [&](const HdTurn& q) { return q.which == t.which && q.turn == t.turn; })) o.push_back(t);
        turns.insert(turns.end(), o.begin(), o.end());
        s_plan.insert(s_plan.end(), o.begin(), o.end());
    }
}

// a weapon or a thing, the faces turned away left out
const HdShown& hd_model_draw(int which, float line_w, int view, HdPacket::Turn turn, int cut) {
    static HdShown out;
    if (cut >= 0) { // a piece of it: worked out here, and cut on the screen, where w is on a line with the corners' x * w and y * w
        hd_model_draw(which, line_w, view, turn);
        std::vector<HdVertex> all, left;
        hd_solid_all(out, all);
        for (const auto& c : s_cuts[(size_t)cut]) {
            left.clear();
            for (size_t i = 0; i + 2 < all.size(); i += 3) {
                HdVertex p[4];
                int n = 0;
                for (int k = 0; k < 3; k++) {
                    const HdVertex &a = all[i + (size_t)k], &b = all[i + (size_t)(k + 1) % 3];
                    const float da = a.x * c[0] + a.y * c[1] + c[2], db = b.x * c[0] + b.y * c[1] + c[2];
                    if (da >= 0) p[n++] = a;
                    if ((da >= 0) == (db >= 0)) continue;
                    const bool turned = da < 0; // the same corner from both sides of the line
                    const HdVertex &q = turned ? b : a, &r = turned ? a : b;
                    const float dq = turned ? db : da, dr = turned ? da : db, t = dq / (dq - dr), u = t * q.w / ((1 - t) * r.w + t * q.w); // on the screen; in space
                    HdVertex o = q;
                    o.x = q.x + (r.x - q.x) * t; o.y = q.y + (r.y - q.y) * t; o.w = q.w + (r.w - q.w) * u;
                    for (u8 HdVertex::* h : {&HdVertex::r, &HdVertex::g, &HdVertex::b}) o.*h = (u8)((float)(q.*h) + ((float)(r.*h) - (float)(q.*h)) * u + .5f);
                    p[n++] = o;
                }
                for (int k = 2; k < n; k++) { left.push_back(p[0]); left.push_back(p[k - 1]); left.push_back(p[k]); }
            }
            all.swap(left);
        }
        out.runs.clear(); out.order.clear(); out.v.clear();
        if (!all.empty()) { out.begin(nullptr, 0); out.v.swap(all); out.end(); }
        out.rides = out.empty() || out.seen.empty() ? -1 : 0;
        return out;
    }
    out.clear();
    if (which < 0 || which >= (int)s_sent.size()) return out;
    s_sent[(size_t)which].drawn = view;
    const Seen& s = s_sent[(size_t)which];
    if (s.arm >= 0) {
        const bool turret = which + 1 < (int)s_sent.size() && hd_model_joined(which + 1);
        if (turret) s_sent[(size_t)which + 1].drawn = view;
        const bool hood = turn == HdPacket::NEAR_SIDE && hd_model_arm(which) == HdArm::LAST;
        HdShown* kept = turret && !hood ? &s_turrets[which] : nullptr; // the shades around it draw it again
        if (kept && !kept->empty()) return *kept;
        draw_arm(s, line_w, hood ? HdPacket::WHOLE : turn, out, nullptr, turret ? &s_sent[(size_t)which + 1] : nullptr, turret && which > 0 && hd_model_arm(which - 1) == HdArm::AMID ? &s_sent[(size_t)which - 1] : nullptr);
        if (hood) { // cut: worked out here
            HdArmView v{s.m, s.at, s.ox, s.oy, s.h, s.wide, {}, {}, 0, false, HdPacket::WHOLE, {}};
            std::vector<HdVertex> all;
            hd_solid_all(out, all);
            out.runs.clear(); out.order.clear(); out.v.clear();
            if (eye_of(s, v.eye) && hd_arm_hood(s.arm, v, all)) { out.begin(nullptr, 0); out.v.swap(all); out.end(); }
            out.rides = out.empty() ? -1 : (int)out.seen.size() - 1; // its body came last
        }
        if (s.group && s.unit) out.who = s.unit ^ (u32)(s.arm + 1) << 2;
        if (kept) *kept = out;
        return out;
    }
    return out;
}

// the model as it is seen now, for hd_buddy_draw(); null: nothing to draw
const HdBuddy* hd_model_shown(int which, float line_w, int view) {
    if (which < 0 || which >= (int)s_sent.size()) return nullptr;
    Seen& s = s_sent[(size_t)which];
    s.drawn = view;
    HdBuddy& b = s.buddy;
    if (b.part == HdBuddy::HIDDEN) return nullptr;
    place_of(s);
    b.line = line_w;
    b.light[0] = s_light.x; b.light[1] = s_light.y; b.light[2] = s_light.z;
    b.white = b.part == HdBuddy::BODY && all_white(s.clut);
    // the light says which: white for a hit, red to attack, green to defend, yellow to build (800BCB74); 0x80 of it is a colour in full
    if (b.white) for (int i = 0; i < 3; i++) b.flash[i] = (u8)std::min((s.col >> 8 * i & 255) * 255 / 128, 255u);
    b.colour = s.col == 0xB2B2B2 ? 0xFFFFFF : s.col == 0x191919 ? 0x2A2626 : s.col;
    return &b;
}

// ---------------------------------------------------------------- pictures: flat faces painted with exact shapes
// A face keeps the game's corners; instead of the texels between its corners of the picture it shows the port's shapes
// that lie there. Units: the texels of the game's picture.
namespace {
struct Dot { V3 p; Rgb c; };
struct Picture { std::vector<std::vector<Dot>> all; std::map<std::array<int, 6>, HdPiece> pieces; }; // convex figures (x, y), a colour at each point
std::map<std::array<int, 8>, int> s_which; // kind, light and colours -> number
std::deque<Picture> s_pictures; // the renderer keeps the address of a piece in one until its batch is drawn (HdJob)

// plain colours and black lines, as in the mock-up; borders as on the ground for what lies on it
struct Canvas {
    Picture& to;
    float lx, ly; // towards the light
    using Pts = std::vector<std::array<float, 2>>;
    template <class F> void fill(const Pts& q, F c) { std::vector<Dot> p; for (auto& k : q) p.push_back({{k[0], k[1], 0}, c(k[0], k[1])}); to.all.push_back(p); }
    void fig(const Pts& q, Rgb c) { fill(q, [c](float, float) { return c; }); }
    static Pts box(float x, float y, float w, float h) { return {{x, y}, {x + w, y}, {x + w, y + h}, {x, y + h}}; }
    void rect(float x, float y, float w, float h, Rgb c) { fig(box(x, y, w, h), c); }
    static Pts round(float x, float y, float w, float h, float r) {
        Pts q;
        r = std::max(r, 0.001f);
        for (int k = 0; k < 4; k++) for (int i = 0; i <= 7; i++) {
            const float a = 1.5707963f * ((float)k + i / 7.f);
            q.push_back({(k == 0 || k == 3 ? x + w - r : x + r) + r * std::cos(a), (k < 2 ? y + h - r : y + r) + r * std::sin(a)});
        }
        return q;
    }
    void soft(float x, float y, float w, float h, float r, Rgb c) { fig(round(x, y, w, h, r), c); }
    void disc(float x, float y, float r, Rgb c) { soft(x - r, y - r, 2 * r, 2 * r, r, c); }
    void frame(float x, float y, float w, float h, float l, Rgb c) { // a line on its sides, half in and half out
        rect(x - l / 2, y - l / 2, w + l, l, c); rect(x - l / 2, y + h - l / 2, w + l, l, c); rect(x - l / 2, y - l / 2, l, h + l, c); rect(x + w - l / 2, y - l / 2, l, h + l, c);
    }
    // The ground's border (icing() in hd_ground.cpp, 64 to a square): a line in the colour's own deep shade, a thread of light
    // where the side faces the light, a soft change to the plain colour. `k`: its width, 1 as on the ground.
    static Rgb line_of(Rgb c) { return by(c, 0.42f); }
    static Rgb light_of(Rgb c) { return mix(by(c, 1.15f), K_WHITE, 0.5f); }
    template <class F> void band(float x, float y, float w, float h, float r, float d0, float d1, F c) { // within a round box's side, from d0 to d1; c(which end, how much it faces the light)
        const Pts a = round(x + d0, y + d0, w - 2 * d0, h - 2 * d0, r - d0), b = round(x + d1, y + d1, w - 2 * d1, h - 2 * d1, r - d1);
        const int n = (int)a.size();
        auto face = [&](int i) { const float t = 1.5707963f * ((float)(i / 8) + (i % 8) / 7.f); return std::cos(t) * lx + std::sin(t) * ly; };
        for (int i = 0; i < n; i++) {
            const int j = (i + 1) % n;
            const float f = face(i), e = face(j);
            to.all.push_back({{{a[i][0], a[i][1], 0}, c(0, f)}, {{a[j][0], a[j][1], 0}, c(0, e)}, {{b[j][0], b[j][1], 0}, c(1, e)}, {{b[i][0], b[i][1], 0}, c(1, f)}});
        }
    }
    void iced(float x, float y, float w, float h, float r, Rgb c, float k) {
        const float at[5] = {3.7f * k, 4.9f * k, 7.3f * k, 9.4f * k, 23.8f * k};
        soft(x, y, w, h, r, line_of(c));
        const float d = at[4];
        soft(x + d, y + d, w - 2 * d, h - 2 * d, std::max(r - d, 0.5f), c);
        auto stop = [=](int i, float f) {
            const float g = std::clamp(f, 0.f, 1.f);
            return i == 0 ? line_of(c) : i < 3 ? mix(by(c, 0.9f), light_of(c), g) : i == 3 ? mix(by(c, 0.93f), mix(c, light_of(c), 0.3f), g) : c;
        };
        for (int i = 0; i < 4; i++) band(x, y, w, h, r, at[i], at[i + 1], [=](int end, float f) { return stop(i + end, f); });
    }
    void arrow(float x, float y, float turn, Rgb border) { // up before it is turned, its corners a little round
        const float P[7][2] = {{0, -78}, {72, -4}, {31, -4}, {31, 70}, {-31, 70}, {-31, -4}, {-72, -4}}, co = std::cos(turn), si = std::sin(turn);
        auto at = [&](float px, float py) { return std::array<float, 2>{x + (px * co - py * si) / 8, y + (px * si + py * co) / 8}; };
        auto grown = [&](float l, Rgb c) {
            for (int i = 0; i < 7; i++) {
                const auto a = at(P[i][0], P[i][1]), b = at(P[(i + 1) % 7][0], P[(i + 1) % 7][1]);
                const float n = std::hypot(b[0] - a[0], b[1] - a[1]), nx = (b[1] - a[1]) / n * l, ny = -(b[0] - a[0]) / n * l;
                fig({{a[0] + nx, a[1] + ny}, {b[0] + nx, b[1] + ny}, {b[0] - nx, b[1] - ny}, {a[0] - nx, a[1] - ny}}, c);
                disc(a[0], a[1], l, c);
            }
            fig({at(P[0][0], P[0][1]), at(P[1][0], P[1][1]), at(P[6][0], P[6][1])}, c);
            fig({at(P[2][0], P[2][1] - 1), at(P[3][0], P[3][1]), at(P[4][0], P[4][1]), at(P[5][0], P[5][1] - 1)}, c);
        };
        grown(2.7f, line_of(border)); grown(1.2f, {240, 238, 230});
    }
};

void paint_crate(Canvas g, Rgb frame, Rgb dark, Rgb panel) {
    g.rect(0, 0, 64, 64, frame);
    g.rect(13.5f, 13.5f, 37, 37, dark);
    g.rect(17, 17, 33.5f, 33.5f, panel);
    g.frame(13.5f, 13.5f, 37, 37, 1.75f, K_INK);
    g.frame(0, 0, 64, 64, 1.5f, K_INK);
}
void paint_pad(Canvas g, Rgb border, Rgb square, float lamp, float round) { // a quarter: its middle is at 64, 64
    const Rgb deep = mix(by(square, 0.16f), K_INK, 0.3f), line = Canvas::line_of(square);
    g.iced(0.5f, 0.5f, 127, 127, round, border, 1);
    g.soft(30.5f, 30.5f, 67, 67, 9, line);
    g.iced(31, 31, 33, 33, 8, square, 0.5f);
    // the hole: the lip on the side away from the light is lit
    g.band(40, 40, 15, 15, 4.5f, 0, 1.6f, [&](int, float f) { return mix(square, Canvas::light_of(square), 0.8f * std::clamp(-f, 0.f, 1.f)); });
    g.soft(41.2f, 41.2f, 12.6f, 12.6f, 3.5f, line);
    g.soft(42.6f, 42.6f, 9.8f, 9.8f, 2.4f, deep);
    if (lamp > 0) { const float r = std::min(lamp, 4.f); g.disc(47.5f, 47.5f, r, {24, 96, 6}); g.disc(47.5f, 47.5f, r * 0.72f, {122, 214, 100}); }
    g.arrow(48, 17, 3.1415927f, border); g.arrow(17, 48, 1.5707963f, border); g.arrow(19, 19, 2.3561945f, border);
}
// A ninth of a pad of 3 x 3 crates: `part` as hd_pad_part() tells it, the others are these turned over
void paint_wide_pad(Canvas g, int part, Rgb border, Rgb square, float lamp, float round) {
    const Rgb deep = mix(by(square, 0.16f), K_INK, 0.3f), line = Canvas::line_of(square);
    const float side = 98 / 3.f;
    g.iced(0.5f, 0.5f, 191, 191, round, border, 1);
    g.soft(46.5f, 46.5f, 99, 99, 9, line);
    for (int j = 0; j < 3; j++) for (int i = 0; i < 3; i++) {
        const float x = 47 + side * (float)i, y = 47 + side * (float)j, m = side / 2;
        g.iced(x, y, side, side, 8, square, 0.5f);
        g.band(x + m - 7.5f, y + m - 7.5f, 15, 15, 4.5f, 0, 1.6f, [&](int, float f) { return mix(square, Canvas::light_of(square), 0.8f * std::clamp(-f, 0.f, 1.f)); });
        g.soft(x + m - 6.3f, y + m - 6.3f, 12.6f, 12.6f, 3.5f, line);
        g.soft(x + m - 4.9f, y + m - 4.9f, 9.8f, 9.8f, 2.4f, deep);
        if (lamp > 0) { const float r = std::min(lamp, 4.f); g.disc(x + m, y + m, r, {24, 96, 6}); g.disc(x + m, y + m, r * 0.72f, {122, 214, 100}); }
    }
    for (int i = 0; i < 3; i++) { const float x = 47 + side * ((float)i + 0.5f); g.arrow(x, 27, 3.1415927f, border); g.arrow(27, x, 1.5707963f, border); }
    g.arrow(28, 28, 2.3561945f, border);
    const float dx = part ? 64.f : 0.f, dy = part == 2 ? 64.f : 0.f;
    for (auto& figure : g.to.all) for (Dot& d : figure) { d.p.x -= dx; d.p.y -= dy; }
}
void paint_bomb_pad(Canvas g) { // each of its squares the same: a grey ball with its knob on yellow and black stripes
    const Rgb black = {40, 40, 44}, yellow = {238, 196, 34}, grey = {150, 152, 158};
    g.iced(0.5f, 0.5f, 63, 63, 5, black, 0.5f);
    for (float a = -58; a < 64; a += 30) { // the stripes, x - y from a to a + 14, within the border
        Canvas::Pts q = {{a, 0}, {a + 14, 0}, {a + 78, 64}, {a + 64, 64}};
        for (size_t side = 0; side < 4; side++) {
            Canvas::Pts o;
            auto in = [&](size_t i) { const float v = q[i][side & 1]; return side < 2 ? v - 4.5f : 59.5f - v; };
            for (size_t i = 0; i < q.size(); i++) {
                const size_t j = (i + 1) % q.size();
                const float u = in(i), w = in(j), k = u / (u - w);
                if (u >= 0) o.push_back(q[i]);
                if ((u > 0 && w < 0) || (u < 0 && w > 0)) o.push_back({q[i][0] + (q[j][0] - q[i][0]) * k, q[i][1] + (q[j][1] - q[i][1]) * k});
            }
            q.swap(o);
        }
        if (q.size() >= 3) g.fig(q, yellow);
    }
    auto ball = [&](float x, float y, float r) { // brightest towards the light
        const float n = std::max(0.01f, std::hypot(g.lx, g.ly)), line = std::max(1.2f, r * 0.07f);
        const float R[5] = {r, r - line, r * 0.58f, r * 0.26f, 0}, OFF[5] = {0, 0, r * 0.19f, r * 0.33f, r * 0.38f}; // rings around a point that moves to the light
        const Rgb ink = Canvas::line_of(grey), hue[5] = {ink, by(grey, 0.62f), grey, mix(grey, {236, 238, 242}, 0.55f), {236, 238, 242}};
        for (int k = 0; k < 4; k++) for (int i = 0; i < 40; i++) {
            auto at = [&](int ring, int step) { const float a = 6.2831853f * (float)(step % 40) / 40; return Dot{{x + g.lx / n * OFF[ring] + R[ring] * std::cos(a), y + g.ly / n * OFF[ring] + R[ring] * std::sin(a), 0}, k ? hue[ring] : ink}; };
            std::vector<Dot> f = {at(k, i), at(k, i + 1), at(k + 1, i + 1)};
            if (k < 3) f.push_back(at(k + 1, i));
            g.to.all.push_back(f);
        }
    };
    ball(30, 31, 21.5f);
    ball(46.5f, 14.5f, 7);
}
void paint_base(Canvas g, Rgb cloth, Rgb band) {
    const Rgb steel = {150, 170, 222}, post = {112, 131, 188}, edge = {40, 50, 88}, white = {232, 235, 238};
    auto rivet = [&](float x, float y) { g.disc(x, y, 1.75f, edge); g.disc(x, y, 1.15f, {206, 211, 222}); g.disc(x - 0.3f, y - 0.35f, 0.5f, {255, 255, 255}); };
    g.rect(0, 0, 64, 64, steel);
    // the upper room: a wall with its window
    g.rect(0, 3, 32, 19, cloth); g.rect(0, 2.6f, 32, 1, K_INK);
    g.soft(2.6f, 4.8f, 26.8f, 12, 1.6f, K_INK); g.soft(3.6f, 5.8f, 24.8f, 10, 0.9f, {30, 34, 46});
    g.fig({{6, 15.8f}, {12, 5.8f}, {15, 5.8f}, {9, 15.8f}}, {62, 70, 92}); g.fig({{20, 15.8f}, {26, 5.8f}, {27.6f, 5.8f}, {21.6f, 15.8f}}, {62, 70, 92});
    g.rect(14.5f, 5, 3, 11.6f, K_INK); g.rect(15.2f, 5.6f, 1.6f, 10.4f, white);
    g.rect(2.5f, 18.2f, 27, 1.1f, mix(cloth, {255, 255, 255}, 0.45f));
    g.rect(0, 20.4f, 32, 2, band); g.rect(0, 22.2f, 32, 0.9f, K_INK);
    g.rect(0, 23.1f, 32, 8.9f, steel);
    // the slope with the ladder
    g.rect(32, 0, 32, 32, white);
    g.fig({{45.2f, 1.6f}, {50.8f, 1.6f}, {60.6f, 32}, {35.4f, 32}}, K_INK);
    g.fig({{46.2f, 3}, {49.8f, 3}, {59, 32}, {37, 32}}, {34, 37, 48});
    for (float y : {8.4f, 15.4f, 22.4f, 29.4f}) { const float w = 3.6f + y * 0.33f; g.rect(48 - w, y - 0.7f, 2 * w, 3.2f, K_INK); g.rect(48 - w, y, 2 * w, 1.8f, white); }
    g.fig({{47, 3}, {49, 3}, {49.4f, 32}, {46.6f, 32}}, K_INK); g.fig({{47.5f, 3}, {48.5f, 3}, {48.8f, 32}, {47.2f, 32}}, {190, 196, 208});
    // the lower wall
    g.rect(0, 32, 64, 32, steel);
    g.rect(0, 32, 7.4f, 32, post); g.rect(56.6f, 32, 7.4f, 32, post);
    g.rect(7.4f, 39.8f, 49.2f, 24.2f, cloth);
    g.rect(7.4f, 49.2f, 49.2f, 0.9f, K_INK);
    g.rect(7, 39.2f, 50, 1, K_INK); g.rect(7, 32, 0.9f, 32, K_INK); g.rect(56.1f, 32, 0.9f, 32, K_INK);
    for (float x : {15.6f, 48.4f}) { g.disc(x, 50.4f, 5, mix(cloth, {255, 255, 255}, 0.5f)); g.disc(x, 49.5f, 4.9f, K_INK); }
    g.soft(24, 42, 16, 30, 7.9f, K_INK); g.soft(25, 43, 14, 28, 6.9f, white);
    g.disc(32, 49.6f, 3.7f, K_INK); g.fig({{31, 50}, {33, 50}, {35.2f, 60.6f}, {28.8f, 60.6f}}, K_INK);
    for (float x : {14.f, 23.f, 32.f, 41.f, 50.f}) rivet(x, 35.8f);
    for (float y : {38.f, 49.f, 60.f}) { rivet(3.5f, y); rivet(60.5f, y); }
    g.rect(0, 32, 64, 0.6f, K_INK);
    // the roof shows the picture's first texel only: plain, with a line around it
    g.rect(0, 0, 1.02f, 1.02f, K_INK); g.rect(0.014f, 0.014f, 0.99f, 0.99f, steel);
}

// Most vehicles share four pictures of 64 x 64: what they roll on, the hull, the guns, lights and grilles; some have one more. Painted like the
// crates: plain colours, black lines, the shapes where the game has them.
enum Sheet { NO_SHEET, ROLL, HULL, GUN, LAMPS, FLIER, STEALTH, MECH, DOZER, GOLF, LEAF, SIGN, PALM, FIR, BLOSSOM, BLOSSOM_LONG, WILLOW, SKULL, HOUSE_1, HOUSE_2, HOUSE_3, HOUSE_8, CHURCH, POST_OFFICE, FARMHOUSE, SNOWMAN, TRUNK, FUNGUS, WINDMILL, TROUGH, DOGHOUSE, BUS_STOP, BENCH, PARK_BIN, BIN_OVER, TENT, SPADE, HANGAR, MECH_HALL, GINGER_HOUSE, POLE, SCIENTIST, BUS, BIPLANE, GOAL, OBELISK, SPHINX, ANKH, PAGODA, HUT, LANTERN, PLAQUE, TOTEM, MARBLE, STONE_BUDDY, PHOENIX, REACTOR, NUCLEAR, BEACON, BEACON_2, CAGE, ROBOT_EYES, ROBOT_LEFT, ROBOT_RIGHT, ROBOT_VENTS, CONSOLE, BASE, TOWER_TOP, TOWER_ROOF, TOWER_WALL, TOWER_DOOR, SAND_FORT, SNOW_FORT, GRASS_FORT, PAGODA_FORT, STATION,
             A_DOG, A_DOG_TEAM, A_DOG_TARGET, A_LION, A_PIG, A_PIG_TEAM, A_CAT, A_WOLF, A_RAM, A_SHEEP, A_SHEEP_TEAM, A_CAMEL, A_BULL, A_HORSE,
             A_LIZARD, A_SEAL, A_ELEPHANT, A_BEAR, A_MONKEY, A_PENGUIN, A_PENGUIN_TEAM, A_PUFFIN, A_HOOLEY, A_BARREL, A_GENERAL, A_GHOST, A_BADDIE,
             /* hd_gear.h */ G_BOMBER, G_MISSILE, G_SPRING_BOOT, G_SLIPPER_EYE, G_HEAVY_BOOT, LANTERN_OUT, BRIDGE, DUMMY, ONE_TEXEL,
             /* hd_park.h */ PARK_MEDAL, PARK_ROCKS = PARK_MEDAL + 7, PARK_COBBLES, PARK_DUNE, PARK_ICE, PARK_POST, PARK_PIG, PARK_PENGUIN, PARK_BEAR, PARK_SOLDIER, PARK_LEAF_DROP, PARK_PETALS, PARK_PIPES, PARK_BUBBLES, PARK_THATCH, PARK_TOPIARY, PARK_WHEEL,
             PARK_CLOTH, PARK_IGLOO, PARK_NEON, PARK_STAND, PARK_ROCKET = PARK_STAND + 4, PARK_LEAVES };
struct Paints { Rgb hull, panel; }; // panel: the second colour
const Rgb K_STEEL = {118, 124, 138}, K_STEEL_LIGHT = {178, 184, 198}, K_RUBBER = {54, 55, 62}, K_CREAM = {238, 236, 228};
void arrow_down(Canvas g, float x, float y) { // its tip at x, y
    auto shape = [&](float l, Rgb c) {
        g.fig({{x - 4 - l, y - 17 - l}, {x + 4 + l, y - 17 - l}, {x + 4 + l, y - 9}, {x - 4 - l, y - 9}}, c);
        g.fig({{x - 8.6f - l * 2.1f, y - 9.6f - l}, {x + 8.6f + l * 2.1f, y - 9.6f - l}, {x, y - 0.6f + l * 1.5f}}, c);
    };
    shape(1.1f, K_INK); shape(0, K_CREAM);
}
void hole(Canvas g, float x, float y, float r) { g.disc(x, y, r, K_INK); g.disc(x, y, r - 1.5f, {30, 31, 37}); }
void paint_roll(Canvas g, const Paints& p) {
    g.rect(0, 0, 64, 64, K_RUBBER);
    static const float FIRST[4] = {0, 6, 4, 2}; // the tread moves by showing the next row
    for (int row = 0; row < 4; row++) for (float x = FIRST[row] - 8; x < 64; x += 8) {
        const float a = std::max(0.f, x), b = std::min(64.f, x + 2), c = std::min(64.f, x + 3.1f);
        if (c > a) g.rect(a, row * 4.f, c - a, 4, {88, 90, 100});
        if (b > a) g.rect(a, row * 4.f, b - a, 4, K_INK);
    }
    g.rect(0, 16, 17, 22, {42, 43, 49}); hole(g, 8.2f, 25, 7.2f);
    // the wheels: quarters around 40, 40
    auto quarter = [&](float r, int from, Rgb c) { Canvas::Pts q = {{40, 40}}; for (int i = 0; i <= 10; i++) { const float a = 1.5707963f * ((float)from + i / 10.f); q.push_back({40 + r * std::cos(a), 40 + r * std::sin(a)}); } g.fig(q, c); };
    g.rect(17, 16, 23, 24, K_STEEL); quarter(7.2f, 2, K_INK); quarter(4.8f, 2, K_CREAM);
    g.rect(40, 16, 24, 24, K_STEEL_LIGHT); quarter(16.4f, 3, K_INK); quarter(14.4f, 3, K_RUBBER); quarter(9, 3, K_INK); quarter(7, 3, K_STEEL_LIGHT);
    g.rect(40, 40, 24, 24, K_CREAM); quarter(7.2f, 0, K_INK); quarter(4.8f, 0, K_CREAM);
    g.disc(34.6f, 45.2f, 3.9f, K_INK); g.disc(34.6f, 45.2f, 2.3f, K_CREAM);
    g.rect(0, 38, 17, 11, {250, 192, 24});
    g.rect(0, 49, 17, 15, p.hull);
}
void paint_hull(Canvas g, const Paints& p) { g.rect(0, 0, 64, 64, p.hull); arrow_down(g, 15.5f, 58); arrow_down(g, 47.5f, 58); }
void paint_gun(Canvas g, const Paints& p) {
    g.rect(0, 0, 64, 64, p.hull);
    g.rect(0, 0, 11, 37, K_STEEL); g.rect(6.5f, 0, 3, 37, K_STEEL_LIGHT);
    g.rect(11, 14, 11, 23, K_STEEL); hole(g, 16.2f, 19, 4.6f); hole(g, 16.2f, 31, 4.6f);
    g.rect(0, 37, 22, 27, K_STEEL); g.rect(3.5f, 37, 3, 27, K_STEEL_LIGHT); g.rect(14.5f, 37, 3, 27, K_STEEL_LIGHT);
    g.fig({{34, 0}, {59, 0}, {59, 5}, {58, 7}, {56, 8}, {37, 8}, {35, 7}, {34, 5}}, K_INK);
    g.fig({{36, 0}, {57, 0}, {57, 4.6f}, {56, 6}, {37, 6}, {36, 4.6f}}, p.panel);
    hole(g, 46, 24, 12.2f);
}
void paint_lamps(Canvas g, const Paints& p) {
    g.rect(0, 0, 64, 64, p.hull);
    arrow_down(g, 14.6f, 24.6f); hole(g, 49.2f, 14, 12.2f);
    g.fig({{0, 29}, {34, 29}, {37, 30}, {39, 32}, {40, 35}, {40, 61}, {45, 61}, {45, 64}, {0, 64}}, K_INK);
    g.fig({{0, 31}, {33.5f, 31}, {36, 32}, {37.4f, 34}, {38, 36}, {38, 64}, {0, 64}}, p.panel);
    for (const auto& c : {std::array<float, 2>{7, 45}, {19, 45}, {7, 57}, {19, 57}, {31, 57}}) g.disc(c[0], c[1], 4.9f, K_INK);
    for (float y : {31.f, 45.f}) { g.soft(46, y, 14, 10, 4.4f, K_INK); g.soft(47.9f, y + 1.9f, 10.2f, 6.2f, 2.8f, K_CREAM); }
    g.rect(58, 61, 2, 3, K_INK); g.rect(60, 61, 4, 3, p.panel);
    g.rect(37.9f, 61, 5.1f, 3, p.panel); // the other end of a handlebar
}
void paint_cockpit(Canvas g, const Paints& p) { // the biplane's: two faces with the same half of an opening each, together one
    g.rect(0, 0, 64, 64, p.panel);
    Canvas::Pts q = {{10, 39.8f}};
    for (int i = 0; i <= 12; i++) { const float a = 1.5707963f * ((float)i / 6 - 1); q.push_back({18.4f + 5.1f * std::cos(a), 45 + 5.2f * std::sin(a)}); }
    q.push_back({10, 50.2f});
    g.fig(q, K_INK);
}
void pills(Canvas g, float x, float y, float w, float h, int across, int down) { // white, side by side, w x h each with the line
    for (int j = 0; j < down; j++) for (int i = 0; i < across; i++) {
        const float a = x + (float)i * (w - 1), b = y + (float)j * (h - 1);
        g.soft(a, b, w, h, 2.4f, K_INK); g.soft(a + 1.2f, b + 1.2f, w - 2.4f, h - 2.4f, 1.4f, K_CREAM);
    }
}
void paint_flier(Canvas g, const Paints& p) {
    g.rect(0, 0, 64, 64, p.hull);
    auto dome = [&](float l, Rgb c) { Canvas::Pts q; for (int i = 0; i <= 12; i++) { const float a = 3.1415927f * (1 + i / 12.f); q.push_back({13 + (10 - l) * std::cos(a), 12 + (10 - l) * std::sin(a)}); } q.push_back({23 - l, 24 - l}); q.push_back({3 + l, 24 - l}); g.fig(q, c); };
    dome(0, K_INK); dome(1.9f, K_CREAM);
    hole(g, 34, 6, 4.6f); g.rect(29, 14, 11, 9, K_STEEL); g.rect(33, 14, 3, 9, K_STEEL_LIGHT);
    g.rect(41, 0, 23, 23, p.panel);
    auto quarter = [&](float r, Rgb c) { Canvas::Pts q = {{64, 23}}; for (int i = 0; i <= 12; i++) { const float a = 1.5707963f * (2 + i / 12.f); q.push_back({64 + r * std::cos(a), 23 + r * std::sin(a)}); } g.fig(q, c); };
    quarter(21, K_INK); quarter(19.4f, p.hull); quarter(11, K_INK);
    g.disc(53, 12, 4.4f, K_INK); g.disc(53, 12, 3, K_CREAM);
    hole(g, 15.2f, 44, 10.4f);
    for (float x : {9.f, 17.f}) { g.soft(x, 30.6f, 4.8f, 26.8f, 2, K_INK); g.soft(x + 1, 31.8f, 2.8f, 24.4f, 1.2f, K_CREAM); }
    pills(g, 36, 27, 7, 11, 3, 1); pills(g, 36, 57, 7, 11, 3, 1);
    g.soft(46, 40, 22, 15, 2.6f, K_INK); g.soft(47.6f, 41.6f, 20, 11.8f, 1.6f, p.panel);
}
void paint_stealth(Canvas g, const Paints& p) {
    g.rect(0, 0, 64, 64, p.hull); hole(g, 12, 12, 9.4f);
    g.fig({{24.6f, 2.8f}, {44.4f, 2.8f}, {39.6f, 17.2f}, {29.6f, 17.2f}}, K_INK);
    g.fig({{27.2f, 4.8f}, {41.8f, 4.8f}, {38, 15.4f}, {31.2f, 15.4f}}, p.panel);
    g.rect(3.4f, 36, 14, 12, K_INK); g.fig({{15.4f, 28.6f}, {17.4f, 28.6f}, {31, 42}, {17.4f, 55.4f}, {15.4f, 55.4f}}, K_INK);
    g.rect(5, 37.6f, 13, 8.8f, K_CREAM); g.fig({{17.2f, 32}, {28, 42}, {17.2f, 52}}, K_CREAM);
    g.rect(48.4f, 0, 2.8f, 64, K_INK); g.rect(51.2f, 0, 12.8f, 64, p.panel);
}
void paint_mech(Canvas g, const Paints& p) {
    g.rect(0, 0, 64, 64, p.hull); hole(g, 19, 13, 9.4f);
    auto dome = [&](float l, Rgb c) { Canvas::Pts q; for (int i = 0; i <= 14; i++) { const float a = 3.1415927f * (1 + i / 14.f); q.push_back({17.5f + (15.5f - l) * std::cos(a), 42.6f + (15.5f - l) * std::sin(a)}); } q.push_back({33 - l, 45 - l}); q.push_back({2 + l, 45 - l}); g.fig(q, c); };
    dome(0, K_INK); dome(2.2f, p.panel);
    g.rect(49, 0, 2.2f, 45, K_INK); g.rect(51.2f, 0, 12.8f, 45, p.panel);
    g.fig({{39, 22}, {58.4f, 12.8f}, {58.4f, 31.4f}}, K_INK); g.fig({{43.2f, 22}, {56, 16}, {56, 28}}, p.panel);
    g.rect(7, 51, 49, 13, K_INK); g.rect(9, 52.6f, 2.6f, 12, p.hull); g.rect(53, 52.6f, 2, 12, p.hull);
    g.disc(26.6f, 58.4f, 3.6f, p.panel); g.disc(41, 58.4f, 3.6f, p.panel);
}
void paint_dozer(Canvas g, const Paints& p) {
    g.rect(0, 0, 64, 64, p.hull); hole(g, 17.2f, 13, 9.3f);
    pills(g, 26.6f, 36, 36, 8.3f, 1, 3); pills(g, -28.6f, 36, 36, 8.3f, 1, 3);
    g.soft(9.2f, 45.6f, 16, 24, 3.4f, K_INK); g.soft(11, 47.4f, 12.4f, 24, 2.2f, p.panel);
}
void paint_golf(Canvas g, const Paints& p) { // a quarter of the size
    g.rect(0, 0, 32, 32, K_CREAM); g.rect(0, 0, 32, 3, p.panel); g.rect(0, 3, 32, 2, K_INK); hole(g, 16, 19, 10.4f);
}
void paint_leaf(Canvas g) { // two halves folded along the middle, from the tip at the lower left; nothing around it
    auto half = [&](float side, float along, float wide, Rgb c) {
        static const float SHAPE[4][2] = {{-0.5f, 0}, {-0.12f, 0.24f}, {0.22f, 0.20f}, {0.5f, 0}};
        Canvas::Pts q;
        for (auto& p : SHAPE) { const float a = p[0] * along * 34, b = p[1] * wide * side * 34; q.push_back({16.5f + 0.64f * a + 0.77f * b, 15 - 0.77f * a + 0.64f * b}); }
        g.fig(q, c);
    };
    half(-1, 1.14f, 1.30f, K_INK); half(1, 1.14f, 1.30f, K_INK);
    half(-1, 1, 1, {10, 164, 68}); half(1, 1, 1, {74, 200, 92});
}
void paint_sign(Canvas g) { // a white board, what it points to on it (a crate), the dark tip; the post's colour in a corner
    g.rect(0, 0, 32, 32, {248, 248, 246});
    g.rect(0, 0, 14, 2, K_INK); g.rect(0, 0, 2, 15, K_INK);
    g.rect(0, 27, 3, 5, {138, 74, 36});
    g.rect(7.6f, 7.6f, 20.8f, 20.8f, K_INK); g.rect(9, 9, 18, 18, {206, 44, 34});
    g.rect(12.2f, 12.2f, 11.6f, 11.6f, K_INK); g.rect(13.2f, 13.2f, 9.6f, 9.6f, {238, 186, 30});
}
#include "game/hd/ground/hd_sheets.h"
#include "hd_animals.h"
#include "hd_gear.h"
#include "game/hd/ground/hd_park.h"
const std::pair<u32, int> PARK[] = {
    {0x9C61B8A1u, PARK_MEDAL}, {0xB1227886u, PARK_MEDAL + 1}, {0xEB50B1A9u, PARK_MEDAL + 2},
    {0xB3EA3E09u, PARK_MEDAL + 3}, {0xD359D010u, PARK_MEDAL + 4}, {0x3022FF17u, PARK_MEDAL + 5}, {0x75F11345u, PARK_MEDAL + 6},
    {0xA53E9928u, PARK_ROCKS}, {0xE4A56171u, PARK_ROCKS}, {0x6777E76Fu, PARK_COBBLES}, {0x4CD0B50Cu, PARK_DUNE},
    {0x5011D4A3u, PARK_ICE}, {0x90369BA9u, PARK_POST}, {0x0FACBBCDu, PARK_PIG}, {0xE3E04DCDu, PARK_PENGUIN},
    {0x15DC670Eu, PARK_BEAR}, {0xF5D7919Eu, PARK_SOLDIER}, {0x9174E00Bu, PARK_LEAF_DROP}, {0x7E5E5F81u, PARK_PETALS},
    {0x74F238DDu, PARK_PIPES}, {0x11927259u, PARK_BUBBLES}, {0xEA1E6DA1u, PARK_BUBBLES}, {0xF46DDEDBu, PARK_THATCH},
    {0x6834BD0Du, PARK_TOPIARY}, {0x7AF779C3u, PARK_WHEEL}, {0xA5EDF364u, PARK_CLOTH}, {0x6A7F1832u, PARK_IGLOO},
    {0xDEF3E335u, PARK_NEON}, {0xE6208F23u, PARK_STAND}, {0x0F5C2D13u, PARK_ROCKET}, {0x423A38C7u, PARK_LEAVES},
};
// Things that have a quarter of a picture to themselves: the other three hold whatever else the level loaded, so they are known by
// that quarter alone. Each is painted where its own quarter was when it was drawn (home), then moved to where the level has it.
struct QuarterThing { u32 hash; Sheet sheet; int home_u, home_v; };
const QuarterThing QUARTER_THINGS[] = {
    {0x06B3DCE6u, GOAL, 0, 32}, {0x34F0B37Bu, PHOENIX, 0, 0}, {0xFA872186u, LANTERN_OUT, 0, 0},
    {0x43BE8FE4u, G_SPRING_BOOT, 0, 0}, {0xE491840Du, G_SLIPPER_EYE, 0, 0}, {0x02A1FEE5u, G_HEAVY_BOOT, 0, 0},
    {0x9D810CD8u, PLAQUE, 0, 32}, {0x5E553D20u, BRIDGE, 0, 0},
};
const QuarterThing* quarter_thing(Sheet sheet) {
    for (const QuarterThing& t : QUARTER_THINGS) if (t.sheet == sheet) return &t;
    return nullptr;
}
Sheet sheet_of(const Seen& s, int u, int v, int size = 64) { // by some points of the picture, whatever its palette
    const u16* vr = gpu_vram();
    const int tx = (s.page & 15) * 64, ty = (s.page >> 4 & 1) * 256;
    u32 h = 2166136261u;
    for (int k = 0; k < 64; k++) {
        const int x = u + (k * 37 & 63 & (size - 1)), y = v + ((k * 13 + (k >> 2)) & 63 & (size - 1));
        h = (h ^ (vr[((ty + y) & 511) * 1024 + ((tx + x / 4) & 1023)] >> ((x & 3) * 4) & 15)) * 16777619u;
    }
    if (size == 32) for (const QuarterThing& t : QUARTER_THINGS) if (t.hash == h) return t.sheet;
    if (size == 32) return h == 0x9E8BC921u ? GOLF : h == 0xCD0063CAu ? LEAF : h == 0x3B31E2C3u ? SIGN : NO_SHEET;
    if (h == 0x01747E37u) return FLIER;
    if (h == 0xA7726E9Du) return STEALTH;
    if (h == 0xB47B3679u) return MECH;
    if (h == 0xFD3ACB35u) return DOZER;
    static const std::pair<u32, Sheet> SCENERY[] = {{0x727A4F49u, PALM}, {0x5183A61Du, FIR}, {0x67DFD4DAu, BLOSSOM}, {0x416A93EBu, BLOSSOM_LONG}, {0xAC9BB359u, WILLOW}, {0x869058DFu, SKULL}, {0x06EFBDADu, HOUSE_1}, {0x9974DD5Eu, HOUSE_2},
                                                    {0xE7A116B7u, HOUSE_3}, {0x065108BAu, HOUSE_8}, {0x957EA189u, CHURCH}, {0xE1AA4AD7u, POST_OFFICE}, {0x83ED2CD2u, FARMHOUSE}, {0x91CEB993u, SNOWMAN}, {0x05963C68u, TRUNK}, {0xBCBD5ECAu, FUNGUS},
                                                    {0x0DAF003Au, WINDMILL}, {0x58E075EFu, TROUGH}, {0xEA6C1170u, DOGHOUSE}, {0xE664869Fu, BUS_STOP}, {0xB78236E4u, BENCH}, {0x7A1312CAu, BENCH}, {0x854516B4u, PARK_BIN}, {0xB8CD093Eu, BIN_OVER},
                                                    {0xDA41BD84u, TENT}, {0x681635BFu, SPADE}, {0xF0C88762u, HANGAR}, {0x12CE60CAu, MECH_HALL}, {0xAAB11783u, GINGER_HOUSE}, {0x6A596AF9u, POLE}, {0xFD2A1E88u, SCIENTIST}, {0x599BFD7Bu, BUS},
                                                    {0x530D87D8u, BIPLANE}, {0x8FA2B4E7u, OBELISK}, {0x7B72576Eu, SPHINX}, {0x221C1DFDu, ANKH}, {0x35B4F30Au, PAGODA}, {0x98C69921u, HUT}, {0x81AE8767u, LANTERN},
                                                    {0x85D9E3FDu, TOTEM}, {0xE915ED78u, MARBLE}, {0xF42DBBD1u, STONE_BUDDY}, {0xDD756A70u, REACTOR}, {0x20CB7A64u, NUCLEAR}, {0x1DA8FE37u, BEACON}, {0x98376ED8u, BEACON_2},
                                                    {0x437F18E7u, CAGE}, {0x77299769u, ROBOT_EYES}, {0x8DFC6BB0u, ROBOT_LEFT}, {0xC7EB64BCu, ROBOT_RIGHT}, {0xF0237655u, ROBOT_VENTS}, {0xFCCBC9F6u, CONSOLE}, {0xC2041644u, BASE}, {0x52DB4508u, TOWER_TOP},
                                                    {0xD781A429u, TOWER_ROOF}, {0x043A572Bu, TOWER_WALL}, {0xBDAE0E0Cu, TOWER_DOOR}, {0x589838B7u, SAND_FORT}, {0x1A562E05u, SNOW_FORT}, {0xC6DC7E6Bu, GRASS_FORT}, {0xA9523B16u, PAGODA_FORT}, {0x8DE1029Cu, STATION},
                                                    {0xBC8BA558u, HUT}, {0x85A2E605u, DUMMY},
                                                    // the animals, and the characters that have a body of their own (hd_animals.h)
                                                    {0xB4AE3E6Cu, A_DOG}, {0x491CA631u, A_DOG_TEAM}, {0xAAAE62F7u, A_DOG_TARGET}, {0xDAF4F72Cu, A_LION}, {0xE021498Au, A_PIG}, {0x8817F56Du, A_PIG_TEAM}, {0xEB2D6FF8u, A_CAT}, {0x7E2FBA84u, A_WOLF},
                                                    {0x592A91DFu, A_RAM}, {0x58452361u, A_SHEEP}, {0x70638796u, A_SHEEP_TEAM}, {0x4D9E9A64u, A_CAMEL}, {0xD9B9B8E4u, A_BULL}, {0x8B6D407Cu, A_HORSE}, {0x4B49E202u, A_LIZARD}, {0xB0DA2F01u, A_SEAL},
                                                    {0xCA853304u, A_ELEPHANT}, {0x0E38AB37u, A_BEAR}, {0x94298AA7u, A_BEAR}, {0xFA2C7D78u, A_MONKEY}, {0xA1DFAD2Fu, A_PENGUIN}, {0x1F512384u, A_PENGUIN_TEAM}, {0x8F187A8Du, A_PUFFIN}, {0x8E2E2E56u, A_HOOLEY},
                                                    {0xD5400023u, A_BARREL}, {0x92E3C30Eu, A_GENERAL}, {0xD119D482u, A_GHOST}, {0xE85AE115u, A_BADDIE},
                                                    {0x89D51607u, G_MISSILE}, {0x7B3C0A03u, G_BOMBER}};
    for (const auto& k : SCENERY) if (k.first == h) return k.second;
    if (hd_src_park_now()) for (const auto& k : PARK) if (k.first == h) return (Sheet)k.second;
    return h == 0xFFA45EA9u ? ROLL : h == 0x684F947Eu ? HULL : h == 0x46BDD059u ? GUN : h == 0xD2527A9Cu ? LAMPS : NO_SHEET;
}

std::vector<Dot> cut(std::vector<Dot> p, const V3* t) { // to a triangle, whichever way it turns
    const float turn = (t[1].x - t[0].x) * (t[2].y - t[0].y) - (t[1].y - t[0].y) * (t[2].x - t[0].x) < 0 ? -1.f : 1.f;
    for (int k = 0; k < 3 && p.size() >= 3; k++) {
        const V3 a = t[k], b = t[(k + 1) % 3];
        auto side = [&](V3 q) { return turn * ((b.x - a.x) * (q.y - a.y) - (b.y - a.y) * (q.x - a.x)); };
        std::vector<Dot> o;
        for (size_t i = 0; i < p.size(); i++) {
            const Dot s = p[i], e = p[(i + 1) % p.size()];
            const float ds = side(s.p), de = side(e.p);
            if (ds >= 0) o.push_back(s);
            if ((ds > 0 && de < 0) || (ds < 0 && de > 0)) { const float k = ds / (ds - de); o.push_back({s.p + (e.p - s.p) * k, mix(s.c, e.c, k)}); }
        }
        p.swap(o);
    }
    return p;
}
int number(int kind, int light, Rgb a, Rgb b) {
    const std::array<int, 8> k = {kind, light, (int)a.r, (int)a.g, (int)a.b, (int)b.r, (int)b.g, (int)b.b};
    auto f = s_which.find(k);
    if (f != s_which.end()) return f->second;
    const size_t MOST_PICTURES = 32768 - HD_PICTURE; // GpuDrawState::hd_tile names them, in 16 bits
    if (s_pictures.size() >= MOST_PICTURES) return -1;
    s_pictures.emplace_back();
    return s_which[k] = (int)s_pictures.size() - 1;
}
// Scenery (hd_sheets.h). A face that shows a few texels only is of one colour, as in the game: its picture is all of that.
std::unordered_set<int> s_one_colour; // pictures of one colour
std::unordered_set<int> s_widens; // of the things on the maps but the trees and houses
std::unordered_map<int, std::array<int, 2>> s_gaps; // those with nothing between their shapes: in which rows
std::unordered_set<int> s_half; // four sheets in one
std::unordered_set<int> s_ribbons; // the medals', whose corners hd_picture_across puts right
std::unordered_set<int> s_scenery; // all that scenery_picture and robot_picture made
// The great robot's four sheets make one picture, the towers' too, and some of their faces go across them.
int robot_picture(Seen& s, int at, bool tower) { // at: where they are in the page
    s.u = at; s.v = 128;
    const bool flash = std::min(texel(s, 1, 63).g, tower ? texel(s, 4, 10).b : texel(s, 1, 40).g) > 200;
    const size_t had = s_pictures.size();
    const int n = number(398 + !tower, hd_ground_virtual(), {(float)flash, 0, 0}, {});
    if (n < 0 || s_pictures.size() == had) return n;
    s_half.insert(n);
    s_scenery.insert(n);
    for (int k = 0; k < 4; k++) {
        const float x = k & 1 ? 64.f : 0, y = k & 2 ? 64.f : 0;
        s.u = at + (k & 1 ? 64 : 0); s.v = k & 2 ? 192 : 128;
        Picture one;
        Sheets q{{one, 0, 0}, [&](float u, float v) { return by(texel(s, (int)u, (int)v), flash ? 1.f : 0.88f); }, flash ? K_WHITE : K_INK};
        q.within(0, 0, 64, 64, [&] { if (tower) { if (k == 0) q.tower_top(); else if (k == 1) q.tower_roof(); else if (k == 2) q.tower_wall(); else q.tower_door(); } else if (k == 0) q.robot_eyes(); else if (k == 1) q.robot_vents(); else q.robot_plate(k == 3); });
        for (auto& figure : one.all) { for (Dot& d : figure) { d.p.x = (d.p.x + x) / 2; d.p.y = (d.p.y + y) / 2; } s_pictures[(size_t)n].all.push_back(figure); }
    }
    return n;
}
// The same for the story map: four sheets side by side that some of its models' faces go across (the islands, the rocket's stand, the igloo, bushes)
bool park_wide(Sheet s) { return (s >= PARK_STAND && s < PARK_ROCKET) || s == PARK_IGLOO || s == PARK_TOPIARY; }
void park_paint(ParkSheets& q, int sheet, int part) {
    if (sheet >= PARK_STAND && sheet < PARK_ROCKET) { static const int KIND[4] = {0, 2, 3, 1}; q.stand(KIND[part]); }
    else if (sheet == PARK_IGLOO) { if (part < 2) q.igloo(part == 1); else q.igloo_door(); }
    else if (sheet == PARK_TOPIARY) { if (part < 2) q.topiary(); }
    else if (sheet >= PARK_MEDAL && sheet < PARK_ROCKS) q.medal(sheet - PARK_MEDAL);
    else if (sheet == PARK_ROCKS) q.rocks();
    else if (sheet == PARK_COBBLES) q.cobbles();
    else if (sheet == PARK_DUNE) q.dune();
    else if (sheet == PARK_ICE) q.ice_hills();
    else if (sheet == PARK_POST) q.post();
    else if (sheet == PARK_PIG) q.pig();
    else if (sheet == PARK_PENGUIN) q.penguin();
    else if (sheet == PARK_BEAR) q.bear();
    else if (sheet == PARK_SOLDIER) q.soldier();
    else if (sheet == PARK_LEAF_DROP) q.leaf_drop();
    else if (sheet == PARK_PETALS) q.petals();
    else if (sheet == PARK_PIPES) q.pipes();
    else if (sheet == PARK_BUBBLES) q.bubbles();
    else if (sheet == PARK_THATCH) q.thatch();
    else if (sheet == PARK_WHEEL) q.wheel();
    else if (sheet == PARK_CLOTH) q.cloth();
    else if (sheet == PARK_NEON) q.neon_box();
    else if (sheet == PARK_ROCKET) q.rocket();
    else if (sheet == PARK_LEAVES) q.leaves();
}
int park_picture(Seen& s, Sheet sheet, int u0, int v0, int u1, int v1) {
    const u16* palette = gpu_vram() + (s.clut >> 6 & 511) * 1024 + (s.clut & 63) * 16;
    u32 key = 2166136261u;
    for (int k = 0; k < 16; k++) key = (key ^ palette[k]) * 16777619u;
    const bool wide = park_wide(sheet), bright = (sheet >= PARK_MEDAL && sheet < PARK_ROCKS) || sheet == PARK_NEON;
    const int w = u1 - u0, h = v1 - v0;
    const bool stripes = bright && sheet != PARK_NEON && (u1 & 63) < 10 && (v1 & 63) < 10 && w > 1; // a medal's ribbon: its corners are at 0, 2, 4, 7 and 9 of ten texels, whole ones, where the model has them at a sixth, a half...
    const bool metal = bright && sheet != PARK_NEON && !stripes && ((u0 & 63) > 9 || (v0 & 63) > 9);
    const bool plain = !wide && !stripes && (!w || !h || (w <= 8 && h <= 8));
    s.u = wide ? u0 & 128 : u0 & 192; s.v = wide ? v0 & 128 : v0 & 192;
    const float glow = bright ? 1 : 0.94f;
    const Rgb one = plain && metal ? (sheet == PARK_MEDAL ? Rgb{185, 191, 199} : Rgb{242, 185, 15}) : plain ? by(texel(s, (u0 & 63) + w / 2, (v0 & 63) + h / 2), glow) : Rgb{};
    const size_t had = s_pictures.size();
    const int n = plain ? number(392, 0, {std::round(one.r), std::round(one.g), std::round(one.b)}, {}) : number(400 + sheet, stripes, {(float)(key & 0xFFFF), (float)(key >> 16), 0}, {});
    if (n < 0 || s_pictures.size() == had) return n;
    s_scenery.insert(n);
    auto paint = [&](Picture& to, int part) { ParkSheets q(Sheets{{to, 0, 0}, [&](float x, float y) { return by(texel(s, (int)x, (int)y), glow); }, K_INK}); park_paint(q, sheet, part); };
    if (plain) { Canvas{s_pictures.back(), 0, 0}.rect(-1, -1, 66, 66, one); s_one_colour.insert(n); }
    else if (stripes) { // five of them, as wide as the picture
        s_ribbons.insert(n);
        for (int k = 0; k < 5; k++) Canvas{s_pictures.back(), 0, 0}.rect(12.8f * (float)k, -1, 12.82f, 66, texel(s, 1 + 2 * k, 5));
    }
    else if (wide) {
        s_half.insert(n);
        const int u = s.u, v = s.v;
        for (int k = 0; k < 4; k++) {
            s.u = u + (k & 1) * 64; s.v = v + (k >> 1) * 64;
            Picture part;
            paint(part, k);
            for (auto& figure : part.all) { for (Dot& d : figure) { d.p.x = (std::clamp(d.p.x, 0.f, 64.f) + (float)(k & 1) * 64) / 2; d.p.y = (std::clamp(d.p.y, 0.f, 64.f) + (float)(k >> 1) * 64) / 2; } s_pictures[(size_t)n].all.push_back(figure); }
        }
    } else paint(s_pictures.back(), 0);
    if (!plain && (sheet == PARK_TOPIARY || sheet == PARK_LEAVES)) s_gaps[n] = {0, 63};
    if (!bright) for (auto& figure : s_pictures[(size_t)n].all) for (Dot& d : figure) {
        u8 c[3] = {(u8)std::clamp(d.c.r, 0.f, 255.f), (u8)std::clamp(d.c.g, 0.f, 255.f), (u8)std::clamp(d.c.b, 0.f, 255.f)};
        hd_env_tone(c[0], c[1], c[2], 0.5f);
        d.c = {(float)c[0], (float)c[1], (float)c[2]};
    }
    return n;
}
int scenery_picture(Seen& s, Sheet sheet, int u0, int v0, int u1, int v1) {
    const int x0 = u0 & 63, y0 = v0 & 63, x1 = u1 & 63, y1 = v1 & 63, w = x1 - x0, h = y1 - y0;
    if (sheet == LANTERN && x1 <= 31 && y0 >= 32) sheet = HUT; // side by side in one picture
    if (sheet == PALM && (x1 > 31 || y1 > 31)) return -1; // the rest of these two is other things'
    if (sheet == FIR && !(x1 <= 31 && y1 <= 31) && !(x0 >= 32 && x1 <= 39 && y0 >= 32)) return -1;
    const bool here = sheet == BUS_STOP || sheet == HUT || sheet == BEACON ? x1 <= 31 && y0 >= 32 : sheet == LANTERN || sheet == BEACON_2 ? x0 >= 32 && y0 >= 32 : sheet != SPADE || y0 >= 32;
    if (!here || (sheet == ANKH && (w > 8 || h > 8))) return -1; // the rest of these is other things' too
    s.u = u0 & 192; s.v = v0 & 192;
    int moved_u = 0, moved_v = 0; // from where it is painted to where the level has it
    if (const QuarterThing* const quarter = quarter_thing(sheet)) {
        moved_u = (u0 & 32) - quarter->home_u; moved_v = (v0 & 32) - quarter->home_v;
        s.u += moved_u; s.v += moved_v;
    }
    const u16* palette = gpu_vram() + (s.clut >> 6 & 511) * 1024 + (s.clut & 63) * 16;
    u32 key = 2166136261u;
    bool flash = true; // hit: all white for a moment
    for (int k = 0; k < 16; k++) { key = (key ^ palette[k]) * 16777619u; if (k & 1) flash = flash && (palette[k] & 0x6318) == 0x6318; }
    const bool own = hd_ground_virtual() && !hd_src_park_now(), gear = sheet >= G_BOMBER && sheet <= G_HEAVY_BOOT, fine = gear || sheet == DUMMY || (sheet >= A_DOG && sheet <= A_BADDIE), plain = !w || !h || (w <= (fine ? 2 : 8) && h <= (fine ? 2 : 8) && !(sheet == BIPLANE && x0 >= 32 && y1 <= 32)) || (sheet == SKULL && h <= 2);
    const bool end = sheet == BENCH && x0 == 62;
    const float glow = sheet == FIR || sheet == SNOWMAN || flash ? 1 : sheet == TRUNK ? 0.46f : 0.88f; // the game's light on them is never full; snow stays white
    const Rgb one = plain ? by(texel(s, (x0 + x1) / 2 - moved_u, (y0 + y1) / 2 - moved_v), glow) : Rgb{};
    const size_t had = s_pictures.size();
    const int n = plain ? number(sheet > FARMHOUSE ? 391 : 390, own, {std::round(one.r), std::round(one.g), std::round(one.b)}, {}) : number(400 + sheet, own + 2 * end, {(float)(key & 0xFFFF), (float)(key >> 16), 0}, {(float)moved_u, (float)moved_v, 0});
    if (n < 0 || s_pictures.size() == had) return n;
    s_scenery.insert(n);
    Canvas g{s_pictures.back(), 0, 0};
    Gear q{{{g, [&](float x, float y) { return by(texel(s, (int)x, (int)y), glow); }, flash ? K_WHITE : K_INK}}};
    if (plain) { g.rect(-1, -1, 66, 66, one); s_one_colour.insert(n); if (sheet > FARMHOUSE) s_widens.insert(n); }
    else if (sheet == PALM) q.palm();
    else if (sheet == FIR) q.fir();
    else if (sheet == BLOSSOM || sheet == BLOSSOM_LONG) q.blossoms(sheet == BLOSSOM_LONG);
    else if (sheet == WILLOW) q.willow();
    else if (sheet == SKULL) q.skull();
    else if (sheet == HOUSE_1) q.house_1();
    else if (sheet == HOUSE_2) q.house_2();
    else if (sheet == HOUSE_3) q.house_3();
    else if (sheet == HOUSE_8) q.house_8();
    else if (sheet == CHURCH) q.church();
    else if (sheet == POST_OFFICE) q.post_office();
    else if (sheet == FARMHOUSE) q.farmhouse();
    else if (sheet == SNOWMAN) q.snowman();
    else if (sheet == TRUNK) q.trunk();
    else if (sheet == FUNGUS) q.fungus();
    else if (sheet == WINDMILL) q.windmill();
    else if (sheet == TROUGH) q.trough();
    else if (sheet == DOGHOUSE) q.doghouse();
    else if (sheet == BUS_STOP) q.bus_stop();
    else if (sheet == BENCH) q.bench(end);
    else if (sheet == PARK_BIN) q.park_bin();
    else if (sheet == BIN_OVER) q.bin_over();
    else if (sheet == TENT) q.tent();
    else if (sheet == SPADE) q.spade();
    else if (sheet == HANGAR || sheet == MECH_HALL) q.hangar(sheet == HANGAR);
    else if (sheet == GINGER_HOUSE) q.ginger_house();
    else if (sheet == POLE) q.pole();
    else if (sheet == SCIENTIST) q.scientist();
    else if (sheet == BUS) q.bus();
    else if (sheet == BIPLANE) q.biplane();
    else if (sheet == GOAL) q.goal();
    else if (sheet == OBELISK) q.obelisk();
    else if (sheet == SPHINX) q.sphinx();
    else if (sheet == PAGODA) q.pagoda();
    else if (sheet == HUT) q.hut();
    else if (sheet == LANTERN) q.lantern();
    else if (sheet == PLAQUE) q.plaque();
    else if (sheet == TOTEM) q.totem();
    else if (sheet == MARBLE) q.marble();
    else if (sheet == STONE_BUDDY) q.stone_buddy();
    else if (sheet == PHOENIX) q.phoenix();
    else if (sheet == REACTOR) q.reactor();
    else if (sheet == NUCLEAR) q.nuclear();
    else if (sheet == BEACON || sheet == BEACON_2) q.beacon(sheet == BEACON ? 0.f : 32.f);
    else if (sheet == CAGE) q.cage();
    else if (sheet == ROBOT_EYES) q.robot_eyes();
    else if (sheet == ROBOT_LEFT) q.robot_plate(false);
    else if (sheet == ROBOT_RIGHT) q.robot_plate(true);
    else if (sheet == ROBOT_VENTS) q.robot_vents();
    else if (sheet == CONSOLE) q.console();
    else if (sheet == TOWER_TOP) q.tower_top();
    else if (sheet == TOWER_ROOF) q.tower_roof();
    else if (sheet == TOWER_WALL) q.tower_wall();
    else if (sheet == TOWER_DOOR) q.tower_door();
    else if (sheet == SAND_FORT) q.sand_fort();
    else if (sheet == SNOW_FORT) q.snow_fort();
    else if (sheet == GRASS_FORT) q.grass_fort();
    else if (sheet == PAGODA_FORT) q.pagoda_fort();
    else if (sheet == STATION) q.station();
    else if (sheet == A_DOG) q.dog(false, false);
    else if (sheet == A_DOG_TEAM) q.dog(true, false);
    else if (sheet == A_DOG_TARGET) q.dog(false, true);
    else if (sheet == A_LION) q.lion();
    else if (sheet == A_PIG) q.pig(false);
    else if (sheet == A_PIG_TEAM) q.pig(true);
    else if (sheet == A_CAT) q.cat();
    else if (sheet == A_WOLF) q.wolf();
    else if (sheet == A_RAM) q.ram();
    else if (sheet == A_SHEEP) q.sheep(false);
    else if (sheet == A_SHEEP_TEAM) q.sheep(true);
    else if (sheet == A_CAMEL) q.camel();
    else if (sheet == A_BULL) q.bull();
    else if (sheet == A_HORSE) q.horse();
    else if (sheet == A_LIZARD) q.lizard();
    else if (sheet == A_SEAL) q.seal();
    else if (sheet == A_ELEPHANT) q.elephant();
    else if (sheet == A_BEAR) q.bear();
    else if (sheet == A_MONKEY) q.monkey();
    else if (sheet == A_PENGUIN) q.penguin(false);
    else if (sheet == A_PENGUIN_TEAM) q.penguin(true);
    else if (sheet == A_PUFFIN) q.puffin();
    else if (sheet == A_HOOLEY) q.hooley();
    else if (sheet == A_BARREL) q.barrel();
    else if (sheet == A_GENERAL) q.general();
    else if (sheet == A_GHOST) q.ghost();
    else if (sheet == A_BADDIE) q.baddie();
    else if (sheet == BRIDGE) q.bridge();
    else if (sheet == DUMMY) q.target();
    else if (sheet == G_BOMBER) q.stealth_bomber();
    else if (sheet == G_MISSILE) q.missile();
    else if (sheet == G_SPRING_BOOT) q.spring_boot();
    else if (sheet == G_SLIPPER_EYE) q.slipper_eye();
    else if (sheet == G_HEAVY_BOOT) q.heavy_boot();
    else if (sheet == LANTERN_OUT) q.lantern_out();
    else return -1;
    if (!plain && (moved_u || moved_v)) for (auto& figure : s_pictures.back().all) for (Dot& d : figure) { d.p.x += (float)moved_u; d.p.y += (float)moved_v; }
    if (sheet >= BLOSSOM && sheet <= WILLOW && !plain) s_gaps[n] = {sheet == WILLOW ? 1 : 40, 63};
    if (sheet == BENCH && !plain) s_gaps[n] = {0, 63};
    if (sheet == WINDMILL && !plain) s_gaps[n] = {0, 31};
    if (!own && !flash && !gear) for (auto& figure : s_pictures.back().all) for (Dot& d : figure) {
        u8 c[3] = {(u8)std::clamp(d.c.r, 0.f, 255.f), (u8)std::clamp(d.c.g, 0.f, 255.f), (u8)std::clamp(d.c.b, 0.f, 255.f)};
        hd_env_tone(c[0], c[1], c[2], 0.5f);
        d.c = {(float)c[0], (float)c[1], (float)c[2]};
    }
    return n;
}
} // namespace

bool hd_picture_plain(int n) { return s_one_colour.count(n) != 0; }
bool hd_picture_widens(int n) { return s_widens.count(n) != 0; }
// Where in the picture a polygon's corners lie, across. A ribbon's are at a sixth, a third, a half of the model but in whole texels of
// ten in the picture: the middle at 4 in some models and at 5 in others, and near ones the game cuts at the middle of their sides, in whole texels again.
void hd_picture_across(int n, int count, int* u, const int* v) {
    if (!s_ribbons.count(n)) return;
    static const u8 HIGH[10] = {0, 5, 16, 21, 32, 37, 47, 47, 58, 63}, LOW[10] = {0, 5, 11, 21, 32, 32, 42, 53, 58, 63};
    bool cut = false; // the middle at 4, so 5 is between it and the next corner
    for (int k = 0; k < count; k++) cut |= u[k] == 8 || (u[k] == 4 && v[k] >= 7);
    for (int k = 0; k < count; k++) u[k] = v[k] < 7 ? HIGH[std::min(u[k], 9)] : u[k] == 5 && cut ? 42 : LOW[std::min(u[k], 9)];
}
bool hd_picture_scenery(int n) { return s_scenery.count(n) != 0; }
bool hd_picture_half(int n) { return s_half.count(n) != 0; }
bool hd_picture_open(int n, int v) { const auto g = s_gaps.find(n); return g != s_gaps.end() && (v & 63) >= g->second[0] && (v & 63) <= g->second[1]; }

// the picture for a face drawn with this page, palette and part of the page; -1: the game's own stays
int hd_picture_of(u32 page, u32 clut, int u0, int v0, int u1, int v1, bool pad, float lx, float ly, HdPaint own) {
    Seen s;
    s.page = (u16)page; s.clut = (u16)clut;
    auto is = [](Rgb c, int r, int g, int b) { return std::fabs(c.r - r) + std::fabs(c.g - g) + std::fabs(c.b - b) < 24; };
    int n = -1;
    const size_t had = s_pictures.size();
    if (!pad && hd_src_park_now() && (page >> 7 & 3) == 0) {
        if (clut == 0x59FE && (page & 15) == 13) { s.page = (u16)(page - 1); u0 = u1 = 64 + 30; v0 = v1 = 192 + 40; } // a face of the moon's dust that the game takes from another page: one colour of it
        if (!((u0 ^ u1) & 128) && !((v0 ^ v1) & 128))
            if (const Sheet wide = sheet_of(s, u0 & 128, v0 & 128); park_wide(wide) && !(wide == PARK_TOPIARY && (v1 & 64)) && !(wide == PARK_IGLOO && (u1 & v1 & 64))) return park_picture(s, wide, u0, v0, u1, v1);
        if ((u0 ^ u1) < 64 && (v0 ^ v1) < 64)
            if (const Sheet one = sheet_of(s, u0 & 192, v0 & 192); one >= PARK_MEDAL) return park_picture(s, one, u0, v0, u1, v1);
    }
    if (pad) {
        if (u1 - u0 != 63 || v1 - v0 != 63) return -1;
        bool lit = false;
        const int part = hd_pad_part(page, u0, v0, lit); // of 3 x 3 crates
        const u16 ground = gpu_vram()[(clut >> 6 & 511) * 1024 + (((clut & 63) * 16 + 4) & 1023)]; // in all of those the border's colour is number 4: the middle shows none of it
        const Rgb edge = part >= 0 ? Rgb{(ground & 31) * 255 / 31.f, (ground >> 5 & 31) * 255 / 31.f, (ground >> 10 & 31) * 255 / 31.f} : texel(s, u0 + 1, v0 + 1);
        if (const Rgb ball = texel(s, u0 + 32, v0 + 16); part < 0 && std::max({edge.r, edge.g, edge.b}) < 16 && ball.r > 100 && ball.r == ball.g && ball.g == ball.b) { // the pad that makes bombs, of no team
            n = number(3, (int)std::lround(lx * 10) * 100 + (int)std::lround(ly * 10), {}, {});
            if (n >= 0 && s_pictures.size() > had) paint_bomb_pad({s_pictures.back(), lx, ly});
            return n;
        }
        Rgb team = edge, cloth, band; // the team whose colour the border has a dark shade of
        float best = -1;
        for (Rgb t : TEAMS) { const V3 a = unit({t.r, t.g, t.b}), b = unit({edge.r, edge.g, edge.b}); const float d = dot(a, b); if (d > best) { best = d; team = t; } }
        team_of(team, cloth, band);
        const bool own = hd_ground_virtual(); // the virtual maps' pads keep the game's colours and corners
        const Rgb square = own ? mix(team, {255, 255, 255}, 0.22f) : is(team, 0, 123, 255) ? Rgb{30, 110, 206} : by(cloth, 0.96f), border = own ? edge : by(square, 0.70f); // its team's colour all over, as in the game
        int lamp = 0; // the light in the holes: the game has a picture for each of its sizes
        for (int u = 40; u < 56; u++) { const Rgb c = texel(s, u0 + u, v0 + 48); lamp += c.g > c.r + 40 && c.g > c.b + 40; }
        { const float k = 1 / std::max(0.01f, std::hypot(lx, ly)); lx *= k; ly *= k; }
        if (part >= 0) {
            n = number(-1 - part * 2 - lit, (int)std::lround(lx * 10) * 100 + (int)std::lround(ly * 10), square, border);
            if (n >= 0 && s_pictures.size() > had) paint_wide_pad({s_pictures.back(), lx, ly}, part, border, square, lit ? 4.f : 0.f, own ? 3.f : 22.f);
            return n;
        }
        n = number(16 + lamp, (int)std::lround(lx * 10) * 100 + (int)std::lround(ly * 10), square, border);
        if (n >= 0 && s_pictures.size() > had) paint_pad({s_pictures.back(), lx, ly}, border, square, (float)lamp / 2, own ? 3.f : 22.f);
    } else if ((page & 0x1F) == 0x0D && u0 >= 64 && v0 >= 64 && u1 <= 127 && v1 <= 127 && u1 - u0 > 19 && v1 - v0 > 19) { // a big crate's face comes in quarters, or in thirds along a side of 3 crates
        const Rgb c = texel(s, 96, 68), p = texel(s, 96, 96);
        const bool glass = c.b > c.r + 40, space = glass && p.r > 200 && p.g < 40, spent = glass && p.r < 90 && std::fabs(p.r - p.b) < 12, blue = glass && p.b > 200 && p.r < 40; // that world's: dark glass, a red middle, a blue or a grey one
        if (!space && !spent && !blue && (p.r < 200 || p.g < 180 || p.b > 40)) return -1;
        const int k = space ? 3 : spent ? 4 : blue ? 5 : is(c, 255, 0, 0) ? 0 : is(c, 0, 0, 239) ? 1 : is(c, 58, 58, 58) ? 2 : -1;
        if (k < 0) return -1;
        static const Rgb C[6][3] = {{{206, 44, 34}, {120, 24, 24}, {238, 186, 30}}, {{36, 96, 190}, {16, 46, 110}, {120, 190, 240}}, {{74, 76, 84}, {30, 31, 36}, {238, 186, 30}}, {{27, 50, 84}, {12, 23, 44}, {206, 44, 34}}, {{27, 50, 84}, {12, 23, 44}, {74, 76, 84}}, {{27, 50, 84}, {12, 23, 44}, {36, 96, 190}}};
        n = number(1, 0, C[k][0], C[k][2]);
        if (n >= 0 && s_pictures.size() > had) paint_crate({s_pictures.back(), 0, 0}, C[k][0], C[k][1], C[k][2]);
    } else if ((page & 0x1F) == 0x0F && u0 >= 192 && v1 <= 63 && is(texel(s, 193, 45), 115, 140, 197)) {
        Rgb cloth, band;
        team_of(texel(s, 197, 20), cloth, band);
        n = number(2, 0, cloth, band);
        if (n >= 0 && s_pictures.size() > had) paint_base({s_pictures.back(), 0, 0}, cloth, band);
    } else if ((page >> 7 & 3) == 0 && v0 >= 128 && (u0 ^ u1) < 128 && ((u0 ^ u1) >= 64 || (v0 ^ v1) >= 64) && (sheet_of(s, u0 & 128, 128) == ROBOT_EYES || sheet_of(s, u0 & 128, 128) == TOWER_TOP)) {
        return robot_picture(s, u0 & 128, sheet_of(s, u0 & 128, 128) == TOWER_TOP);
    } else if ((page >> 7 & 3) == 0 && (u0 ^ u1) < 64 && (v0 ^ v1) < 64) {
        Sheet sheet = sheet_of(s, u0 & 192, v0 & 192);
        const bool within = (u0 ^ u1) < 32 && (v0 ^ v1) < 32;
        if (sheet >= PALM && sheet != BASE) {
            n = scenery_picture(s, sheet, u0, v0, u1, v1);
            if (n >= 0 || !within) return n;
            sheet = NO_SHEET; // another thing's quarter of that picture
        }
        const bool small = !sheet && within;
        if (small) sheet = sheet_of(s, u0 & 224, v0 & 224, 32);
        if (!sheet && u0 == u1 && v0 == v1) sheet = ONE_TEXEL; // one colour, whatever the picture
        if (!sheet) return -1;
        if (quarter_thing(sheet) || sheet == ONE_TEXEL) return scenery_picture(s, sheet, u0, v0, u1, v1);
        if (sheet == LEAF || sheet == SIGN) {
            const float x = (float)(u0 & 32), y = (float)(v0 & 32);
            n = number(sheet == LEAF ? 20 : 21, 0, {x, y, 0}, {});
            if (n >= 0 && s_pictures.size() > had) {
                if (sheet == LEAF) paint_leaf({s_pictures.back(), 0, 0}); else paint_sign({s_pictures.back(), 0, 0});
                for (auto& figure : s_pictures.back().all) for (Dot& d : figure) { d.p.x += x; d.p.y += y; }
            }
            return n;
        }
        if (sheet == BASE) { // that of the woods and the plains: where the first test does not look
            s.u = u0 & 192; s.v = v0 & 192;
            Rgb cloth, band;
            team_of(texel(s, 5, 20), cloth, band);
            n = number(2, 0, cloth, band);
            if (n >= 0 && s_pictures.size() > had) paint_base({s_pictures.back(), 0, 0}, cloth, band);
            return n;
        }
        s.u = u0 & 192; s.v = v0 & 192;
        const int cx = small ? u0 & 32 : 0, cy = small ? v0 & 32 : 0; // its corner
        static const int WHERE[][4] = {{}, {4, 62, 4, 62}, {62, 62, 62, 62}, {62, 62, 62, 62}, {62, 2, 3, 34}, {1, 1, 60, 47}, {1, 1, 60, 60}, {1, 1, 60, 4}, {1, 1, 17, 58}, {1, 1, 1, 1}}; // the two colours, by sheet
        const Rgb game = texel(s, cx + WHERE[sheet][0], cy + WHERE[sheet][1]), other = texel(s, cx + WHERE[sheet][2], cy + WHERE[sheet][3]);
        const bool flash = small ? game.b > 200 : std::min({texel(s, 1, 1).r, texel(s, 40, 22).r, texel(s, 48, 14).r, game.b, other.b}) > 200; // hit: all white for a moment
        Paints p;
        const bool olive = is(game, 148, 189, 0); // drawn warmer than the grass
        auto softer = [](Rgb c) { return Rgb{c.r * 0.80f + 28, c.g * 0.80f + 28, c.b * 0.76f + 28}; };
        p.hull = olive ? Rgb{170, 174, 38} : softer(game);
        if (flash) p.hull = K_WHITE;
        p.panel = olive || flash || sheet < LAMPS ? Rgb{p.hull.r * 0.56f, p.hull.g * 0.62f, p.hull.b * 0.86f + 12} : softer(other);
        const auto rgb = [](int c) { return Rgb{(float)(c >> 16 & 255), (float)(c >> 8 & 255), (float)(c & 255)}; };
        if (own.hull >= 0 && !flash) {   // the second colour goes with the first where the picture shows none of its own
            p.hull = rgb(own.hull);
            if (olive || sheet < LAMPS) p.panel = by(p.hull, 0.6f);
        }
        if (own.panel >= 0 && !flash) p.panel = rgb(own.panel);
        const bool cockpit = sheet == LAMPS && (u0 & 63) == 15 && (u1 & 63) == 24 && (v0 & 63) == 39 && (v1 & 63) == 50;
        n = number(cockpit ? 396 : 8 + sheet + (cx ? 40 : 0) + (cy ? 80 : 0), flash, p.hull, p.panel);
        if (n >= 0 && s_pictures.size() > had) {
            Canvas g{s_pictures.back(), 0, 0};
            if (flash) g.rect(0, 0, small ? 32 : 64, small ? 32 : 64, K_WHITE);
            else if (cockpit) paint_cockpit(g, p);
            else if (sheet == ROLL) paint_roll(g, p);
            else if (sheet == HULL) paint_hull(g, p);
            else if (sheet == GUN) paint_gun(g, p);
            else if (sheet == LAMPS) paint_lamps(g, p);
            else if (sheet == FLIER) paint_flier(g, p);
            else if (sheet == STEALTH) paint_stealth(g, p);
            else if (sheet == MECH) paint_mech(g, p);
            else if (sheet == DOZER) paint_dozer(g, p);
            else paint_golf(g, p);
            if (cx || cy) for (auto& figure : s_pictures.back().all) for (Dot& d : figure) { d.p.x += (float)cx; d.p.y += (float)cy; }
        }
    }
    return n;
}

std::vector<std::vector<HdPoint>> hd_picture_shapes(int n) {
    std::vector<std::vector<HdPoint>> shapes;
    const auto whole = [](float colour) { return (u8)std::clamp(colour, 0.f, 255.f); };
    for (const std::vector<Dot>& figure : s_pictures[(size_t)n].all) {
        shapes.emplace_back();
        for (const Dot& corner : figure) shapes.back().push_back({corner.p.x, corner.p.y, whole(corner.c.r), whole(corner.c.g), whole(corner.c.b)});
    }
    return shapes;
}

// the shapes within three points of the picture (texels, from its own corner)
const HdPiece& hd_picture_piece(int n, const int (&uv)[3][2]) {
    static const HdPiece none;
    if (n < 0 || (size_t)n >= s_pictures.size()) return none;
    Picture& p = s_pictures[(size_t)n];
    HdPiece& o = p.pieces[{uv[0][0], uv[0][1], uv[1][0], uv[1][1], uv[2][0], uv[2][1]}];
    if (o.made) return o;
    o.made = true;
    static u32 pieces = 0;
    o.which = 4 * HD_PICTURE + pieces++; // behind the ground's, four for each square
    const float bx = (float)(uv[1][0] - uv[0][0]), by = (float)(uv[1][1] - uv[0][1]), cx = (float)(uv[2][0] - uv[0][0]), cy = (float)(uv[2][1] - uv[0][1]), det = bx * cy - by * cx;
    V3 t[3];
    for (int k = 0; k < 3; k++) t[k] = {uv[k][0] * 64 / 63.f, uv[k][1] * 64 / 63.f, 0};
    for (const auto& q : p.all) {
        const std::vector<Dot> c = cut(q, t);
        if (c.size() < 3) continue;
        auto put = [&](const Dot& v) {
            const float dx = v.p.x * 63 / 64.f - (float)uv[0][0], dy = v.p.y * 63 / 64.f - (float)uv[0][1];
            o.pts.push_back({(dx * cy - dy * cx) / det, (bx * dy - by * dx) / det, (u8)std::clamp(v.c.r, 0.f, 255.f), (u8)std::clamp(v.c.g, 0.f, 255.f), (u8)std::clamp(v.c.b, 0.f, 255.f)});
        };
        o.shapes.push_back({(u16)o.pts.size(), (u16)c.size()});
        for (const Dot& corner : c) put(corner);
    }
    return o;
}

float hd_picture_light(const HdVertex (&q)[3], int game) {
    if (!s_world || hd_src_park_now() || q[0].w <= 0 || q[1].w <= 0 || q[2].w <= 0) return 0.62f + 0.41f * smooth(0.f, 0.75f, ((float)game / 128 - 0.35f) / 0.65f);
    const V3 a = seen_at(q[0]);
    V3 n = unit(cross(seen_at(q[1]) - a, seen_at(q[2]) - a));
    if (dot(n, a) > 0) n = n * -1; // it is seen, so it is turned here
    return lit(n, 0.62f);
}

// the glow the game draws on a hat: the bodies drawn here have none
bool hd_model_glow(float x, float y, float size) {
    for (const Seen& s : s_sent) {
        if (s.buddy.part != HdBuddy::BODY) continue;
        double c[3];
        for (int r = 0; r < 3; r++) c[r] = s.m[r][0] * 290 + s.at[r];
        if (c[2] < 16) continue;
        const float k = (float)(s.h / c[2]);
        if (std::hypot((x - (s.ox + (float)c[0] * k * s.wide)) / s.wide, y - (s.oy + (float)c[1] * k)) < 200 * k && size < 200 * k) return true;
    }
    return false;
}

// the parts of a unit already drawn when its shade comes: they go over it again
std::vector<HdTurn> hd_model_over(const HdVertex (&q)[4], int view) {
    std::vector<int> o;
    float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
    for (const HdVertex& v : q) { x0 = std::min(x0, v.x); x1 = std::max(x1, v.x); y0 = std::min(y0, v.y); y1 = std::max(y1, v.y); }
    const float w = x1 - x0, h = y1 - y0;
    for (size_t i = 0; i < s_sent.size(); i++) {
        const Seen& s = s_sent[i];
        if (s.drawn != view || s.at[2] < 16) continue;
        const float x = (float)(s.ox + s.at[0] * s.h / s.at[2] * s.wide), y = (float)(s.oy + s.at[1] * s.h / s.at[2]);
        if (!(x > x0 - w * 0.3f && x < x1 + w * 0.3f && y > y0 - h && y < y1 + h * 0.3f)) continue;
        const int one = (int)i - hd_model_joined((int)i);
        if (o.empty() || o.back() != one) o.push_back(one);
    }
    std::stable_sort(o.begin(), o.end(), [](int a, int b) { return s_sent[(size_t)a].at[2] > s_sent[(size_t)b].at[2]; });
    std::vector<HdTurn> turns;
    std::unordered_set<int> done; // a buddy's all at once
    for (int i : o) {
        const int g = s_sent[(size_t)i].group;
        if (!g) turns.push_back({i, 0, HdPacket::WHOLE});
        else if (done.insert(g).second) for (const HdTurn& t : s_plan) if (s_sent[(size_t)t.which].group == g && std::find(o.begin(), o.end(), t.which) != o.end()) turns.push_back(t);
    }
    return turns;
}

// the shade under a unit or a crate, for the game's blot of 32 texels: the mock-up's soft round one, a little away from the light
int hd_model_group(int which) { return s_sent[(size_t)which].group; }

// The game places a unit's round shade (its "blot") on the screen by numbers of its own, so nothing says how far away it is.
// This works it out from the buddy the blot belongs to: the one it lies straight under. Each corner's w becomes its distance.
// False: no buddy is over it, or the view's camera is not known.
bool hd_model_shade_far(HdVertex (&corners)[4]) {
    if (!s_world) return false;
    const float UNIT = 1 / 4096.f;            // one of the game's units of length, in w's
    const float STANDING = 70 * UNIT;         // a standing buddy's body over its blot, as it sways: 45 to 91
    const float LOWEST = -70 * UNIT;          // it can seem under the blot, whose place is a rough one
    const float ASIDE = 120 * UNIT;           // how far beside the body's upright line the blot may be: a body leans, by 47 asleep
    const float UNDER_FEET = 0.99f;           // nearer than the ground (GROUND_BACK puts that farther away), farther than the feet
    const double NEAREST = 16;                // closer to the camera a part is not drawn
    HdVertex middle = corners[0];
    middle.x = (corners[0].x + corners[1].x + corners[2].x + corners[3].x) / 4;
    middle.y = (corners[0].y + corners[1].y + corners[2].y + corners[3].y) / 4;
    middle.w = 1;
    auto place_of = [&](const Seen& part) { // in the view
        HdVertex on_screen = middle;
        on_screen.x = (float)(part.ox + part.at[0] * part.h / part.at[2] * part.wide);
        on_screen.y = (float)(part.oy + part.at[1] * part.h / part.at[2]);
        on_screen.w = (float)part.at[2] * UNIT;
        return seen_at(on_screen);
    };
    // where the line from the camera through the blot's middle passes the upright line through a body
    const V3 ray = seen_at(middle), aside = unit(cross(ray, s_up)), across = cross(ray, aside);
    float best = 1e9f, level = 0; // level: how high the blot lies, from the camera
    int buddy = 0;
    for (const Seen& part : s_sent) {
        if (part.buddy.part != HdBuddy::BODY || part.at[2] < NEAREST) continue;
        const V3 body = place_of(part);
        const float over = dot(body, across) / dot(s_up, across), beside = std::fabs(dot(body, aside));
        const float unlike = std::fabs(over - STANDING) + beside;
        if (beside > ASIDE || over < LOWEST || unlike >= best) continue;
        best = unlike; // of several, the one whose place is most like a standing buddy's
        level = dot(body, s_up) - over;
        buddy = part.group;
    }
    if (best == 1e9f) return false;
    for (const Seen& part : s_sent) { // never over its feet
        const bool boot = part.buddy.part >= HdBuddy::BOOT && part.buddy.part <= HdBuddy::BOOT_FAR_LEFT;
        if (boot && part.group == buddy && part.at[2] >= NEAREST) level = std::min(level, dot(place_of(part), s_up));
    }
    for (HdVertex& corner : corners) { // on the level ground there
        corner.w = 1;
        corner.w = level / dot(seen_at(corner), s_up) * UNDER_FEET;
        if (!(corner.w > 0)) return false;
    }
    return true;
}

const std::vector<HdVertex>& hd_model_shade(const HdVertex (&q)[4]) {
    static std::vector<HdVertex> out;
    out.clear();
    const float SIZE = 0.60f; // from its middle, in sides of the game's blot
    HdVertex c[4] = {q[0], q[1], q[2], q[3]};
    if (s_world) {
        const V3 side = seen_at(q[1]) - seen_at(q[0]), off = unit(s_x * -LIGHT.x + s_z * -LIGHT.z) * (0.14f * SIZE * std::sqrt(dot(side, side)));
        for (HdVertex& v : c) {
            const V3 p = seen_at(v) + off;
            if (p.z <= 0) return out;
            v.x = s_eye.ox + p.x / p.z * s_eye.x; v.y = s_eye.oy + p.y / p.z * s_eye.y; v.w = p.z;
        }
    }
    auto at = [&](int ring, int k) {
        static const float FAR_[4] = {0, 0.16f, 0.62f, 1}, DARK[4] = {1, 1, 0.655f, 0};
        const float a = k * 0.2617994f, r = SIZE * FAR_[ring], u = 0.5f + r * std::cos(a), v = 0.5f + r * std::sin(a), f = DARK[ring];
        const float m[4] = {(1 - u) * (1 - v), u * (1 - v), (1 - u) * v, u * v};
        HdVertex o{};
        float x = 0, y = 0;
        for (int i = 0; i < 4; i++) { x += m[i] * c[i].x * c[i].w; y += m[i] * c[i].y * c[i].w; o.w += m[i] * c[i].w; }
        o.x = x / o.w; o.y = y / o.w;
        o.r = (u8)(52 * f); o.g = (u8)(58 * f); o.b = (u8)(40 * f); // taken away
        return o;
    };
    for (int k = 0; k < 24; k++) for (int i = 0; i < 3; i++) {
        const HdVertex a = at(i, k), b = at(i, k + 1), d = at(i + 1, k), e = at(i + 1, k + 1);
        for (const HdVertex& v : {a, d, e}) out.push_back(v);
        if (i) for (const HdVertex& v : {a, e, b}) out.push_back(v);
    }
    return out;
}
