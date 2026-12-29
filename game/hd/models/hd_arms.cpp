// hd_arms.cpp - trial of the HD look (TB_HD): weapons, packs, shots and the like as the port's own drawings, in place of the
// game's few textured faces.
//
// The drawings are in hd_arms.dat (tools/hd_arms.py packs it; TB_HD_ARMS names another) and in the shapes_*.dat beside it, the models
// of tools/shapes (tools/hd_shapes.py). Without them the game's own stay. Each one stands for a mesh
// of the game's, known by the hash of its data, and lies in that mesh's own axes: whatever the game does with the mesh, in a hand, on
// a back or turning on the ground, the drawing does too. The renderers have no depth buffer, so a drawing is a tree of planes: walked
// from where the camera is it gives the faces from far to near. The models of tools/hd_shapes.py have no tree: the graphics card's
// depth buffer sorts their faces, as those of a model with a picture (hd_textured.h), and without one the game's mesh stays.
#include "shared/files.h"
#include "hd_kept.h"
#include "hd_textured.h"
#include "game/hd/ground/hd_world.h"
#include "game/hd/buddies/hd_buddy.h"
#include "game/battle/vehicles/vehicle_set.h"
#include "game/battle/weapons/weapon_set.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <array>
#include <cstring>
#include <deque>
#include <functional>
#include <map>
#include <unordered_map>

