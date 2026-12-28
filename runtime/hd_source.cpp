// hd_source.cpp - trial of the HD look (TB_HD): which square of the ground or which model every packet is, known from
// the game's routine that writes it and not from what it looks like.
//
// As hud_source.cpp does for the HUD: the routines are hooked (recomp/region_*.inc), the place they write to in RAM is
// noted, and when the list goes out (sched.cpp) every packet's address says what it is. Nothing is written into the
// game's memory, so the simulation is the same with it or without it (online too).
// The routines (USA build, ENG overlay):
//   800A3480  draws one view: nothing is noted outside it (the menus draw models too)
//   800AFA10  writes one square of the ground: at 800AFA3C r7 = its packet, r6 = its entry in the tile table; a square
//             cut in two passes there once per triangle. The port draws the ground from the view's scene (scene.h) and
//             leaves these packets out, but for the squares with a picture of their own
//   800947F4  draws one part of a model; 80098B58 and 800993F0 the crates
//   80096C1C, 80097234, 800975DC, 800979B0, 800980BC, 800985B4  the heads of the loops over each kind of object: the
//             object whose parts come next
#include "game_records.h"
#include "hd_front.h"
#include "hd_buddy.h"
#include "hd_card.h"
#include "hd_left.h"
#include "hd_scene.h"
#include "hd_world.h"
#include "region.h"
#include "scene.h"
#include "scene_check.h"
#include "scene_things.h"
#include "vehicle_set.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <map>
#include <unordered_map>
#include <unordered_set>

const u8 k_hd_corners[8][4] = {
    {2, 3, 0, 1}, {0, 2, 1, 3},               // whole squares, cut bit 1 clear and set
    {0, 3, 2, 2}, {0, 3, 1, 1},               // cut along the diagonal, clear: first and second triangle
    {2, 1, 3, 3}, {2, 1, 0, 0},               // the same, set
};

