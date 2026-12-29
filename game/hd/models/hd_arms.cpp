// hd_arms.cpp - trial of the HD look (TB_HD): weapons, packs, shots and the like as the port's own drawings, in place of the
// game's few textured faces.
//
// The drawings are in hd_arms.dat (tools/hd_arms.py packs it; TB_HD_ARMS names another) and in the shapes_*.dat beside it, the models
// of tools/shapes (tools/hd_shapes.py). Each one stands for a mesh
// of the game's, known by the number of its shape (converter/measures.h), and lies in that mesh's own axes: whatever the game does with the mesh, in a hand, on
// a back or turning on the ground, the drawing does too. The renderers have no depth buffer, so a drawing is a tree of planes: walked
// from where the camera is it gives the faces from far to near. The models of tools/hd_shapes.py have no tree: the graphics card's
// depth buffer sorts their faces, as those of a model with a picture (hd_textured.h), and without one nothing is drawn.
#include "shared/files.h"
#include "hd_kept.h"
#include "hd_textured.h"
#include "game/hd/ground/hd_world.h"
#include "game/hd/buddies/hd_buddy.h"
#include "game/battle/memory/game_records.h"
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
#include <set>
#include <unordered_map>

namespace {

struct Rgb8 { u8 r, g, b; };
enum Paint : u8 { NOT_PAINTED, PAINT_HULL, PAINT_HULL_DARKER, PAINT_PANEL }; // which colour of a vehicle it is, for one in colours of its own (vehicle_set.h)
struct Look { u8 r, g, b, low, ink, team; Paint paint; }; // low: how light it is where it is turned away, of 255; team: 1 its cloth, 2 the darker one
struct Corner { float p[3], n[3], out[3]; }; // out: its way for the ink around the thing
struct Face { u8 look; bool turned; u16 n; u32 first; u32 seen = 0, ink = 0, halo = 0; }; // turned: against its node's plane; seen, ink, halo: where its triangles begin in Arm::order, as it is, grown, and grown more
struct Node { float n[3], d; int front, back; u32 first, faces; };
// The last faces of a drawing many times over, one after the other on a way that closes: the pads of a track. They go along it in steps
struct Row {
    struct Place { float turn[3][3], move[3]; };
    u32 faces = 0;                          // so many of the last ones
    float length = 0;                       // of the way from one time to the next
    std::vector<std::vector<Place>> steps;  // for each step on that way, where the faces are: once for each time