namespace {

struct Rgb8 { u8 r, g, b; };
enum { HILL_BED, HILL_SIDE, HILL_TOP, HILL_LAID, HILL_MOUND, HILL_MOUNDS = 4 };
enum Paint : u8 { NOT_PAINTED, PAINT_HULL, PAINT_HULL_DARKER, PAINT_PANEL }; // which colour of a vehicle it is, for one in colours of its own (vehicle_set.h)
struct Look { u8 r, g, b, low, ink, team; Paint paint; }; // low: how light it is where it is turned away, of 255; team: 1 its cloth, 2 the darker one
struct Corner { float p[3], n[3], out[3]; }; // out: its way for the ink around the thing
struct Face { u8 look; bool turned; u16 n; u32 first; u32 seen = 0, ink = 0, halo = 0; }; // turned: against its node's plane; seen, ink, halo: where its triangles begin in Arm::order, as it is, grown, and grown more
struct Node { float n[3], d; int front, back; u32 first, faces; };
struct Arm {
    u32 hash = 0, at = 0; char tag[4] = {}; // of two things with one mesh: four letters of the name the loaded model keeps (is_of_name)
    bool halo = false;                      // a white line around the black one
    bool world = false;                     // a base of one world: a team's look has how much of its colour in `r`, the others take the surroundings' tone
    HdArm when = HdArm::AMID;
    float under[4] = {}, hood[4] = {};      // LAST: the plane of its underside, looking down; that between the seat and what is in front of it
    std::vector<Look> looks; std::vector<Corner> corners; std::vector<Face> faces; std::vector<Node> nodes; std::vector<u16> index;
    size_t laid = 0;                        // of a round one: from here on they lie on its top
    size_t collar = 0;                      // of a round one: the faces from here on go around what stands on it, the near half after that
    bool loose = false;                     // its faces are in no order, all in one node, and go around as their normals say
    bool round = false;                     // nothing of it is in front of another part of it: no tree, its faces lie in `order` as they are drawn
    std::vector<u8> part;                   // of a hill (hd_hill.h): each face's
    std::vector<int> mounds;
    std::vector<u8> foot;                   // 1 + the mound that this face lies around
    struct Mound { int which, n; std::array<std::array<float, 3>, 4> at; }; // a face of the game's that belongs to one of its mounds
    std::vector<Mound> mound;
    std::vector<HdArmDot> dots;
    std::map<u32, HdSolid> of_teams;        // of a loose one with a team's colour on it: the same in the colour of each team that was drawn, by 0xRRGGBB
    HdSolid solid; std::vector<u16> order;  // of the others, for the graphics card: made when it is first drawn. With a picture on it (HdSolid::picture) it is what is drawn, and the faces above say only about where the thing is
};
std::deque<Arm> s_arms; // what was drawn of one is kept for the in-between frames: they stay where they are as more come
std::unordered_multimap<u32, int> s_by_hash;

struct Reader {
    const std::vector<u8>& d; size_t at = 0; bool ok = true;
    template <class T> T get() { T v{}; if (at + sizeof(T) > d.size()) ok = false; else { memcpy(&v, &d[at], sizeof(T)); at += sizeof(T); } return v; }
};

bool read(Reader& r, Arm& a) {
    a.hash = r.get<u32>(); a.at = r.get<u16>();
    for (char& c : a.tag) c = r.get<char>();
    const u16 flags = r.get<u16>();
    a.halo = flags & 1; a.world = flags & 16; a.loose = flags & 32; a.when = flags & 2 ? HdArm::BELT : flags & 4 ? HdArm::LAST : flags & 8 ? HdArm::STUCK : HdArm::AMID;
    const int looks = r.get<u16>(), corners = r.get<u16>(), nodes = r.get<u16>();
    if (flags & 4) for (float (*p)[4] : {&a.under, &a.hood}) for (float& v : *p) v = r.get<float>();
    for (int i = 0; i < looks; i++) { Look l; l.r = r.get<u8>(); l.g = r.get<u8>(); l.b = r.get<u8>(); l.low = r.get<u8>(); l.ink = r.get<u8>(); l.team = l.ink >> 1 & 3; l.paint = (Paint)(l.ink >> 3 & 3); l.ink &= 1; a.looks.push_back(l); }
    for (int i = 0; i < corners; i++) {
        Corner c;
        for (float& v : c.p) v = r.get<s16>() / 16.f;
        for (float& v : c.n) v = r.get<s8>() / 127.f;
        for (float& v : c.out) v = r.get<s8>() / 64.f;
        a.corners.push_back(c);
    }
    for (int i = 0; i < nodes && r.ok; i++) {
        Node n;
        for (float& v : n.n) v = r.get<float>();
        n.d = r.get<float>();
        n.front = r.get<s16>(); n.back = r.get<s16>();
        n.faces = r.get<u16>(); r.get<u16>();
        n.first = (u32)a.faces.size();
        if (n.front >= nodes || n.back >= nodes || (n.front >= 0 && n.front <= i) || (n.back >= 0 && n.back <= i)) return false;
        for (u32 k = 0; k < n.faces && r.ok; k++) {
            const u8 look = r.get<u8>(), count = r.get<u8>();
            if ((look & 127) >= looks) return false;
            a.faces.push_back({(u8)(look & 127), (look & 128) != 0, count, (u32)a.index.size()});
            for (int j = 0; j < count; j++) { const u16 c = r.get<u16>(); if (c >= corners) return false; a.index.push_back(c); }
        }
        a.nodes.push_back(n);
    }
    return r.ok;
}

// An island of the story map, a ring of 16 sides in the game (ROT_DISK1): round, its edge too, iced in the world's colour, which runs
// down a caramel side. Its axis is the mesh's x, 256 thick and 1536 across from the middle.
const u32 ISLAND = 0xC26660ABu, ISLAND_FAR = 0xA3EFBD24u;
Arm island() {
    Arm a;
    a.hash = ISLAND; a.when = HdArm::FIRST; a.round = true;
    enum { TOP, PALE, DARK, SIDE, LOW, LINE, WALL, DEEP };
    a.looks = {{218, 218, 218, 150, 1, 1}, {255, 255, 255, 190, 1, 1}, {176, 176, 176, 150, 1, 1}, {214, 142, 62, 120, 1, 0}, {164, 94, 38, 120, 1, 0}, {92, 48, 22, 200, 1, 0}, {190, 122, 50, 150, 0, 0}, {128, 70, 28, 150, 0, 0}};
    const float TURN = 6.2831853f, HIGH = 256, WIDE = 1536;
    const int LOBES = 36, STEPS = 6, N = LOBES * STEPS;
    float turn[N + 1], drip[N + 1];
    for (int i = 0; i <= N; i++) {
        static const float LONG[6] = {118, 62, 92, 128, 70, 100};
        const float d = -std::cos(3.1415927f * (float)(i % STEPS) / STEPS); // closer together where it is steep
        turn[i] = TURN * ((float)(i / STEPS) + (d + 1) / 2) / LOBES;
        drip[i] = 158 - LONG[i / STEPS % 6] * std::sqrt(std::max(0.f, 1 - d * d));
    }
    // the side from below: height, distance from the middle; the way it faces is square to it
    const auto wide_at = [&](float h) { return h > 176 ? WIDE - 80 + 80 * std::sqrt(std::max(0.f, 1 - (h - 176) * (h - 176) / 6400)) : WIDE - 60 * (1 - h / 176) * (1 - h / 176); };
    const auto put = [&](float h, float r, float t, float up, float out) {
        const float c = std::cos(t), s = std::sin(t);
        a.corners.push_back({{h, r * c, r * s}, {up, out * c, out * s}, {h > 128 ? 0.9f : -0.9f, h > 250 && r < 1400 ? 0 : c, h > 250 && r < 1400 ? 0 : s}});
        return (u16)(a.corners.size() - 1);
    };
    const auto on_side = [&](float h, float t) {
        const float e = 1, w = wide_at(std::min(h + e, HIGH)) - wide_at(std::max(h - e, 0.f)), l = std::hypot(2 * e, w);
        return put(h, wide_at(h), t, h >= HIGH ? 1.f : -w / l, h >= HIGH ? 0.f : 2 * e / l);
    };
    const auto face = [&](int look, std::initializer_list<u16> c) {
        a.faces.push_back({(u8)look, false, (u16)c.size(), (u32)a.index.size()});
        a.index.insert(a.index.end(), c);
    };
    const auto band = [&](int look, const std::function<float(int)>& from, const std::function<float(int)>& to) {
        for (int i = 0; i < N; i++) if (to(i) > from(i) || to(i + 1) > from(i + 1)) face(look, {on_side(from(i), turn[i]), on_side(from(i + 1), turn[i + 1]), on_side(to(i + 1), turn[i + 1]), on_side(to(i), turn[i])});
    };
    const auto level = [](float h) { return [h](int) { return h; }; };
    const auto below = [&](float d) { return [&, d](int i) { return std::max(0.f, drip[i] - d); }; };
    // the hole the hill comes down into, its wall seen from within
    const float HOLE = 750;
    const auto wall = [&](int look, const std::function<float(int)>& from, const std::function<float(int)>& to) {
        const auto at = [&](float h, int i) { return put(h, HOLE, turn[i], 0, -1); };
        for (int i = 0; i < N; i++) face(look, {at(from(i), i), at(from(i + 1), i + 1), at(to(i + 1), i + 1), at(to(i), i)});
    };
    const auto icing = [&](int i) { return 120 + drip[i] * 0.5f; };
    wall(DEEP, level(0), level(40));
    wall(WALL, level(40), [&](int i) { return icing(i) - 14; });
    wall(LINE, [&](int i) { return icing(i) - 14; }, icing);
    wall(DARK, icing, level(HIGH));
    band(LOW, level(0), [&](int i) { return std::min(34.f, std::max(0.f, drip[i] - 14)); });
    band(SIDE, [&](int i) { return std::min(34.f, std::max(0.f, drip[i] - 14)); }, below(14));
    band(LINE, below(14), below(0));
    band(TOP, below(0), level(176));
    for (float h : {176.f, 204.f, 226.f, 242.f, 251.f}) band(h > 200 && h < 245 ? PALE : TOP, level(h), level(h < 200 ? 204.f : h < 210 ? 226.f : h < 230 ? 242.f : h < 245 ? 251.f : HIGH));
    // the top: rings from the edge to the middle, what lies on it drawn over it
    const auto ring = [&](int look, float r0, float r1) {
        for (int i = 0; i < N; i++) face(look, {put(HIGH, r0, turn[i], 1, 0), put(HIGH, r0, turn[i + 1], 1, 0), put(HIGH, r1, turn[i + 1], 1, 0), put(HIGH, r1, turn[i], 1, 0)});
    };
    ring(TOP, WIDE - 80, HOLE);
    a.laid = a.faces.size();
    // darker patches with round ends, the light on their edge
    const auto patch = [&](int look, float at, float half, float r, float w) {
        const int M = 12;
        std::vector<u16> in, out;
        for (int i = 0; i <= M; i++) { const float t = at + half * (2.f * (float)i / M - 1); out.push_back(put(HIGH, r + w, t, 1, 0)); in.push_back(put(HIGH, r - w, t, 1, 0)); }
        for (int i = 0; i < M; i++) face(look, {in[i], out[i], out[i + 1], in[i + 1]});
        for (float side : {-1.f, 1.f}) {
            const float t = at + side * half, cy = r * std::cos(t), cz = r * std::sin(t);
            a.faces.push_back({(u8)look, false, 13, (u32)a.index.size()});
            for (int k = 0; k <= 12; k++) {
                const float e = t + side * 3.1415927f * (float)k / 12, y = cy + w * std::cos(e), z = cz + w * std::sin(e);
                a.index.push_back(put(HIGH, std::hypot(y, z), std::atan2(z, y), 1, 0));
            }
        }
    };
    static const float PATCHES[][4] = {{0.35f, 0.30f, 1190, 120}, {1.55f, 0.16f, 1130, 90}, {2.45f, 0.34f, 1210, 110}, {3.75f, 0.20f, 1140, 100}, {4.75f, 0.30f, 1200, 118}, {5.72f, 0.10f, 1150, 80}};
    for (const auto& q : PATCHES) { patch(PALE, q[0], q[1], q[2], q[3] + 13); patch(DARK, q[0], q[1], q[2], q[3]); }
    // the collar: an edge of icing around the hill in its middle, whose foot has 16 sides, 768 from the middle
    a.collar = a.faces.size();
    static const float EDGE[][2] = {{0, 836}, {14, 834}, {30, 822}, {42, 802}, {46, 780}, {44, 760}, {34, 742}, {0, 734}}; // over the top, from the middle
    for (size_t k = 0; k + 1 < std::size(EDGE); k++) for (int i = 0; i < N; i++) {
        const auto at = [&](size_t e, int j) {
            const float *p = EDGE[e ? e - 1 : 0], *q = EDGE[std::min(e + 1, std::size(EDGE) - 1)], u = p[1] - q[1], o = q[0] - p[0], l = std::hypot(u, o);
            const u16 c = put(HIGH + EDGE[e][0], EDGE[e][1], turn[j], u / l, o / l);
            Corner& n = a.corners[c];
            n.out[0] = u / l; n.out[1] = o / l * std::cos(turn[j]); n.out[2] = o / l * std::sin(turn[j]);
            return c;
        };
        face(k == 2 || k == 3 ? PALE : TOP, {at(k, i), at(k, i + 1), at(k + 1, i + 1), at(k + 1, i)});
    }
    for (Corner& c : a.corners) for (float& v : c.out) v = std::clamp(v, -1.98f, 1.98f);
    return a;
}

#include "game/hd/ground/hd_hill.h"

// The drawings of one file, after those that are there; none of them when the file is not whole
void load_file(const std::string& path) {
    std::vector<u8> d;
    if (FILE* f = fopen(path.c_str(), "rb")) {
        u8 b[65536];
        for (size_t n; (n = fread(b, 1, sizeof b, f)) > 0;) d.insert(d.end(), b, b + n);
        fclose(f);
    }
    const size_t had = s_arms.size();
    Reader r{d};
    const u32 magic = r.get<u32>(), count = r.get<u32>();
    bool ok = r.ok && magic == 0x41484254u; // TBHA
    for (u32 i = 0; i < count && ok; i++) { s_arms.emplace_back(); ok = read(r, s_arms.back()); }
    if (!ok) { plog("hd arms: %s is not a file of drawings\n", path.c_str()); s_arms.resize(had); }
}

void load() {
    const char* named = getenv("TB_HD_ARMS"); // another file of drawings than the HD folder's own
    load_file(named && *named ? std::string(named) : hd_file("hd_arms.dat"));
    const std::string arms = hd_file("hd_arms.dat"), folder = arms.substr(0, arms.size() - strlen("/hd_arms.dat"));
    for (const std::string& name : list_files(folder, ".dat")) if (name.rfind("shapes_", 0) == 0) load_file(folder + PATH_SEP + name);
    if (s_arms.empty()) return;
    const char* one = getenv("TB_HD_ONE_BASE"); // 1: the one tower in every world
    const bool one_base = one && *one == '1';
    for (Arm& a : s_arms) if (a.world) for (Look& l : a.looks) if (!l.team) hd_env_tone(l.r, l.g, l.b, 0.5f); // the scenery's share
    for (size_t i = 0; i < s_arms.size(); i++) if (!one_base || !s_arms[i].world) s_by_hash.insert({s_arms[i].hash, (int)i});
    plog("hd arms: %d drawings\n", (int)s_arms.size());
    for (u32 h : {ISLAND, ISLAND_FAR}) s_by_hash.insert({h, (int)s_arms.size()});
    s_arms.push_back(island());
}

// Its corners in every look they are drawn in, once each, and its faces' triangles out of them
void make_solid(Arm& a) {
    std::unordered_map<u32, u16> had; // corner, look, kind
    auto corner = [&](u16 c, u8 look, int kind) {
        const auto [at, fresh] = had.insert({(u32)c | (u32)(kind == SOLID_INK || kind == SOLID_HALO ? 0 : look) << 16 | (u32)kind << 24, (u16)a.solid.points.size()});
        if (fresh) {
            const Corner& q = a.corners[c];
            const Look& l = a.looks[look];
            const u8 own[3] = {l.r, l.g, l.b}, share[3] = {l.r, l.r, l.r}, all[3] = {255, 255, 255}, black[3] = {14, 13, 13}, white[3] = {250, 250, 250};
            a.solid.points.push_back(solid_point(q.p, q.n, q.out, kind == SOLID_INK ? black : kind == SOLID_HALO ? white : kind == SOLID_OWN ? own : a.world || a.round ? share : all, l.low / 255.f, kind));
        }
        return at->second;
    };
    auto fan = [&](const Face& f, int kind) {
        const u32 from = (u32)a.order.size();
        for (u32 k = 2; k < f.n; k++) for (u32 j : {0u, k - 1, k}) a.order.push_back(corner(a.index[f.first + j], f.look, kind));
        return from;
    };
    for (Face& f : a.faces) {
        const Look& l = a.looks[f.look];
        f.seen = fan(f, l.team ? SOLID_CLOTH + std::min<int>(l.team, 2) - 1 : SOLID_OWN);
        if (l.ink) { f.ink = fan(f, SOLID_INK); if (a.halo) f.halo = fan(f, SOLID_HALO); }
    }
    a.solid.done();
}

const u32 NO_TEAM = 0xFFFFFF;                // as HdArmView::team says it: the drawing's own colour stays

// The same of a loose one, as a model with a picture on it: a row of its colours, and every face lies on the dot of its own.
// cloth: its team's colour, 0xRRGGBB, or NO_TEAM
HdSolid loose_solid(const Arm& a, u32 cloth) {
    HdSolid solid;
    auto colours = std::make_shared<HdPicture>();
    colours->w = (int)a.looks.size();
    colours->h = 1;
    for (const Look& l : a.looks) {
        const u32 own = (u32)l.r << 16 | (u32)l.g << 8 | l.b, shown = l.team && cloth != NO_TEAM ? cloth : own;
        const float part = l.team == 2 && cloth != NO_TEAM ? 0.64f : 1; // the darker one: how much of the cloth's it keeps
        const auto of = [&](u32 by) { return (u32)((float)(shown >> by & 255) * part); };
        colours->rgba.push_back(0xFF000000u | of(0) << 16 | of(8) << 8 | of(16));
    }
    const u8 BLACK[3] = {14, 13, 13};
    const auto fans = [&](const std::function<u32(const Face&, u16)>& point) {
        for (const Face& f : a.faces) {
            if (point(f, a.index[f.first]) == ~0u) continue;
            for (u32 k = 2; k < f.n; k++) for (u32 j : {0u, k - 1, k}) solid.order.push_back(point(f, a.index[f.first + j]));
        }
    };
    std::vector<u32> line(a.corners.size(), ~0u);
    fans([&](const Face& f, u16 c) {
        if (!a.looks[f.look].ink) return ~0u;
        if (line[c] == ~0u) {
            line[c] = (u32)solid.points.size();
            solid.points.push_back(solid_point(a.corners[c].p, a.corners[c].n, a.corners[c].out, BLACK, 1, SOLID_INK));
        }
        return line[c];
    });
    solid.outline = (u32)solid.order.size();
    std::unordered_map<u32, u32> had;            // by the corner and the look
    fans([&](const Face& f, u16 c) {
        const auto [at, fresh] = had.insert({(u32)c << 8 | f.look, (u32)solid.points.size()});
        const s16 dot[2] = {(s16)(32767 * (2 * f.look + 1) / (2 * colours->w)), 16383};
        if (fresh) solid.points.push_back(solid_textured_point(a.corners[c].p, a.corners[c].n, dot, a.looks[f.look].low, 1));
        return at->second;
    });
    solid.versions.push_back({0, solid.outline, solid.outline, (u32)solid.order.size() - solid.outline, 0});
    solid.picture = std::move(colours);
    solid.done();
    return solid;
}

const HdSolid& loose_solid_of_team(Arm& a, const float (&team)[3]) {
    const bool has_cloth = std::any_of(a.looks.begin(), a.looks.end(), [](const Look& l) { return l.team != 0; });
    const u32 cloth = has_cloth ? (u32)team[0] << 16 | (u32)team[1] << 8 | (u32)team[2] : NO_TEAM;
    const auto [made, fresh] = a.of_teams.try_emplace(cloth);
    if (fresh) made->second = loose_solid(a, cloth);
    return made->second;
}

// Convex pieces of another drawing, in this one's own axes: a tree's planes cut them.
struct Bits {
    struct Dot { double p[3]; HdVertex v; };
    struct Bit { u32 first, n; };
    const HdArmView& v;
    double back[3][3]; // from the camera's axes to the mesh's
    bool ok;
    std::vector<Dot> dots;
    explicit Bits(const HdArmView& view) : v(view) {
        const double (&m)[3][3] = v.m;
        const double det = m[0][0] * (m[1][1] * m[2][2] - m[1][2] * m[2][1]) - m[0][1] * (m[1][0] * m[2][2] - m[1][2] * m[2][0]) + m[0][2] * (m[1][0] * m[2][1] - m[1][1] * m[2][0]);
        ok = std::fabs(det) > 1e-9;
        for (int r = 0; r < 3 && ok; r++) for (int c = 0; c < 3; c++) {
            const int a = (c + 1) % 3, b = (c + 2) % 3, d = (r + 1) % 3, e = (r + 2) % 3;
            back[r][c] = (m[a][d] * m[b][e] - m[a][e] * m[b][d]) / det;
        }
    }
    std::vector<Bit> take(const std::vector<HdVertex>& tris) {
        std::vector<Bit> o;
        for (size_t i = 0; i < tris.size(); i++) {
            const HdVertex& q = tris[i];
            const double z = q.w * 4096.0, c[3] = {(q.x - v.ox) * z / (v.h * v.wide) - v.at[0], (q.y - v.oy) * z / v.h - v.at[1], z - v.at[2]};
            Dot d{{}, q};
            for (int r = 0; r < 3; r++) d.p[r] = back[r][0] * c[0] + back[r][1] * c[1] + back[r][2] * c[2];
            if (i % 3 == 0) o.push_back({(u32)dots.size(), 3});
            dots.push_back(d);
        }
        return o;
    }
    void cut(const float (&n)[3], float d, const std::vector<Bit>& all, bool even, std::vector<Bit>& front, std::vector<Bit>& back_) { // even: one in the plane is in front
        for (const Bit& b : all) {
            double s[24], lo = 0, hi = 0;
            if (b.n > 24) continue;
            for (u32 i = 0; i < b.n; i++) { const double (&p)[3] = dots[b.first + i].p; s[i] = n[0] * p[0] + n[1] * p[1] + n[2] * p[2] - d; lo = std::min(lo, s[i]); hi = std::max(hi, s[i]); }
            const double E = 0.25;
            if (lo >= -E && hi <= E) { (even ? front : back_).push_back(b); continue; }
            if (lo >= -E) { front.push_back(b); continue; }
            if (hi <= E) { back_.push_back(b); continue; }
            for (int side = 0; side < 2; side++) {
                const u32 first = (u32)dots.size();
                for (u32 i = 0; i < b.n; i++) {
                    const u32 j = (i + 1) % b.n;
                    const Dot p = dots[b.first + i], q = dots[b.first + j];
                    if (side ? s[i] <= 0 : s[i] >= 0) dots.push_back(p);
                    if ((s[i] < 0 && s[j] > 0) || (s[i] > 0 && s[j] < 0)) {
                        const double t = s[i] / (s[i] - s[j]);
                        Dot o = p;
                        double c[3];
                        for (int k = 0; k < 3; k++) o.p[k] += (q.p[k] - p.p[k]) * t;
                        for (int k = 0; k < 3; k++) c[k] = v.m[k][0] * o.p[0] + v.m[k][1] * o.p[1] + v.m[k][2] * o.p[2] + v.at[k];
                        o.v.x = (float)(v.ox + c[0] * v.h / c[2] * v.wide); o.v.y = (float)(v.oy + c[1] * v.h / c[2]); o.v.w = (float)(c[2] / 4096);
                        auto mix = [&](u8 x, u8 y) { return (u8)(x + (y - x) * t + 0.5); };
                        o.v.r = mix(p.v.r, q.v.r); o.v.g = mix(p.v.g, q.v.g); o.v.b = mix(p.v.b, q.v.b);
                        dots.push_back(o);
                    }
                }
                const u32 k = (u32)dots.size() - first;
                if (k > 2) (side ? back_ : front).push_back({first, k});
            }
        }
    }
    void give(const std::vector<Bit>& bits, std::vector<HdVertex>& out) const {
        for (const Bit& b : bits) for (u32 k = 2; k < b.n; k++) for (u32 j : {0u, k - 1, k}) out.push_back(dots[b.first + j].v);
    }
};

// Whether the model this mesh is of has the drawing's four letters in its name. They stand `at` - 2 bytes before the mesh
// in the model the game loaded; in the disc's file, which the level editor reads, some words nearer.
bool is_of_name(u32 mesh, const Arm& a) {
    for (int back = (int)a.at - 2; back >= 4; back -= 4) {
        u32 k = 0;
        while (k < 4 && (char)mem_read8(mesh - (u32)back + k) == a.tag[k]) k++;
        if (k == 4) return true;
    }
    return false;
}

} // namespace