namespace {

const u32 HEAP_UP = ra(0x80046F70u), HEAP_DOWN = ra(0x80046D18u); // -> the ends of the game's memory in use: one part grows from below, one from the top
const u32 DRAW_BUF = ra(0x80042F50u); // -> the frame buffer record in use; its first word = where the next primitive goes
const u32 GROUND = ra(0x800BB3F4u);   // -> the tile table: 64 x 64, 16 bytes each, +10 how the square is cut
const u32 VERTICES = ra(0x800BB3E4u); // -> the ground's vertices
const u32 GT3 = 40;                   // bytes of a cut square's first packet

u32 prim_pos() { return mem_read32(mem_read32(DRAW_BUF)) & RAM_MASK; }

struct Square { s16 tile; u8 order, age; int view; };
struct View {
    HdView seen;                          // its camera, its ground, and what lies beyond the rim there
    // The game gives a battle's view its part of the screen by a packet that comes before all others of that view. The port
    // draws the backdrop and the ground right after it. It is needed for as long as the models come from the game's list;
    // a view drawn from its scene alone needs no place there.
    u32 opens = 0;                        // that packet, 0: not written yet, or sent
};
int s_views; // views drawn so far
std::map<int, View> s_last_views;        // by number
std::map<int, std::vector<HdStanding>> s_standing; // the level's own models in place of objects, by view
std::unordered_set<int> s_replaced;     // those objects, by their number: what the game draws of them is left out
std::unordered_set<u32> s_from_scene;   // the things of the view that the port draws from the battle's memory (scene_things.h)
enum FarKind { FAR_BACKDROP, FAR_KEPT, FAR_STRIP, FAR_GROUND };
struct Far { u32 lo, hi; int view, age; FarKind kind; };
std::vector<Far> s_far;                  // the game's own backdrop and ground, not drawn; the backdrop where it is kept, behind all; the strip under the rim, where it is drawn anew
u32 s_far_open;
FarKind s_far_kind;
bool s_in_ground;                        // the game writes the squares, and the strip under the rim among them
std::unordered_map<u32, HdView> s_begins; // the list going out: the packet each view begins with
std::unordered_map<u32, std::vector<u32>> s_behind; // ...with the packets that come before its ground
std::unordered_set<u32> s_world_ends;    // ...and the last one of a battle's view that is in the world
std::unordered_set<u32> s_hidden;
struct Span { u32 lo, hi; int obj; int age; int look; int ink; int view; }; // ink: the part it is of, for the line around it
std::unordered_map<u32, Square> s_written; // squares written and not sent yet, by packet: which have a picture of their own is known when the list goes out
std::vector<Span> s_spans;               // parts of models, the same
bool s_view;                             // inside a view's drawing
bool s_park;                             // ... the story map's (ROT 800C6234), which has no ground of squares and no rim
enum { THING_OTHER, THING_TREE, THING_STUMP, THING_ROCK, THING_SNOW_ROCK, THING_PLANT };
int s_thing;                             // what the model is
u32 s_trunk_mesh;                        // a tree's
u32 s_stump_mesh;                        // what is left of a plant drawn from the game's pictures
int s_look;                              // the part being drawn
struct Tree { float x, z, size; };       // where, in squares, and how large its shadow is
std::unordered_map<u32, Tree> s_trees;   // those drawn so far, by object
int s_fruit;                             // what is on the crown of the tree looked at: HdOnCrown
std::unordered_map<int, int> s_fruits;   // the same by model number
bool s_plant;                            // the object looked at is a plant in the game's own picture
std::unordered_map<int, HdPaint> s_paints; // of the new vehicles in colours of their own, by model number
std::unordered_set<int> s_plants;        // the same by model number
u32 s_wood;                              // the wood of the tree looked at, standing or burnt down: 0xRRGGBB
std::unordered_map<int, u32> s_woods;    // the same by model number
int s_ink;                                // the part of it, for the line around it: a vehicle has one for each, others are all one
bool s_vehicle;
u32 s_obj_at;                            // where it is in the game's memory
int s_obj, s_next_obj;                   // the model being drawn, 0 none; numbers given so far
int s_depth;
u32 s_open;

std::unordered_map<u32, HdPacket> s_list;               // the list going out
std::unordered_map<u32, std::vector<HdTurn>> s_turns;   // what is drawn where that packet is
std::unordered_map<int, std::vector<u32>> s_models;
std::unordered_set<int> s_inked;                        // models whose ink is drawn
// The game sorts faces by distance, so squares of the ground under a model come between its far and its near faces, and
// would cover ink drawn before the first one. A model's faces wait for the last such square that touches it.
std::unordered_set<u32> s_held;                         // packets not drawn in their place...
std::unordered_map<u32, std::vector<u32>> s_after;      // ...but after this packet
std::unordered_map<u32, std::vector<u32>> s_before;     // see-through models: hd_src_before()
std::unordered_map<u32, std::array<u32, 2>> s_veils;    // hd_src_veil()
std::unordered_set<int> s_veiled;
const std::vector<u32> NONE;

struct Box { int x0 = 1 << 20, y0 = 1 << 20, x1 = -(1 << 20), y1 = -(1 << 20); };

void grow(Box& b, u32 addr) { // by the polygons of a packet
    const u32 cnt = mem_read32(0x80000000u | addr) >> 24;
    for (u32 i = 0; i < cnt;) {
        const u32 cmd = mem_read32(0x80000000u | (addr + 4 + i * 4)) >> 24;
        if (cmd == 0 || cmd >= 0xE1) { i++; continue; }
        if ((cmd & 0xE0) != 0x20) return;
        const u32 n = cmd & 8 ? 4 : 3, per = 1 + ((cmd >> 4) & 1) + ((cmd >> 2) & 1);
        for (u32 k = 0; k < n; k++) {
            const u32 xy = mem_read32(0x80000000u | (addr + 4 + (i + 1 + k * per) * 4));
            const int x = (s32)(xy << 21) >> 21, y = (s32)(xy << 5) >> 21;
            b.x0 = std::min(b.x0, x); b.x1 = std::max(b.x1, x);
            b.y0 = std::min(b.y0, y); b.y1 = std::max(b.y1, y);
        }
        i += 1 + n * per - ((cmd >> 4) & 1);
    }
}

struct Hold { size_t first, until; u32 last; Box box; int obj; }; // a model that waits: from and to where, its last packet
std::vector<Hold> s_holds;
// How a packet's first polygon goes over what is behind it
enum class Over { NO_POLYGON, SOLID, HALF_AND_HALF, ADDS_OR_TAKES };
Over polygon_over(u32 addr) {
    constexpr u32 SETTINGS = 0xE1, BLEND = 5, BLEND_MASK = 3;      // the first of the settings, the page: how what is see-through blends, 0 half and half
    constexpr u32 SEE_THROUGH = 2, TEXTURED = 4, GOURAUD = 0x10;   // a polygon's command
    const u32 words = mem_read32(0x80000000u | addr) >> 24;
    auto word = [&](u32 i) { return mem_read32(0x80000000u | (addr + 4 + i * 4)); };
    u32 first = 0, page = 0;
    while (first < words && word(first) >> 24 >= SETTINGS) { // a face without a picture has its page before it
        if (word(first) >> 24 == SETTINGS) page = word(first);
        first++;
    }
    const u32 cmd = first < words ? word(first) >> 24 : 0;
    if ((cmd & 0xE0) != 0x20) return Over::NO_POLYGON;
    if (!(cmd & SEE_THROUGH)) return Over::SOLID;
    if (cmd & TEXTURED) page = word(first + 4 + (cmd & GOURAUD ? 1 : 0)) >> 16; // beside the second corner's place in the picture
    return page >> BLEND & BLEND_MASK ? Over::ADDS_OR_TAKES : Over::HALF_AND_HALF;
}
// A model the game draws see-through as a whole (who is hidden, their vehicle): no face is solid, and some are half and half with what
// is behind them. Not all need be: a face keeps the way of blending its own picture came with. A glow has none that is.
bool see_through(const std::vector<u32>& packets) {
    bool some = false;
    for (u32 addr : packets) {
        const Over over = polygon_over(addr);
        if (over == Over::SOLID) return false;
        some = some || over == Over::HALF_AND_HALF;
    }
    return some;
}
struct Entry { u32 addr; int obj; }; // the list's squares that the game draws (obj 0) and models, in order
struct Drawn { size_t order; u32 addr; };
// Who sits in a turret: the game sorts their faces and its own, and the drawing goes where one of its faces did. Their feet come
// before the turret's body; the rest after it; then, seen from the front, the hood once more, with what comes out of it.
void hold_rider(const std::vector<Entry>& order, int turret, const std::vector<Drawn>& body) {
    const std::vector<HdLimb> limbs = hd_model_limbs(turret);
    for (const HdLimb& trunk : limbs) {
        if (!trunk.seated) continue;
        int obj = 0;
        for (const Entry& e : order) if (e.addr >= trunk.lo && e.addr < trunk.hi) { obj = e.obj; break; }
        if (!obj) continue; // of the next list
        const Drawn& last = body.back();
        size_t end = last.order;
        for (size_t i = 0; i < order.size(); i++) {
            const u32 a = order[i].addr;
            if (order[i].obj != obj || std::any_of(limbs.begin(), limbs.end(), [&](const HdLimb& l) { return a >= l.lo && a < l.hi && l.up < trunk.up - 1; })) continue;
            if (i > last.order) end = i;
            else if (s_held.insert(a).second) s_after[last.addr].push_back(a);
        }
        const u32 spare = body.front().addr; // of the turret's own packets one that draws nothing in its place
        if (spare == last.addr) return;
        s_list[spare].turn = HdPacket::NEAR_SIDE;
        s_held.insert(spare);
        s_after[order[end].addr].push_back(spare);
        return;
    }
}
void hold_models(const std::vector<Entry>& order, const std::unordered_map<int, size_t>& in) { // in: an effect a unit stands in, where it lies in `order`
    std::unordered_map<int, std::pair<size_t, size_t>> range; // a model's first and last packet
    for (size_t i = 0; i < order.size(); i++)
        if (order[i].obj) { auto r = range.insert({order[i].obj, {i, i}}); r.first->second.second = i; }
    std::unordered_map<u32, Box> squares;
    struct Wait { int obj; size_t first, end, last; Box box; u32 at; };
    std::vector<Wait> waits;
    for (const auto& m : range) {
        Box b;
        for (u32 a : s_models[m.first]) grow(b, a);
        size_t last = 0;
        for (size_t i = m.second.second; i > m.second.first && !last; i--) {
            if (order[i].obj) continue;
            auto q = squares.insert({order[i].addr, Box{}});
            if (q.second) grow(q.first->second, order[i].addr);
            const Box& g = q.first->second;
            if (g.x0 <= b.x1 + 2 && g.x1 >= b.x0 - 2 && g.y0 <= b.y1 + 2 && g.y1 >= b.y0 - 2) last = i;
        }
        if (auto e = in.find(m.first); e != in.end()) {
            const size_t i = std::min(e->second, order.size());
            if (i > m.second.first) last = std::max(last, i - 1); // after the packet before it
        }
        waits.push_back({m.first, m.second.first, m.second.second, last, b, 0});
    }
    // what the game draws over a model that waits (who stands before a trunk) waits as long, and all of them keep their order
    for (bool more = true; more;) {
        more = false;
        for (const Wait& a : waits)
            if (a.last) for (Wait& b : waits)
                if (b.last < a.last && b.first < a.last && b.end > a.first && b.box.x0 <= a.box.x1 && b.box.x1 >= a.box.x0 && b.box.y0 <= a.box.y1 && b.box.y1 >= a.box.y0) { b.last = a.last; more = true; }
    }
    std::unordered_map<int, Wait*> by;
    for (Wait& w : waits) if (w.last) by[w.obj] = &w;
    for (size_t i = 0; i < order.size(); i++) {
        if (!order[i].obj) continue;
        const auto w = by.find(order[i].obj);
        if (w == by.end() || i >= w->second->last || !s_held.insert(order[i].addr).second) continue;
        s_after[order[w->second->last].addr].push_back(w->second->at = order[i].addr);
    }
    for (const Wait& w : waits) if (w.at) s_holds.push_back({w.first, w.last, w.at, w.box, w.obj});
}

double height(int x, int z) { return (s16)mem_read16(mem_read32(VERTICES) + (u32)(z * (hd_side() + 1) + x) * 8); } // of a corner of the ground, up is negative

} // namespace