    size_t step_after(double gone) const {
        if (steps.empty()) return 0;
        const double times = gone / length;
        return std::min((size_t)((times - std::floor(times)) * (double)steps.size()), steps.size() - 1);
    }
};
struct Arm {
    u32 hash = 0, at = 0; char tag[4] = {}; // of two things with one mesh: four letters of the model's name (is_of_name)
    bool halo = false;                      // a white line around the black one
    bool world = false;                     // a base of one world: a team's look has how much of its colour in `r`, the others take the surroundings' tone
    HdArm when = HdArm::AMID;
    std::vector<Look> looks; std::vector<Corner> corners; std::vector<Face> faces; std::vector<Node> nodes; std::vector<u16> index;
    bool loose = false;                     // its faces are in no order, all in one node, and go around as their normals say
    std::vector<HdArmDot> dots;
    Row row;                                // of a loose one
    std::map<std::pair<u32, size_t>, HdSolid> of_teams; // of a loose one: the same in the colour of each team that was drawn, by 0xRRGGBB, and in each step of its row
    HdSolid solid; std::vector<u16> order;  // of the others, for the graphics card: made when it is first drawn. With a picture on it (HdSolid::picture) it is what is drawn, and the faces above say only about where the thing is
};
std::deque<Arm> s_arms; // what was drawn of one is kept for the in-between frames: they stay where they are as more come
std::unordered_multimap<u32, int> s_by_hash;

struct Reader {
    const std::vector<u8>& d; size_t at = 0; bool ok = true;
    template <class T> T get() { T v{}; if (at + sizeof(T) > d.size()) ok = false; else { memcpy(&v, &d[at], sizeof(T)); at += sizeof(T); } return v; }
};

bool read_row(Reader& r, Arm& a) {
    a.row.faces = r.get<u16>();
    const u32 times = r.get<u16>(), steps = r.get<u16>();
    a.row.length = r.get<float>();
    if (!r.ok || !a.loose || !steps || a.row.faces > a.faces.size() || !(a.row.length > 0)) return false;
    a.row.steps.resize(steps);
    for (auto& step : a.row.steps) for (u32 i = 0; i < times && r.ok; i++) {
        Row::Place place;
        for (float (&line)[3] : place.turn) for (float& v : line) v = r.get<s16>() / 32767.f;
        for (float& v : place.move) v = r.get<s16>() / 16.f;
        step.push_back(place);
    }
    return r.ok;
}

bool read(Reader& r, Arm& a) {
    a.hash = r.get<u32>(); a.at = r.get<u16>();
    for (char& c : a.tag) c = r.get<char>();
    const u16 flags = r.get<u16>();
    a.halo = flags & 1; a.world = flags & 16; a.loose = flags & 32; a.when = flags & 2 ? HdArm::BELT : HdArm::AMID;
    const int looks = r.get<u16>(), corners = r.get<u16>(), nodes = r.get<u16>();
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
    return r.ok && (!(flags & 64) || read_row(r, a));
}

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
            a.solid.points.push_back(solid_point(q.p, q.n, q.out, kind == SOLID_INK ? black : kind == SOLID_HALO ? white : kind == SOLID_OWN ? own : a.world ? share : all, l.low / 255.f, kind));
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

// A drawing with the faces of its row wherever they are in that step
Arm with_its_row(const Arm& a, const std::vector<Row::Place>& step) {
    const auto turned = [](const Row::Place& place, float (&way)[3]) {
        const float was[3] = {way[0], way[1], way[2]};
        for (int r = 0; r < 3; r++) way[r] = place.turn[r][0] * was[0] + place.turn[r][1] * was[1] + place.turn[r][2] * was[2];
    };
    Arm whole;
    whole.looks = a.looks; whole.corners = a.corners; whole.index = a.index;
    whole.faces.assign(a.faces.begin(), a.faces.end() - a.row.faces);
    for (const Row::Place& place : step) {
        std::unordered_map<u16, u16> put;        // by the corner of the piece, the one it has here
        for (auto f = a.faces.end() - a.row.faces; f != a.faces.end(); ++f) {
            whole.faces.push_back({f->look, f->turned, f->n, (u32)whole.index.size()});
            for (u32 k = 0; k < f->n; k++) {
                const u16 of_piece = a.index[f->first + k];
                const auto [at, fresh] = put.insert({of_piece, (u16)whole.corners.size()});
                if (fresh) {
                    Corner c = a.corners[of_piece];
                    for (float (*way)[3] : {&c.p, &c.n, &c.out}) turned(place, *way);
                    for (int r = 0; r < 3; r++) c.p[r] += place.move[r];
                    whole.corners.push_back(c);
                }
                whole.index.push_back(at->second);
            }
        }
    }
    return whole;
}

// The one that is drawn of a thing of that team whose row has gone so far
const HdSolid& loose_solid_of_team(Arm& a, const float (&team)[3], double gone) {
    const bool has_cloth = std::any_of(a.looks.begin(), a.looks.end(), [](const Look& l) { return l.team != 0; });
    const u32 cloth = has_cloth ? (u32)team[0] << 16 | (u32)team[1] << 8 | (u32)team[2] : NO_TEAM;
    const size_t step = a.row.step_after(gone);
    const auto [made, fresh] = a.of_teams.try_emplace({cloth, step});
    if (fresh) made->second = a.row.steps.empty() ? loose_solid(a, cloth) : loose_solid(with_its_row(a, a.row.steps[step]), cloth);
    return made->second;
}

// Whether the mesh, which is called as its model, has the drawing's four letters in its name
bool is_of_name(u32 its_mesh, const Arm& a) {
    std::string name;
    for (u32 at = its_mesh + mesh::NAME; its_mesh && name.size() < mesh::NAME_BYTES && mem_read8(at); at++) name += (char)mem_read8(at);
    return name.find(std::string(a.tag, sizeof a.tag)) != std::string::npos;
}

} // namespace