int hd_arm_of(u32 hash, u32 mesh) {
    static const bool once = (load(), true);
    (void)once;
    if (const HillLook* h = hill_look(hash); h && !s_by_hash.count(hash)) { s_by_hash.insert({hash, (int)s_arms.size()}); s_arms.push_back(hill(*h, mesh)); }
    const auto r = s_by_hash.equal_range(hash);
    int first = -1, plain = -1;
    for (auto i = r.first; i != r.second; ++i) {
        const Arm& a = s_arms[(size_t)i->second];
        if (a.loose && !g_renderer->hd_textured()) continue;
        if (!a.at) { plain = i->second; continue; }
        if (is_of_name(mesh, a)) return i->second;
        if (!a.loose) first = i->second;           // a loose one is for the model it names, and for no other
    }
    return plain >= 0 ? plain : first;
}

// The drawing as the battle's weapon set has it for the weapon this mesh is of (weapon_set_look): the set's own in its
// place, where it brings one for this mesh, and in the set's colours. A copy, made once for each such look. A team's
// colours stay the team's. A drawing of a set comes from another player's machine online: read() checks all of it.
static bool hd_arm_textured_as(Arm& a, const WeaponModel& model) { // false: that is not a model, `a` stays as it is
    HdSolid solid;
    std::string why;
    if (!hd_textured_read(model.record, solid, why)) {
        plog("hd arms: the weapon set's textured model for mesh %08X: %s\n", a.hash, why.c_str());
        return false;
    }
    a.solid = std::move(solid);
    return true;
}
// The port's own model in the colours of a new vehicle; -1: it has none for that mesh, or it stays as it is
static int hd_arm_in_colours(u32 hash, const VehicleLook& look) {
    static std::map<std::array<int, 3>, int> s_made;   // by the model and the two colours
    const int ports = look.hull < 0 && look.panel < 0 ? -1 : hd_arm_of(hash, 0);
    if (ports < 0 || !s_arms[(size_t)ports].loose) return -1;
    const auto [made, fresh] = s_made.insert({{ports, look.hull, look.panel}, -1});
    if (!fresh) return made->second;
    Arm a = s_arms[(size_t)ports];
    a.solid = {};
    a.of_teams.clear();
    for (Look& l : a.looks) {
        const int to = l.paint == PAINT_PANEL ? look.panel : l.paint == NOT_PAINTED ? -1 : look.hull;
        if (to < 0) continue;
        const float share = l.paint == PAINT_HULL_DARKER ? 0.76f : 1.f;
        l.r = (u8)((float)(to >> 16 & 255) * share); l.g = (u8)((float)(to >> 8 & 255) * share); l.b = (u8)((float)(to & 255) * share);
    }
    s_arms.push_back(std::move(a));
    return made->second = (int)s_arms.size() - 1;
}