bool hd_src_place(const HdPacket& h, int k, double (&at)[3]) {
    constexpr int SQUARE = 512;
    if (!h.cam) return false;
    const int c = k_hd_corners[h.order][k], x = h.tile % hd_side() + (c & 1), z = h.tile / hd_side() + (c >> 1);
    const double corner[4] = {(double)(x - hd_mid()) * SQUARE, height(x, z), (double)(z - hd_mid()) * SQUARE, 1};
    for (int row = 0; row < 3; row++) {
        at[row] = 0;
        for (int column = 0; column < 4; column++) at[row] += h.cam->m[row][column] * corner[column];
    }
    if (at[2] <= 0) return false;
    at[0] /= at[2]; at[1] /= at[2];
    return true;
}

// One of the HD look's own files (a backdrop, the drawings of weapons): in the folder TB_HD names, or in hd/ beside the
// program (a build from the sources), or in maker/, where a release has them: the launchers up to 0.17.0 take no
// package with a folder they do not know.
std::string hd_file(const char* name) {
    if (const char* dir = getenv("TB_HD"); dir && *dir) return std::string(dir) + PATH_SEP + name;
    const std::string own = g_base_dir + PATH_SEP + "hd" + PATH_SEP + name;
    if (FILE* f = fopen(own.c_str(), "rb")) { fclose(f); return own; }
    return g_base_dir + PATH_SEP + "maker" + PATH_SEP + name;
}

// The setting hd_graphics, with the hardware renderer, which alone draws it. A map that is not square keeps the
// original look: the painters count one side.
bool hd_on() {
    return settings_hd(g_settings) && MAP_W == MAP_H;   // the setting can come on while the game runs (launcher_link.cpp: "hd")
}

float hd_ink() {
    static const float w = getenv("TB_HD_INK") ? (float)atof(getenv("TB_HD_INK")) : 0.8f;
    return w;
}

// The game writes its packets over those of two lists before: what was noted there and never sent is not there any more,
// and a new packet at the same place would be taken for it.
struct Used { u32 lo, hi; };
static std::map<u32, Used> s_used; // by buffer: where its views' packets lie
static void forget_old() {
    Used& u = s_used[mem_read32(DRAW_BUF)];
    const u32 at = prim_pos();
    if (at >= u.hi) return; // one more view of the same list
    const u32 lo = std::min(u.lo, at), hi = u.hi;
    for (auto g = s_written.begin(); g != s_written.end();) g = g->first >= lo && g->first < hi ? s_written.erase(g) : std::next(g);
    for (auto& [number, view] : s_last_views) if (view.opens >= lo && view.opens < hi) view.opens = 0;
    s_spans.erase(std::remove_if(s_spans.begin(), s_spans.end(), [&](const Span& s) { return s.lo >= lo && s.lo < hi; }), s_spans.end());
    s_far.erase(std::remove_if(s_far.begin(), s_far.end(), [&](const Far& s) { return s.lo >= lo && s.lo < hi; }), s_far.end());
    hd_model_forget(lo, hi);
    hd_fx_forget(lo, hi);
    u = {at, at};
}

// The view being drawn is kept for as long as its list may be drawn
static View& note_view(const SceneCamera& camera) {
    constexpr size_t MOST_KEPT = 16;
    while (s_last_views.size() > MOST_KEPT) s_last_views.erase(s_last_views.begin());
    View& view = s_last_views[s_views];
    static_cast<SceneCamera&>(view.seen) = camera;
    view.seen.number = s_views;
    return view;
}

// Every view of a frame has a list of its own, and they come in the same order in each frame
int hd_src_views_of_a_frame() {
    const u32 VIEWS = ra(0x8004B394u);         // u16: how many the battle has
    return std::max(1, (int)mem_read16(VIEWS));
}

static std::optional<SceneCamera> camera_a_frame_before(const SceneCamera& camera) {
    constexpr double ANOTHER_PLACE = 1500;     // the game's units: no camera moves so far in a frame
    const auto before = s_last_views.find(s_views - hd_src_views_of_a_frame());
    if (before == s_last_views.end() || before->second.seen.islands) return std::nullopt;
    const HdWorldPlace now = hd_eye_of(camera), then = hd_eye_of(before->second.seen);
    if (std::hypot(now.x - then.x, now.y - then.y, now.z - then.z) >= ANOTHER_PLACE) return std::nullopt;
    return before->second.seen;
}

static void note_battle_view(u32 part_of_screen, u32 view) {
    const scene::Scene scene = scene::of_view(part_of_screen, view);
    scene_check_view_begins(scene);
    View& noted = note_view(scene.camera);
    noted.seen.before = camera_a_frame_before(scene.camera);
    noted.seen.ground = hd_squares_of(scene);
    const auto things = std::make_shared<scene::Drawing>(scene.camera);
    scene::add_things(scene, *things);
    noted.seen.things = things;
    s_from_scene = scene::things_added(scene);
}

static bool s_park_now;
bool hd_src_from_scene(u32 object) { return !s_park_now && s_from_scene.count(object); }
bool hd_src_place_from_scene(u32 place) { return hd_src_from_scene(place - thing::POSITION); }
bool hd_src_park_now() { return s_park_now; }
void hd_src_view(u32 part_of_screen, u32 view) {
    s_view = hd_on();
    s_park_now = false;
    if (s_view) forget_old();
    hd_fx_view(true);
    s_views++;
    if (s_view) note_battle_view(part_of_screen, view);
    s_obj = s_depth = 0;
    hd_buddy_unit(0);
    if (s_view) hd_left_view_begins();
}

int hd_src_views() { return s_views; }
void hd_src_view_end(CPU*) {
    hd_left_view_ends();
    scene_check_view_ends();
    if (s_view) s_used[mem_read32(DRAW_BUF)].hi = prim_pos();
    s_view = false;
    hd_fx_view(false);
}

void hd_src_view_opens() { if (s_view && !s_park) s_last_views[s_views].opens = prim_pos(); }

void hd_src_square(u32 entry, u32 packet) {
    if (!s_view) return;
    const u32 n = (entry - mem_read32(GROUND)) / 16;
    if (n >= (u32)(hd_side() * hd_side())) return;
    const u32 cut = mem_read16(entry + 10), at = packet & RAM_MASK;
    const u8 way = (cut >> 1) & 1;
    scene_check_square(n, cut & 1, way);
    if (!(cut & 1)) { s_written[at] = {(s16)n, way, 0, s_views}; return; }
    static u32 s_last_at, s_last_n; // the first triangle, until its second comes right after it
    const bool second = s_last_n == n + 1 && at == s_last_at + GT3;
    s_last_at = at;
    s_last_n = second ? 0 : n + 1;
    s_written[at] = {(s16)n, (u8)((second ? 3 : 2) + way * 2), 0, s_views};
}