int hd_arm_of(u32 shape, u32 its_mesh) {
    static const bool once = (load(), true);
    (void)once;
    const auto r = s_by_hash.equal_range(shape);
    int first = -1, plain = -1;
    for (auto i = r.first; i != r.second; ++i) {
        const Arm& a = s_arms[(size_t)i->second];
        if (a.loose && !g_renderer->hd_textured()) continue;
        if (!a.at) { plain = i->second; continue; }
        if (is_of_name(its_mesh, a)) return i->second;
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
    a.row = {};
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

int hd_arm_painted(int which, u32 mesh, u32 object, u32 hash, int of_weapon) {
    static std::unordered_map<u64, int> s_painted;
    if (which >= 0 && s_arms[(size_t)which].world) return which;
    const int held = hd_buddy_weapon(object);
    const WeaponLook* look = held < 0 && of_weapon >= 0 ? weapon_set_look_of(of_weapon) : weapon_set_look(mesh, held);
    if (!look) return which;
    // A mesh the port has no drawing for is a shot in flight, which the scene draws (scene_shots.cpp): only a drawing of
    // the set's own for that mesh takes its place, there is nothing to colour.
    Arm none;
    none.hash = hash;
    const Arm& ports = which >= 0 ? s_arms[(size_t)which] : none;
    const auto own = look->models.find(ports.hash);
    const auto textured = g_renderer->hd_textured() ? look->textured.find(ports.hash) : look->textured.end();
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
            a.row = {};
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

// The number of each of its shapes and the box that the drawing of it lies in
void hd_arm_tell_of_vehicle(int which, u32 shape, u32 vehicle) {
    static const bool tell = getenv("TB_HD_DUMP") != nullptr;
    static std::set<std::pair<int, u32>> told;
    const int number = tell ? vehicle_of_object(vehicle) : 0;
    if (!tell || which < 0 || !told.insert({number, shape}).second) return;
    float lowest[3] = {32767, 32767, 32767}, highest[3] = {-32768, -32768, -32768};
    for (const Corner& corner : s_arms[(size_t)which].corners)
        for (int k = 0; k < 3; k++) {
            lowest[k] = std::min(lowest[k], corner.p[k]);
            highest[k] = std::max(highest[k], corner.p[k]);
        }
    plog("hd: vehicle %d mesh %08X box %.0f,%.0f,%.0f,%.0f,%.0f,%.0f\n", number, shape, lowest[0], lowest[1], lowest[2], highest[0], highest[1], highest[2]);
}

bool hd_arm_world(int which) { return s_arms[(size_t)which].world; }
HdArm hd_arm_when(int which) { return s_arms[(size_t)which].when; }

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

bool hd_arm_draw(int which, const HdArmView& v, HdShown& out) {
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
    const HdSolid& pictured = a.loose ? loose_solid_of_team(a, v.team[0], v.gone) : a.solid;
    if (pictured.picture) {
        // of a belt, drawn in two halves with the body between them, the far one is all of it: the body hides behind what is nearer
        if (v.turn != HdHalf::NEAR_SIDE) hd_textured_show(pictured, seen, out);
        return true;
    }
    if (a.solid.points.empty()) make_solid(a);
    if (!hd_solid_ahead(a.solid, seen)) return false;
    const u32 how = (u32)out.seen.size();
    out.seen.push_back(seen);
    out.begin(&a.solid, how);
    auto put = [&](const Face& f, u32 from) { out.order.insert(out.order.end(), a.order.begin() + from, a.order.begin() + from + (u32)std::max(f.n - 2, 0) * 3); };
    auto left_out = [&](const Face& f) { // of a belt, drawn in two halves: the other half
        if (v.turn == HdHalf::WHOLE) return false;
        double near_ = 0; // cut upright through the body, which stands along the mesh's x
        for (u32 k = 0; k < f.n; k++) { const float* p = a.corners[a.index[f.first + k]].p; near_ += p[1] * v.eye[1] + p[2] * v.eye[2]; }
        return (near_ < 0) != (v.turn == HdHalf::FAR_SIDE);
    };
    auto before = [&](const Node& n) { return n.n[0] * v.eye[0] + n.n[1] * v.eye[1] + n.n[2] * v.eye[2] > n.d; }; // the camera is on the side the plane looks to
    if (halo) for (const Node& n : a.nodes) {
        const bool front = before(n);
        for (u32 k = 0; k < n.faces; k++) { const Face& f = a.faces[n.first + k]; if (a.looks[f.look].ink && front == f.turned && !left_out(f)) put(f, f.halo); }
    }
    struct Step { int node; bool own; };   // own: its far side is done
    static std::vector<Step> todo;         // kept for its memory only
    todo.assign(1, {0, false});
    while (!todo.empty()) {
        const auto [number, own] = todo.back();
        todo.pop_back();
        const Node& n = a.nodes[(size_t)number];
        const bool front = before(n);
        if (!own) {
            const int near_ = front ? n.front : n.back, far_ = front ? n.back : n.front;
            if (near_ >= 0) todo.push_back({near_, false});
            todo.push_back({number, true});
            if (far_ >= 0) todo.push_back({far_, false});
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