// What a new vehicle has for this mesh of its parts: a model of the set's, or else the port's in the vehicle's own colours. Where
// it is neither, or cannot be drawn, the part stays as the vehicle it is like has it.
int hd_arm_of_vehicle(u32 hash, u32 object) {
    static std::unordered_map<u64, int> s_made;   // by the model and the mesh; -1: it is not a model
    const VehicleLook* look = vehicle_look(object);
    if (!look || !g_renderer->hd_textured()) return -1;
    const auto own = look->textured.find(hash);
    if (own == look->textured.end()) return hd_arm_in_colours(hash, *look);
    const u64 key = (own->second.key ^ hash) * 1099511628211ull;
    if (const auto had = s_made.find(key); had != s_made.end()) return had->second;
    Arm part;
    part.hash = hash;
    const bool good = hd_arm_textured_as(part, own->second);
    const int which = good ? (int)s_arms.size() : -1;
    if (good) s_arms.push_back(std::move(part));
    s_made[key] = which;
    return which;
}
bool hd_arm_textured(int which) { return s_arms[(size_t)which].loose || s_arms[(size_t)which].solid.picture; }

int hd_arm_painted(int which, u32 mesh, u32 object, u32 hash, int fired_by) {
    static std::unordered_map<u64, int> s_painted;
    if (which >= 0 && s_arms[(size_t)which].world) return which;
    const int held = hd_buddy_weapon(object);
    const WeaponLook* look = held < 0 && fired_by >= 0 ? weapon_set_look_of(fired_by) : weapon_set_look(mesh, held);
    if (!look) return which;
    // A mesh the port has no drawing for is a shot in flight, which the effects draw (hd_effect.cpp): only a drawing of
    // the set's own for that mesh takes its place, there is nothing to colour.
    Arm none;
    none.hash = hash;
    const Arm& ports = which >= 0 ? s_arms[(size_t)which] : none;
    const auto own = look->models.find(ports.hash);
    // a turret's body and barrel go through one another: they are cut there on the processor, which cannot draw a picture
    const bool alone = ports.when == HdArm::AMID || ports.when == HdArm::BELT;
    const auto textured = alone && g_renderer->hd_textured() ? look->textured.find(ports.hash) : look->textured.end();
    u64 key = which >= 0 ? 14695981039346656037ull ^ (u64)which : (14695981039346656037ull ^ hash) * 1099511628211ull ^ 0x8000000000000000ull;
    if (textured != look->textured.end()) key = (key ^ textured->second.key) * 1099511628211ull;
    for (const auto& [from, to] : look->colors) key = ((key ^ from) * 1099511628211ull ^ to) * 1099511628211ull;
    if (own != look->models.end()) key = (key ^ own->second.key) * 1099511628211ull;
    if (const auto had = s_painted.find(key); had != s_painted.end()) return had->second;
    if (s_painted.size() >= 1024) return which;   // more looks than any battle has: the drawing as it is
    Arm a = ports;
    a.solid = {};
    a.order.clear();
    bool any = textured != look->textured.end() && hd_arm_textured_as(a, textured->second);
    if (!any && own != look->models.end()) {
        const std::vector<u8>& record = own->second.record;
        Reader r{record};
        Arm mine;
        const u16 flags = record.size() > 11 ? (u16)(record[10] | record[11] << 8) : 0xFFFF;
        if (!(flags & ~1) && read(r, mine) && r.at == record.size() && !mine.nodes.empty() && !mine.faces.empty()) {
            a.halo = mine.halo;
            a.looks = std::move(mine.looks); a.corners = std::move(mine.corners); a.faces = std::move(mine.faces);
            a.nodes = std::move(mine.nodes); a.index = std::move(mine.index);
            any = true;
        } else plog("hd arms: the weapon set's drawing for mesh %08X is not one: the port's own stays\n", a.hash);
    }
    for (Look& l : a.looks) {
        if (l.team) continue;
        for (const auto& [from, to] : look->colors) if (from == ((u32)l.r << 16 | (u32)l.g << 8 | l.b)) {
            l.r = (u8)(to >> 16); l.g = (u8)(to >> 8); l.b = (u8)to;
            any = true;
            break;
        }
    }
    const int painted = any ? (int)s_arms.size() : which;
    if (any) s_arms.push_back(std::move(a));
    s_painted.insert({key, painted});
    return painted;
}