// An object of the scenery has its own address at +116, its model at the start of what +100 points to; 0: it is not one
static u32 model_of(u32 object) {
    if ((mem_read32(object + 116) ^ object) & 0x1FFFFFFF) return 0;
    const u32 entry = mem_read32(object + 100);
    if (!hd_in_ram(entry)) return 0;
    const u32 model = mem_read32(entry);
    return hd_in_ram(model) && mem_read32(model + 32) >> 24 == 0x80 ? model : 0;
}
using ModelName = char[33];
static void name_of(u32 model, ModelName& name) {
    for (u32 k = 0; k < 32; k++) name[k] = (char)mem_read8(model + k);
    name[32] = 0;
}
std::string hd_src_name(u32 object) {
    if (const u32 model = model_of(object)) {
        ModelName name;
        name_of(model, name);
        return name;
    }
    return "object of sort " + std::to_string(mem_read32(object + 120)) + ", kind " + std::to_string(mem_read32(object + 184));
}
// What it is, by its model's name. A tree that burns down keeps its model and turns from type 3 into type 1
static int thing_of(u32 object) {
    s_plant = false;
    const u32 model = model_of(object);
    if (!model) return THING_OTHER;
    ModelName name;
    name_of(model, name);
    auto is = [&](const char* s) { return !strncmp(name, s, strlen(s)); };
    if (is("INF_TREE_") || is("FRN_TREELONG_") || is("FRN_TREE_ROUND")) { // the others (palms, firs...) are not of this shape
        s_trunk_mesh = mem_read32(model + 36) + 0x12C;
        s_fruit = is("INF_TREE_APPLE") ? ON_CROWN_APPLES : is("INF_TREE_LEMON") ? ON_CROWN_LEMONS : is("INF_TREE_FLOWER") ? ON_CROWN_FLOWERS : is("FRN_") ? ON_CROWN_CAP : ON_CROWN_NOTHING;
        // the plain brown of the trunk in the game's picture of each; the park's trees are lighter the smaller they are
        s_wood = is("INF_TREE_APPLE") ? 0xB57159 : is("INF_TREE_LEMON") ? 0xA86400 : is("INF_TREE_FLOWER") ? 0xB07048 : is("INF_") ? 0xA86400
               : strstr(name, "LARGE") ? 0xB06818 : strstr(name, "MEDIUM") ? 0xC88028 : 0xE0A040;
        return mem_read32(object + 120) == 3 ? THING_TREE : THING_STUMP;
    }
    s_plant = is("FRN_TREE") || is("FRN_FIRTREE") || is("FRN_CACTUS") || is("POT_") || is("FRN_SNOWBUD") || is("FRN_TRUNK") || is("JAP_TREE") || is("JAP_WILLOW") || is("MOON_FUNGUS") || is("PARK_BENCH") || is("WINDMILL");
    if (is("FRN_TREE") || is("FRN_FIRTREE") || is("JAP_TREE") || is("JAP_WILLOW")) { // drawn from the game's pictures (hd_sheets.h); burnt down, a stump like the others'
        s_stump_mesh = mem_read32(model + 40) + 0x12C;
        s_wood = is("JAP_") ? 0xA06800 : 0xC88830;
        return THING_PLANT;
    }
    return is("FRN_B_ROCK") ? THING_ROCK : is("FRN_SNOW_ROCK") ? THING_SNOW_ROCK : THING_OTHER;
}

// The story map (ROT 800C6234): models in a view of its own, without the ground's squares
void hd_src_park() {
    cd_story_map(); // its music
    s_view = hd_on();
    if (s_view) forget_old();
    s_park = s_park_now = true;
    hd_fx_view(true); // the stars of a crate that is chosen
    s_views++;
    s_obj = s_depth = 0;
    hd_buddy_unit(0);
    // The sky comes in 16 parts, and the game leaves out those its own 4:3 picture would not show: in 16:9 they are seen
    if (g_gpu_widescreen_hack) mem_write16(0x1F800380u, 0xFFFF);
    if (s_view) hd_left_view_begins();
}
void hd_src_park_end() {
    hd_left_view_ends();
    s_park = false;
    hd_fx_view(false);
    if (s_view) s_used[mem_read32(DRAW_BUF)].hi = prim_pos();
    s_view = false;
}
void hd_src_prop() { // a medal, a crate, an island or one of the things that stand on it
    if (!s_view) return;
    s_depth = 0;
    s_obj_at = 0;
    s_obj = s_ink = s_next_obj = s_next_obj % 0x7FFF + 1;
    s_vehicle = false; s_look = LOOK_NONE; s_thing = THING_OTHER;
}

static Tree tree_of(u32 object, int thing) { return {hd_mid() + (s16)mem_read16(object + 8) / 512.f, hd_mid() + (s16)mem_read16(object + 12) / 512.f, thing == THING_TREE ? 1.f : 0.45f}; }

// A shade that waits for its tree to come into view arrives in pieces: all of a new map's trees are looked for at once, by
// the address of its own that every object of the scenery holds. What the game has not in use is passed over, and so is one
// that the map before had at the same address and place: it may be what is left of it.
void hd_src_find_trees(const std::function<void(float, float, float)>& found) {
    const auto before = std::move(s_trees);
    s_trees.clear();
    const u32 up = mem_read32(HEAP_UP) & 0x1FFFFFFF, down = mem_read32(HEAP_DOWN) & 0x1FFFFFFF;
    int n = 0, left = 0;
    for (u32 at = 0x10000; at < (PORT_RAM & RAM_MASK) - 256; at += 4) {
        if (at >= up && at < down) at = down;
        const u32 own = mem_read32(0x80000000u | (at + 116));
        if ((own & 0x1FFFFFFF) != at) continue;
        const u32 object = 0x80000000u | at;
        const int thing = thing_of(object);
        if (thing != THING_TREE && thing != THING_STUMP) continue;
        const Tree t = tree_of(object, thing);
        if (t.x <= 0 || t.z <= 0 || t.x >= hd_side() || t.z >= hd_side()) continue;
        if (const auto b = before.find(object); b != before.end() && b->second.x == t.x && b->second.z == t.z) { left++; continue; }
        s_trees[object] = t;
        found(t.x, t.z, t.size);
        n++;
    }
    hd_scene_shades(found);
    plog("hd: %d trees on this map, %d passed over\n", n, left);
}

// The level's own model in place of that object. Of a tree only while it stands: what is left of a burnt one is the game's
static void replace_object(u32 object) {
    s_replaced.erase(s_obj);
    if (hd_src_from_scene(object)) { s_replaced.insert(s_obj); return; }
    const u32 model = s_obj && !s_park ? model_of(object) : 0;
    const bool burnt = s_thing == THING_STUMP || (s_thing == THING_PLANT && mem_read32(object + 120) != 3);
    if (!model || burnt) return;
    ModelName name;
    name_of(model, name);
    HdStanding one;
    if (!hd_scene_instead(name, object, one)) return;
    s_replaced.insert(s_obj);
    while (s_standing.size() > 16) s_standing.erase(s_standing.begin());
    s_standing[s_views].push_back(one);
}

static void note_paint(u32 object) {
    s_paints.erase(s_obj);
    const VehicleLook* look = s_obj ? vehicle_look(object) : nullptr;
    if (look && (look->hull >= 0 || look->panel >= 0)) s_paints[s_obj] = {look->hull, look->panel};
}