bool hd_hill_own(int which, int u0, int v0, int u1, int v1) { const HillLook* h = hill_look(s_arms[(size_t)which].hash); return h && hill_own(*h, u0, v0, u1, v1); }
bool hd_hill_low(int which) { return hill_look(s_arms[(size_t)which].hash)->hash == 0x68626BB2u; }
int hd_hill_mounds(int which, const std::function<bool(int, const std::array<std::array<float, 3>, 4>&)>& is, int only) {
    for (const Arm::Mound& m : s_arms[(size_t)which].mound) if ((only < 0 || m.which == only) && is(m.n, m.at)) return m.which;
    return -1;
}
bool hd_arm_loose(int which) { return s_arms[(size_t)which].loose; }
bool hd_arm_world(int which) { return s_arms[(size_t)which].world; }
HdArm hd_arm_when(int which) { return s_arms[(size_t)which].when; }

void hd_arm_under(int which, const HdArmView& v, std::vector<HdVertex>& tris, std::vector<HdVertex>& under) {
    const float (&u)[4] = s_arms[(size_t)which].under;
    Bits bits(v);
    if (!bits.ok) return;
    std::vector<Bits::Bit> below, above;
    bits.cut({u[0], u[1], u[2]}, u[3], bits.take(tris), false, below, above);
    tris.clear();
    bits.give(below, under); bits.give(above, tris);
}