void hd_src_object(u32 object) {
    if (!s_view) return;
    scene_check_object(object);
    s_depth = 0;
    s_obj_at = object;
    s_obj = object ? s_next_obj = s_next_obj % 0x7FFF + 1 : 0;
    if (object) hd_fx_object(object, s_obj);
    // an object of the scenery has its own address at +116; its kind is at +184: 0 a tree, 1 a tower, 16 a flag's pole
    s_ink = s_obj;
    hd_buddy_unit(object);
    s_vehicle = s_obj && mem_read32(object + 120) == 3 && mem_read32(object + 184) == 100;
    s_look = LOOK_NONE;
    s_thing = s_obj ? thing_of(object) : THING_OTHER;
    if (s_thing == THING_TREE || s_thing == THING_STUMP || s_thing == THING_PLANT) s_woods[s_obj] = s_wood;
    if (s_obj && (s_thing == THING_OTHER || s_thing == THING_PLANT) && s_plant) s_plants.insert(s_obj); else s_plants.erase(s_obj);
    note_paint(object);
    replace_object(object);
    if (s_thing == THING_TREE && s_fruit) s_fruits[s_obj] = s_fruit; else if (s_obj) s_fruits.erase(s_obj);
    if (s_thing == THING_TREE || s_thing == THING_STUMP)
        s_trees[object] = tree_of(object, s_thing);
    else if (object) { auto t = s_trees.find(object); if (t != s_trees.end()) t->second.size = 0; }
}

void hd_src_objects_end(CPU*) { scene_check_object(0); }

void hd_src_part() {
    hd_fx_item_part();
    if (!s_view || !s_obj) return;
    if (!s_depth++) s_open = prim_pos();
}

void hd_src_part_end(CPU*) {
    hd_model_close(prim_pos());
    hd_left_mesh_ends();
    if (!s_view || !s_obj || s_depth <= 0 || --s_depth) return;
    const u32 hi = prim_pos();
    if (hi <= s_open || s_spans.size() >= 8192) return;
    if (s_park) hd_model_spot(s_open, hi);
    if (!s_spans.empty() && s_spans.back().ink == s_ink && s_spans.back().look == s_look && s_spans.back().hi == s_open) s_spans.back().hi = hi;
    else s_spans.push_back({s_open, hi, s_obj, 0, s_look, s_ink, s_views});
}

void hd_src_mesh(CPU* c) { // its end: the part's, or the next one (these routines leave through another one)
    hd_model_close(prim_pos());
    hd_left_mesh_ends();
    if (s_view && s_vehicle && s_depth > 0) { // a part of its own from here on
        const u32 at = prim_pos();
        if (at > s_open && s_spans.size() < 8192) s_spans.push_back({s_open, at, s_obj, 0, LOOK_NONE, s_ink, s_views});
        s_open = at;
        s_ink = s_next_obj = s_next_obj % 0x7FFF + 1;
    }
    if (s_view && s_thing && s_depth > 0) {
        const u32 at = prim_pos();
        if (at > s_open && s_spans.size() < 8192) s_spans.push_back({s_open, at, s_obj, 0, s_look, s_ink, s_views});
        s_open = at;
        s_look = s_thing == THING_PLANT ? ((c->r[4] ^ s_stump_mesh) & 0x1FFFFFFF ? LOOK_NONE : LOOK_STUMP) : s_thing == THING_ROCK ? LOOK_ROCK : s_thing == THING_SNOW_ROCK ? LOOK_SNOW_ROCK : s_thing == THING_STUMP ? LOOK_STUMP : ((c->r[4] ^ s_trunk_mesh) & 0x1FFFFFFF) ? LOOK_CROWN : LOOK_TRUNK;
    }
    hd_left_mesh(c->r[4], s_obj_at);
    scene_check_mesh(c->r[4]);
    if (s_view && s_obj && !hd_src_from_scene(s_obj_at)) hd_model_open(c->r[4], c->r[5], c->r[6] & 0xFFFF, c->r[7], prim_pos(), s_obj_at); }

static void far_begins(FarKind kind) {
    s_far_open = s_view ? prim_pos() : 0;
    s_far_kind = kind;
}
static void far_ends() {
    const u32 hi = prim_pos();
    if (s_far_open && hi > s_far_open && s_far.size() < 4096) s_far.push_back({s_far_open, hi, s_views, 0, s_far_kind});
    s_far_open = 0;
}

static void note_rim() {
    if (!s_view || !hd_back_on()) return;
    hd_back_map();
    HdView& view = s_last_views[s_views].seen;
    view.backdrop = true;
    view.own = hd_back_own();
}

void hd_src_ground() {
    s_in_ground = true;
    far_begins(FAR_GROUND);
    note_rim();
}
void hd_src_ground_end(CPU*) {
    far_ends();
    s_in_ground = false;
}

// Where a unit or a shot hits the map's rim the game draws rings on the plane of that side, taking colour away from what is
// behind: made for its own dark backdrop. One light ring in their place (hd_effect.cpp). Kind 2 of the same drawing is a
// wave elsewhere, and stays.
void hd_src_rim_wave(CPU* c) { if (s_view && hd_back_on() && !hd_back_own() && mem_read16(c->r[4] + 14) < 2) hd_fx_edge(c->r[4]); }
void hd_src_rim_wave_end(CPU*) { hd_fx_edge_end(); }

void hd_src_sky() { // the game's sky of shaded cells: on a map that keeps it, its colours are noted and the port draws them
    if (s_park) { // the story map has nothing else behind it
        if (!s_view) return;
        const u32 PART_OF_STORY_MAP = ra(0x800CE93Cu); // -> the part of the screen it has (view_picture)
        HdView& view = note_view(scene::camera_of(mem_read32(PART_OF_STORY_MAP))).seen;
        view.backdrop = view.islands = true;
        far_begins(FAR_BACKDROP);
        return;
    }
    if (!s_view || !hd_back_on()) return;
    if (HdView& view = s_last_views[s_views].seen; hd_back_own() && view.backdrop) {
        const u32 at = 0x1F80037Cu, colours = ra(0x800C00E8u);
        for (u32 k = 0; k < 2; k++) view.cell[k] = ((s16)mem_read16(at + 120 + k * 2) + 6) / 8;
        for (u32 k = 0; k < 81; k++) view.sky[k] = mem_read32(colours + k * 4);
        far_begins(FAR_BACKDROP);
        return;
    }
    if (!hd_back_own()) far_begins(FAR_BACKDROP);
}

void hd_src_far() {
    const bool is_strip = s_in_ground;         // the one under the rim; else the backdrop
    if (is_strip) far_ends();
    if (hd_back_on() && !hd_back_own()) far_begins(FAR_BACKDROP);
    else if (!is_strip) far_begins(FAR_KEPT);
    else if (hd_back_on() && hd_back_strip()) far_begins(FAR_STRIP);
}

void hd_src_far_end(CPU*) {
    far_ends();
    if (s_in_ground) far_begins(FAR_GROUND);
}

const std::vector<u32>& hd_src_behind(u32 addr) {
    const auto packets = s_behind.find(addr);
    return packets == s_behind.end() ? NONE : packets->second;
}
bool hd_src_world_ends(u32 addr) { return s_world_ends.count(addr) != 0; }
const HdView* hd_src_view_at(u32 addr) {
    if (s_begins.empty()) return nullptr;
    const auto view = s_begins.find(addr);
    return view == s_begins.end() ? nullptr : &view->second;
}