bool hd_arm_hood(int which, const HdArmView& v, std::vector<HdVertex>& tris) {
    const float (&u)[4] = s_arms[(size_t)which].hood;
    Bits bits(v);
    std::vector<Bits::Bit> ahead, behind;
    if (bits.ok && u[0] * v.eye[0] + u[1] * v.eye[1] + u[2] * v.eye[2] > u[3]) bits.cut({u[0], u[1], u[2]}, u[3], bits.take(tris), false, ahead, behind);
    tris.clear();
    bits.give(ahead, tris);
    return !tris.empty();
}

const std::vector<HdArmDot>& hd_arm_dots(int which) {
    Arm& a = s_arms[(size_t)which];
    if (!a.dots.empty()) return a.dots;
    float all = 0;
    for (int pass = 0; pass < 2; pass++) for (const Face& f : a.faces) for (u32 k = 2; k < f.n; k++) {
        const Corner& c = a.corners[a.index[f.first]];
        const float *p = c.p, *q = a.corners[a.index[f.first + k - 1]].p, *r = a.corners[a.index[f.first + k]].p;
        const float u[3] = {q[0] - p[0], q[1] - p[1], q[2] - p[2]}, w[3] = {r[0] - p[0], r[1] - p[1], r[2] - p[2]};
        float n[3] = {u[1] * w[2] - u[2] * w[1], u[2] * w[0] - u[0] * w[2], u[0] * w[1] - u[1] * w[0]};
        const float twice = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
        if (!pass) { all += twice; continue; }
        if (twice <= 0) continue;
        const float way = n[0] * c.n[0] + n[1] * c.n[1] + n[2] * c.n[2] < 0 ? -1 / twice : 1 / twice;
        const int many = std::max(1, (int)(twice / all * 300 + .5f));
        for (int i = 0; i < many; i++) {
            float s = std::fmod(.5f + .7548777f * (float)i, 1.f), t = std::fmod(.5f + .5698403f * (float)i, 1.f); // evenly over the triangle
            if (many == 1) s = t = 1 / 3.f; else if (s + t > 1) { s = 1 - s; t = 1 - t; }
            a.dots.push_back({{p[0] + s * u[0] + t * w[0], p[1] + s * u[1] + t * w[1], p[2] + s * u[2] + t * w[2]}, {n[0] * way, n[1] * way, n[2] * way}, twice / 2 / (float)many});
        }
    }
    return a.dots;
}
double hd_arm_up(int which, const double (&at)[3]) { const float (&u)[4] = s_arms[(size_t)which].under; return -(u[0] * at[0] + u[1] * at[1] + u[2] * at[2]); }