bool hd_src_hidden(u32 addr) { return !s_hidden.empty() && s_hidden.count(addr); }

void hd_src_list(u32 addr) {
    if (!hd_on()) return;
    s_list.clear();
    s_turns.clear();
    s_models.clear();
    s_inked.clear();
    s_held.clear();
    s_after.clear();
    s_begins.clear();
    s_world_ends.clear();
    s_behind.clear();
    s_hidden.clear();
    s_holds.clear();
    s_before.clear();
    s_veils.clear();
    s_veiled.clear();
    hd_fx_list();
    std::unordered_map<u32, int> opens;    // the views of a battle not sent yet, by the packet each begins with
    for (const auto& [number, view] : s_last_views) if (view.opens) opens[view.opens] = number;
    if (opens.empty() && s_spans.empty() && s_far.empty()) return;
    std::sort(s_spans.begin(), s_spans.end(), [](const Span& a, const Span& b) { return a.lo < b.lo; });
    if (HdCard::on()) {
        hd_buddy_ahead(); // HD graphics turned on since the start
        g_hd_land_made = [](size_t points, size_t corners) { g_renderer->hd_ahead(points, corners); };
    }
    const bool ground = !opens.empty() && hd_ground_ready(mem_read32(GROUND), mem_read32(VERTICES));
    hd_model_list();
    std::unordered_map<int, std::vector<Drawn>> faces; // a model's packets, but for the see-through ones
    std::vector<Entry> order;
    std::vector<u32> sunk_ones; // the faces of its foot
    u32 hill = 0; // the last one of the hill in the middle of the story map's island
    std::unordered_map<int, u32> tiles; // the packet of a square that the port does not draw, by view
    std::unordered_map<u32, size_t> effects; // where in `order` an effect's packets lie
    std::sort(s_far.begin(), s_far.end(), [](const Far& a, const Far& b) { return a.lo < b.lo; });
    std::unordered_map<int, u32> began;      // the packet a battle's view begins with
    std::unordered_map<int, std::vector<u32>> behind; // the game's own backdrop where it is kept, by view
    std::unordered_map<int, u32> world_ends; // the last packet so far of a view that is in the world
    std::unordered_set<int> begun; // views of the story map whose backdrop has its place
    const auto view_numbered = [](int number) -> View* {
        const auto view = s_last_views.find(number);
        return view == s_last_views.end() ? nullptr : &view->second;
    };
    const auto begins = [&](int number, u32 at) { // the story map's: with its first packet
        const View* const view = view_numbered(number);
        if (view && view->seen.islands && begun.insert(number).second) s_begins[at] = view->seen;
    };
    const auto begin_battle_view = [&](int number, u32 at) {
        View& view = s_last_views[number];
        view.opens = 0;
        HdView& seen = s_begins[at] = view.seen;
        if (!ground) seen.ground = nullptr;
        world_ends[number] = began[number] = at;
        if (const auto s = s_standing.find(number); s != s_standing.end()) seen.standing = s->second;
    };
    for (u32 guard = 0; guard < 0x100000; guard++) {
        const u32 hdr = mem_read32(0x80000000u | addr);
        if (hdr >> 24) {
            if (const auto view = opens.find(addr); view != opens.end()) begin_battle_view(view->second, addr);
            auto g = s_written.find(addr);
            if (g != s_written.end() && !(ground && hd_ground_has(g->second.tile))) {
                if (ground) {
                    const View* const view = view_numbered(g->second.view);
                    s_list[addr] = {g->second.tile, g->second.order, 0};
                    s_list[addr].cam = view ? &view->seen : nullptr;
                }
                tiles[g->second.view * 16384 + g->second.tile] = addr;
                world_ends[g->second.view] = addr;
                s_written.erase(g);
                order.push_back({addr, 0});
            } else if (const int view = hd_fx_packet(addr)) {
                begins(view, addr);
                world_ends[view] = addr;
                s_list[addr].tile = -1;
                s_list[addr].fx = true;
                effects[addr] = order.size();
            } else {
                auto s = std::upper_bound(s_spans.begin(), s_spans.end(), addr, [](u32 a, const Span& b) { return a < b.lo; });
                if (s != s_spans.begin() && addr < (--s)->hi) {
                    s->age = 100; // sent
                    begins(s->view, addr);
                    world_ends[s->view] = addr;
                    if (s_replaced.count(s->obj)) s_hidden.insert(addr);
                    else {
                        s_list[addr] = {-1, 0, s->obj, s->look};
                        s_models[s->obj].push_back(addr);
                        s_list[addr].ink = s->ink;
                        if (s->ink != s->obj) s_models[s->ink].push_back(addr);
                        const int m = hd_model_of(addr);
                        s_list[addr].model = m;
                        if (m >= 0) faces[m].push_back({order.size(), addr});
                        order.push_back({addr, s->obj});
                        if (bool sunk; hd_model_hill(addr, sunk)) { if (sunk) sunk_ones.push_back(addr); else hill = addr; }
                    }
                } else {
                    auto f = std::upper_bound(s_far.begin(), s_far.end(), addr, [](u32 a, const Far& b) { return a < b.lo; });
                    if (f != s_far.begin() && addr < (--f)->hi) {
                        f->age = 100;
                        if (f->kind == FAR_STRIP) s_list[addr].strip = true, s_list[addr].tile = -1;
                        else if (f->kind == FAR_KEPT) behind[f->view].push_back(addr);
                        else if (f->kind != FAR_GROUND || ground) s_hidden.insert(addr);
                        begins(f->view, addr);
                        world_ends[f->view] = addr;
                    }
                }
            }
        }
        if ((hdr & 0xFFFFFF) == 0xFFFFFF) break;
        addr = hdr & RAM_MASK & ~3u;
    }
    for (const auto& [number, last] : world_ends) s_world_ends.insert(last);
    for (const auto& [number, packets] : behind) {
        const auto view = began.find(number);
        if (view == began.end()) continue;
        s_held.insert(packets.begin(), packets.end());
        s_behind[view->second] = packets;
    }
    std::vector<int> veils;
    for (const auto& m : s_models)
        if (!m.second.empty() && s_list[m.second.front()].obj == m.first && see_through(m.second)) { // not by the ink of a part
            veils.push_back(m.first);
            for (u32 a : m.second) { s_list[a].veil = true; if (s_list[a].model >= 0) s_veiled.insert(s_list[a].model); }
        }
    for (auto m = faces.begin(); m != faces.end();) { // else the see-through ones do not count
        std::vector<Drawn>& f = m->second;
        const bool buddys_part = hd_model_group(m->first) && hd_model_arm(m->first) == HdArm::NO;
        if (buddys_part) { // it is the port's as a whole: the disc has one heel of a Stealth Buddy see-through while the rest is solid
            for (const Drawn& d : f) s_list[d.addr].veil = true; // drawn as if solid
        } else if (!s_veiled.count(m->first)) f.erase(std::remove_if(f.begin(), f.end(), [](const Drawn& d) { return mem_read32(0x80000000u | (d.addr + 4)) >> 24 & 2; }), f.end());
        m = f.empty() ? faces.erase(m) : std::next(m);
    }
    // the port's drawing goes where the model's last face went; a weapon's, which lies between a head and a hand, in the middle
    // and what goes around a body in two halves, before it and after
    bool flies = false;
    // the hill's ground, drawn whole where the first of its faces went: after what is under it (its ponds), before all that stands on it
    for (auto& m : faces) {
        if (hd_model_arm(m.first) != HdArm::GROUND) continue;
        bool high = true;
        int island = -1;
        for (const auto& o : faces) if (hd_model_arm(o.first) == HdArm::FIRST && hd_model_near(o.first)) island = o.first;
        if (island >= 0) high = hd_model_flies(island);
        std::vector<Drawn> own;
        std::vector<u32> under, over;
        std::map<int, std::vector<u32>> mounds;
        for (const Drawn& d : m.second) {
            const int what = hd_model_hill_face(m.first, d.addr);
            if (what == HILL_KEPT || what == HILL_UNDER) { s_list[d.addr].model = -1; if (what == HILL_UNDER) under.push_back(d.addr); continue; }
            if (what >= HILL_RAISED) mounds[what - HILL_RAISED].push_back(d.addr);
            own.push_back(d);
        }
        if (own.size() < 2) { m.second.clear(); continue; }
        size_t from = own[0].order;
        u32 anchor = own[0].addr;
        if (island >= 0 && faces[island].front().order > from) { from = faces[island].front().order; anchor = faces[island].front().addr; } // the island is under it
        std::vector<u32> water;
        for (size_t i = 0; i < order.size(); i++) {
            const u32 a = order[i].addr;
            if (hd_model_water(a)) water.push_back(a);
            else if (i < from && order[i].obj != 0 && hd_model_of(a) != m.first && hd_model_of(a) != island && hd_model_hill_part(a) && std::find(under.begin(), under.end(), a) == under.end()) over.push_back(a);
        }
        auto after = [&](u32 a) { if (a != anchor && s_held.insert(a).second) s_after[anchor].push_back(a); };
        after(own[0].addr);
        s_list[own[0].addr].turn = HdPacket::BED;
        for (u32 a : water) after(a);
        for (u32 a : under) after(a);
        const u32 top = own[1].addr;
        after(top);
        if (!high && island >= 0 && faces[island].size() > 2) { const u32 a = faces[island][2].addr; s_list[a].turn = HdPacket::COLLAR; after(a); }
        for (u32 a : over) after(a);
        s_list[top].turn = high ? HdPacket::WHOLE : HdPacket::FAR_SIDE;
        for (const auto& q : mounds) if (const u32 at = hd_model_hill_far(m.first, q.first) ? q.second.front() : q.second.back(); at != own[0].addr && at != top) s_list[at].turn = (HdPacket::Turn)(HdPacket::MOUND + q.first);
        if (high && own.size() > 2) for (size_t i = order.size(); i-- > 0;) if (const u32 a = order[i].addr, front = own[2].addr; hd_model_bowl(a)) { // the pad's bowl ends under the ground before it
            if (!s_list[front].turn && a != front && !s_held.count(front)) { s_list[front].turn = HdPacket::APRON; s_held.insert(front); s_after[a].push_back(front); }
            break;
        }
        if (hill) for (size_t i = order.size(); i-- > 0;) if (bool sunk; !s_held.count(order[i].addr) && hd_model_hill(order[i].addr, sunk)) { hill = order[i].addr; break; }
        m.second.clear();
    }
    std::vector<HdTurn> turns;
    for (const auto& m : faces) {
        if (m.second.empty()) continue;
        const std::vector<Drawn>& f = m.second;
        if (hd_model_joined(m.first) && faces.count(m.first - 1)) continue;
        const HdArm arm = hd_model_arm(m.first);
        if (arm == HdArm::FIRST && hill && f.size() > 1 && hd_model_near(m.first) && hd_model_flies(m.first)) {
            // the hill goes through the hole: all of the island, what is over the hole or under it, the island's near half, what stands on that
            flies = true;
            const size_t from = f.front().order;
            size_t to = from;
            std::vector<int> stands(order.size());
            for (size_t i = 0; i < order.size(); i++) {
                if (order[i].obj == order[from].obj) continue; // the island's own
                if ((stands[i] = hd_model_stands(m.first, order[i].addr)) == 1 && !s_held.count(order[i].addr)) to = std::max(to, i);
            }
            const auto later = [&](size_t i, size_t than) { if (s_held.insert(order[i].addr).second) s_after[order[than].addr].push_back(order[i].addr); };
            for (size_t i = 0; i < from; i++) if (stands[i] == 1) later(i, from);
            s_list[f.front().addr].turn = HdPacket::FAR_SIDE;
            s_list[f[1].addr].turn = HdPacket::NEAR_OPEN;
            later(f[1].order, to);
            for (size_t i = 0; i < to; i++) if (stands[i] == 2) later(i, to);
        } else if (arm == HdArm::FIRST && hill && f.size() > 1 && hd_model_near(m.first)) { // its collar: the near half when the hill is there
            s_list[f.front().addr].turn = HdPacket::FAR_SIDE;
            s_list[f[1].addr].turn = HdPacket::NEAR_SIDE;
            s_held.insert(f[1].addr);
            s_after[hill].push_back(f[1].addr);
        } else if (arm == HdArm::BELT && f.size() > 1) { turns.push_back({m.first, f.front().order, HdPacket::FAR_SIDE}); turns.push_back({m.first, f.back().order, HdPacket::NEAR_SIDE}); }
        else turns.push_back({m.first, (arm == HdArm::FIRST ? f.front() : arm != HdArm::NO && arm != HdArm::LAST ? f[f.size() / 2] : f.back()).order, HdPacket::WHOLE});
        if (arm == HdArm::LAST) hold_rider(order, m.first, f);
    }
    hd_model_order(turns);
    for (const HdTurn& t : turns) { const u32 a = order[t.at].addr; s_list[a].turn = t.turn; s_turns[a].push_back(t); }
    if (!flies) s_hidden.insert(sunk_ones.begin(), sunk_ones.end());
    hd_model_sent();
    if (ground)
        for (auto t = s_trees.begin(); t != s_trees.end();) {
            hd_ground_tree(t->second.x, t->second.z, t->second.size);
            t = t->second.size > 0 ? std::next(t) : s_trees.erase(t);
        }
    std::unordered_map<int, size_t> in;
    hd_fx_inside([&](u32 at, int obj) { size_t& i = in[obj]; i = std::max(i, effects[at]); });
    if (hd_ink() > 0) hold_models(order, in);
    for (int obj : veils) { // all of one at a time, where its last face is: it is drawn whole, then what was there comes through
        const std::vector<u32>& p = s_models[obj];
        const u32 last = p.back();
        for (u32 a : p) {
            s_veils[a] = {p.front(), last};
            if (a == last) continue;
            if (!s_held.insert(a).second) for (auto& w : s_after) w.second.erase(std::remove(w.second.begin(), w.second.end(), a), w.second.end());
            s_before[last].push_back(a);
        }
        for (Hold& h : s_holds) if (h.obj == obj) h.last = last;
    }
    // the story map's first packet may be one of those that wait: the backdrop does not wait with it
    std::unordered_map<u32, HdView> backs;
    for (const auto& b : s_begins) {
        u32 at = b.first;
        while (s_held.count(at) || !(mem_read32(0x80000000u | at) >> 24)) {
            const u32 next = mem_read32(0x80000000u | at) & 0xFFFFFF;
            if (next == 0xFFFFFF) break;
            at = next & RAM_MASK & ~3u;
        }
        backs[at] = b.second;
    }
    s_begins.swap(backs);
    auto of_model = [&](int obj) { auto m = s_models.find(obj); return m == s_models.end() || m->second.empty() ? std::pair<u32, u32>{0, 0} : std::pair<u32, u32>{m->second.front(), m->second.back()}; };
    hd_fx_sent(of_model, [&](int view, int tile) { auto q = tiles.find(view * 16384 + tile); return q == tiles.end() ? 0u : q->second; },
        [&](u32 at, const int (&b)[4]) { // a model held for later than that, and in the way
            const size_t i = effects[at];
            size_t until = 0;
            u32 last = at;
            for (const Hold& h : s_holds)
                if (h.first < i && h.until > i && h.until >= until && h.box.x0 <= b[2] && h.box.x1 >= b[0] && h.box.y0 <= b[3] && h.box.y1 >= b[1]) {
                    last = h.last; // of two that wait for the same packet the later one is drawn last
                    until = h.until;
                }
            return last;
        },
        [&](const std::vector<int>& objs) { // the first packet of the one of these drawn first
            std::pair<size_t, size_t> best{~(size_t)0, 0};
            u32 at = 0;
            for (int o : objs) {
                const auto m = s_models.find(o);
                if (m == s_models.end() || m->second.empty()) continue;
                std::pair<size_t, size_t> when{0, 0};
                for (size_t i = 0; i < s_holds.size(); i++) if (s_holds[i].obj == o) when = {s_holds[i].until, i + 1};
                if (!when.second) while (when.first < order.size() && order[when.first].obj != o) when.first++;
                if (when < best) { best = when; at = m->second.front(); }
            }
            return at;
        });
    // what is left belongs to the next list, built meanwhile in the other buffer, or was never sent
    for (auto g = s_written.begin(); g != s_written.end();) g = ++g->second.age > 2 ? s_written.erase(g) : std::next(g);
    s_spans.erase(std::remove_if(s_spans.begin(), s_spans.end(), [](Span& s) { return ++s.age > 2; }), s_spans.end());
    s_far.erase(std::remove_if(s_far.begin(), s_far.end(), [](Far& s) { return ++s.age > 2; }), s_far.end());
}

const std::vector<HdTurn>& hd_src_turns(u32 addr) {
    static const std::vector<HdTurn> none;
    const auto t = s_turns.find(addr);
    return t == s_turns.end() ? none : t->second;
}
HdPacket hd_src_packet(u32 addr) {
    if (!s_list.empty()) {
        auto p = s_list.find(addr);
        if (p != s_list.end()) return p->second;
    }
    return {-1, 0, 0};
}

// Trees and rocks as in the pictures: flat faces in one colour, lighter where the light falls. The game's light on the
// face (grey, about 0x3C in the shade to 0x74) says how light.
void hd_plain_face(int look, bool small, int light, u8 (&rgb)[3], int obj) {
    static const u8 COLOR[][2][3] = {{{4, 78, 31}, {7, 150, 58}}, {{80, 39, 27}, {124, 61, 41}}, {{40, 30, 26}, {78, 58, 47}},
                                     {{104, 58, 27}, {174, 100, 48}}, {{96, 100, 105}, {158, 165, 172}}, {{168, 176, 188}, {244, 247, 250}}};
    const int c = look == LOOK_CROWN ? 0 : look == LOOK_STUMP && small ? 2 : look == LOOK_ROCK ? 3 : look != LOOK_SNOW_ROCK ? 1 : small ? 5 : 4; // small: a stump's burnt top, the snow on top
    const float t = std::clamp((float)(light - 0x3C) / (0x74 - 0x3C), 0.f, 1.f);
    if (const auto w = s_woods.find(obj); c == 1 && w != s_woods.end()) { // a tree's own wood
        for (int k = 0; k < 3; k++) rgb[k] = (u8)((w->second >> (16 - k * 8) & 255) * (0.62f + 0.38f * t) + 0.5f);
        return;
    }
    for (int k = 0; k < 3; k++) rgb[k] = (u8)(COLOR[c][0][k] + (COLOR[c][1][k] - COLOR[c][0][k]) * t + 0.5f);
}