bool hd_arm_draw(int which, const HdArmView& v, HdShown& out, const std::vector<HdVertex>* stuck) {
    Arm& a = s_arms[(size_t)which];
    HdBodySeen seen = {};
    for (int r = 0; r < 3; r++) {
        const double len = std::sqrt(v.m[r][0] * v.m[r][0] + v.m[r][1] * v.m[r][1] + v.m[r][2] * v.m[r][2]);
        if (len <= 0) return false;
        for (int c = 0; c < 3; c++) seen.m[r][c] = (float)v.m[r][c];
        seen.m[r][3] = (float)v.at[r];
        seen.row[r] = (float)(1 / len);
        seen.light[r] = v.light[r];
        for (int k = 0; k < 2; k++) seen.cloth[k][r] = v.team[k][r];
    }
    const bool halo = a.halo && v.ink > 0;
    seen.row[3] = std::max(v.ink * seen.row[2], 0.f);
    seen.eye[0] = halo ? seen.row[3] * 2.3f : 0;
    seen.eye[3] = v.cold && !v.flash ? .46f : 0;       // as pale as a Buddy (hd_buddy.cpp)
    seen.light[3] = v.flash;
    seen.screen[0] = v.ox; seen.screen[1] = v.oy; seen.screen[2] = v.h; seen.screen[3] = v.wide;
    const HdSolid& pictured = a.loose ? loose_solid_of_team(a, v.team[0]) : a.solid;
    if (pictured.picture) {
        // of a belt, drawn in two halves with the body between them, the far one is all of it: the body hides behind what is nearer
        if (v.turn != HdPacket::NEAR_SIDE) hd_textured_show(pictured, seen, out);
        return true;
    }
    if (a.solid.points.empty()) make_solid(a);
    if (!hd_solid_ahead(a.solid, seen)) return false;
    const u32 how = (u32)out.seen.size();
    out.seen.push_back(seen);
    out.begin(&a.solid, how);
    auto put = [&](const Face& f, u32 from) { out.order.insert(out.order.end(), a.order.begin() + from, a.order.begin() + from + (u32)std::max(f.n - 2, 0) * 3); };
    auto left_out = [&](const Face& f) { // of a belt, drawn in two halves: the other half
        if (v.turn == HdPacket::WHOLE) return false;
        double near_ = 0; // cut upright through the body, which stands along the mesh's x
        for (u32 k = 0; k < f.n; k++) { const float* p = a.corners[a.index[f.first + k]].p; near_ += p[1] * v.eye[1] + p[2] * v.eye[2]; }
        return (near_ < 0) != (v.turn == HdPacket::FAR_SIDE);
    };
    auto before = [&](const Node& n) { return n.n[0] * v.eye[0] + n.n[1] * v.eye[1] + n.n[2] * v.eye[2] > n.d; }; // the camera is on the side the plane looks to
    if (!a.part.empty()) {
        hill_draw(a, v, [&](const Face& f, bool ink) { put(f, ink ? f.ink : f.seen); });
        out.end();
        return true;
    }
    if (a.round) {
        const double out_ = std::hypot(v.eye[1], v.eye[2]);
        for (int part = 0; part < 2; part++) for (int pass = 0; pass < 2; pass++) for (size_t i = part ? a.collar : 0; i < (part ? a.faces.size() : a.collar); i++) {
            const Face& f = a.faces[i];
            if (part && v.turn == HdPacket::NEAR_OPEN && (i - a.collar) * 7 >= (a.faces.size() - a.collar) * 4) continue; // inside the hill's wall
            if (!part && (v.turn == HdPacket::NEAR_SIDE || v.turn == HdPacket::COLLAR)) continue; // COLLAR: all of it, over the hill's edge
            const float *p = a.corners[a.index[f.first]].p, *q = a.corners[a.index[f.first + 1]].p, *r = a.corners[a.index[f.first + 2]].p;
            // drawn again over the hill: the near half, and what lies across its end
            if ((v.turn == HdPacket::NEAR_SIDE || v.turn == HdPacket::NEAR_OPEN) && p[1] * v.eye[1] + p[2] * v.eye[2] < (!part && i >= a.laid ? -150 * out_ : v.turn == HdPacket::NEAR_OPEN ? 768.0 * 768 : 0)) continue; // near: before the hill's outline
            const double u[3] = {q[0] - p[0], q[1] - p[1], q[2] - p[2]}, w[3] = {r[0] - p[0], r[1] - p[1], r[2] - p[2]};
            const double n[3] = {u[1] * w[2] - u[2] * w[1], u[2] * w[0] - u[0] * w[2], u[0] * w[1] - u[1] * w[0]};
            const float* m = a.corners[a.index[f.first]].n;
            double toward = 0, way = 0;
            for (int k = 0; k < 3; k++) toward += n[k] * (v.eye[k] - p[k]), way += n[k] * m[k];
            const bool seen_ = (toward > 0) == (way > 0);
            if (seen_ != (pass == 1)) continue;
            if (seen_) put(f, f.seen); else if (v.ink > 0 && a.looks[f.look].ink) put(f, f.ink);
        }
        out.end();
        return true;
    }
    if (halo) for (const Node& n : a.nodes) {
        const bool front = before(n);
        for (u32 k = 0; k < n.faces; k++) { const Face& f = a.faces[n.first + k]; if (a.looks[f.look].ink && front == f.turned && !left_out(f)) put(f, f.halo); }
    }
    struct Step { int node; bool own; std::vector<Bits::Bit> bits; }; // own: its far side is done; bits: what is stuck in there
    static std::vector<Step> todo;
    Bits bits(v);
    if (stuck) bits.dots.reserve(stuck->size() * 2);
    todo.clear();
    todo.push_back({0, false, stuck && bits.ok ? bits.take(*stuck) : std::vector<Bits::Bit>()});
    while (!todo.empty()) {
        const Step step = std::move(todo.back());
        const int i = step.node;
        const bool own = step.own;
        todo.pop_back();
        if (i < 0) {
            out.begin(nullptr, 0);
            bits.give(step.bits, out.v);
            out.begin(&a.solid, how);
            continue;
        }
        const Node& n = a.nodes[(size_t)i];
        const bool front = before(n);
        if (!own) {
            const int near_ = front ? n.front : n.back, far_ = front ? n.back : n.front;
            std::vector<Bits::Bit> ahead, behind;
            if (!step.bits.empty()) bits.cut(n.n, n.d, step.bits, front, front ? ahead : behind, front ? behind : ahead);
            if (near_ >= 0 || !ahead.empty()) todo.push_back({near_, false, std::move(ahead)});
            todo.push_back({i, true, {}});
            if (far_ >= 0 || !behind.empty()) todo.push_back({far_, false, std::move(behind)});
            continue;
        }
        for (int pass = 0; pass < 2; pass++) for (u32 k = 0; k < n.faces; k++) { // turned away: the line around it, by its far side grown
            const Face& f = a.faces[n.first + k];
            const bool seen_ = front != f.turned;
            if (seen_ != (pass == 1) || left_out(f)) continue;
            if (seen_) put(f, f.seen); else if (a.looks[f.look].ink && v.ink > 0) put(f, f.ink);
        }
    }
    out.end();
    return true;
}