// a crown's colour at x, y of its box on the screen: light from the upper left, a deep green below, a little light back
void hd_crown(float x, float y, u8 (&rgb)[3]) {
    static const float C[5][4] = {{0.f, 150, 236, 130}, {0.22f, 76, 196, 76}, {0.5f, 28, 150, 44}, {0.85f, 8, 104, 34}, {1.15f, 14, 112, 44}};
    const float d = std::hypot((x - 0.36f) * 1.15f, y - 0.24f);
    int i = 1;
    while (i < 4 && d > C[i][0]) i++;
    const float t = std::clamp((d - C[i - 1][0]) / (C[i][0] - C[i - 1][0]), 0.f, 1.f);
    for (int k = 0; k < 3; k++) rgb[k] = (u8)(C[i - 1][k + 1] + (C[i][k + 1] - C[i - 1][k + 1]) * t + 0.5f);
}

HdPaint hd_src_paint(int obj) {
    const auto found = s_paints.find(obj);
    return found == s_paints.end() ? HdPaint{} : found->second;
}
bool hd_src_plant(int obj) { return s_plants.count(obj) != 0; }
int hd_src_fruit(int obj) { auto f = s_fruits.find(obj); return f == s_fruits.end() ? 0 : f->second; }

bool hd_src_ink_due(int obj) { return s_inked.insert(obj).second; }

bool hd_src_held(u32 addr) { return !s_held.empty() && s_held.count(addr); }

const std::vector<u32>& hd_src_after(u32 addr) {
    if (s_after.empty()) return NONE;
    auto a = s_after.find(addr);
    return a == s_after.end() ? NONE : a->second;
}

const std::vector<u32>& hd_src_before(u32 addr) {
    if (s_before.empty()) return NONE;
    auto b = s_before.find(addr);
    return b == s_before.end() ? NONE : b->second;
}
const u32* hd_src_veil(u32 addr) {
    if (s_veils.empty()) return nullptr;
    auto v = s_veils.find(addr);
    return v == s_veils.end() ? nullptr : v->second.data();
}
bool hd_src_veiled(int which) { return s_veiled.count(which) != 0; }

const std::vector<u32>& hd_src_model(int obj) { return s_models[obj]; }

// One return hook a routine: the ends of the HD look's and of the HUD's or the marks' (recomp/region_pal.inc)
void hd_all_view_end(CPU* c) { hud_src_view_end(); hd_word_view_end(c); hd_src_view_end(c); }
void hd_all_puff_end(CPU* c) { hd_over_puff_end(c); hd_fx_puff_end(c); }
void hd_all_sight_end(CPU* c) { hd_over_sight_end(c); hd_fx_sight_end(c); }
