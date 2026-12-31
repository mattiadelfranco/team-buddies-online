// hd_back.cpp - trial of the HD look (TB_HD): what lies beyond the map's rim. The game draws a grid of shaded cells there,
// fixed on the screen (or stars), and a brown strip under the rim when the camera is outside. In their place: a wall with a
// picture (sfondo-<world>.png in the TB_HD folder, a strip that repeats sideways; sfondo.png where that is missing) around
// the map, close to its rim. Where the camera is outside there is no wall: rows of bushes in the colours of the map's world.
// Placed by the game's own camera, read when a view's drawing begins (battle_views.cpp).
// A virtual map keeps the game's sky, and has earth under its rim (scene_rim.cpp).
#include "game/hd/models/hd_kept.h"
#include "hd_paint.h"
#include "hd_world.h"
#include "game/battle/memory/game_records.h"
#include "game/recompiled/region.h"
#include "shared/tbmap.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>

extern u64 g_dbg_frames;

namespace {

const u32 VERTICES = ra(0x800BB3E4u), GROUND = ra(0x800BB3F4u); // -> the ground's vertices, the tile table
const u32 X0 = ra(0x800BE008u), Z0 = ra(0x800BE010u), X1 = ra(0x800BE01Cu), Z1 = ra(0x800BE024u); // the map's rim, 512 a square

// in squares, heights up from the ground's level
const double OUT = 0.25, FOOT = 0.6, WIDE = 48, HIGH = 12; // the wall beyond the rim, its foot, the picture's size above that: what it has more goes below
const double DEEP_DOWN = 12;                              // how far what has no picture goes on down
const double PAST = 24;                                   // how far a wall goes on past its corner where the camera is outside there
const int ROWS = 12;                                      // of bushes, where the wall is left out
const double HALF = 0.7;                                  // of the way from one bush to the next, and a little
const int BEND = 12;                                      // steps of a corner's quarter circle

struct Rim { double in[2], out[2], along, away[2]; }; // a point of the rim, of the wall, its place along it (0..1), outwards
struct Clip { double x, y, w; };

void side(std::vector<Rim>& r, double x, double z, double dx, double dz, int n, double turn) {
    for (int i = 0; i <= n; i++) r.push_back({{x + dx * i, z + dz * i}, {x + dx * i + dz * OUT, z + dz * i - dx * OUT}, 0, {dz, -dx}});
    for (int i = 1; i < BEND; i++) {
        const double q = turn + std::acos(-1.0) / 2 * i / BEND, c = std::cos(q), s = std::sin(q);
        r.push_back({{x + dx * n, z + dz * n}, {x + dx * n + OUT * c, z + dz * n + OUT * s}, 0, {c, s}});
    }
}

const std::vector<Rim>& rim(int& repeats) {
    static std::vector<Rim> r;
    static int was[4], times, of;
    const int b[4] = {(s16)mem_read16(X0), (s16)mem_read16(Z0), (s16)mem_read16(X1), (s16)mem_read16(Z1)};
    if (r.empty() || of != hd_side() || !std::equal(b, b + 4, was)) {
        of = hd_side();
        std::copy(b, b + 4, was);
        r.clear();
        int q[4];
        for (int k = 0; k < 4; k++) q[k] = std::clamp(b[k] / 512 + hd_mid(), 0, hd_side());
        const int w = std::max(1, q[2] - q[0]), h = std::max(1, q[3] - q[1]);
        const double right = std::acos(-1.0) / 2;
        side(r, q[0], q[1], 1, 0, w, -right);
        side(r, q[0] + w, q[1], 0, 1, h, 0);
        side(r, q[0] + w, q[1] + h, -1, 0, w, right);
        side(r, q[0], q[1] + h, 0, -1, h, 2 * right);
        r.push_back(r[0]);
        double l = 0;
        for (size_t i = 1; i < r.size(); i++) r[i].along = l += std::hypot(r[i].out[0] - r[i - 1].out[0], r[i].out[1] - r[i - 1].out[1]);
        for (size_t i = 1; i < r.size(); i++) r[i].along /= l;
        times = std::max(1, (int)std::lround(l / WIDE));
    }
    repeats = times;
    return r;
}

double high(const double (&at)[2]) { return -(s16)mem_read16(mem_read32(VERTICES) + (u32)((int)at[1] * (hd_side() + 1) + (int)at[0]) * 8) / 512.0; }

// the bushes where there is no wall
enum { DEEP, BAND, EVEN, FADE, SKY };
const struct World { const char* name; u8 c[5][3]; } WORLDS[HD_WORLDS] = { // their line, light band, body and middle; the picture's top
    {"green", {{2, 86, 52}, {40, 196, 132}, {4, 158, 96}, {4, 134, 80}, {75, 187, 208}}},
    {"woods", {{5, 60, 38}, {47, 158, 104}, {12, 122, 72}, {10, 99, 60}, {63, 169, 184}}},
    {"snow", {{127, 176, 210}, {255, 255, 255}, {233, 244, 251}, {214, 233, 246}, {124, 198, 230}}},
    {"desert", {{168, 108, 10}, {255, 226, 122}, {242, 192, 42}, {230, 172, 24}, {73, 185, 204}}},
    {"jungle", {{23, 72, 24}, {124, 186, 64}, {60, 140, 40}, {46, 118, 34}, {63, 167, 160}}},
    {"temple", {{2, 86, 58}, {92, 207, 106}, {31, 166, 72}, {20, 140, 60}, {75, 187, 208}}},
    {"space", {{76, 56, 28}, {220, 191, 132}, {184, 150, 94}, {156, 124, 72}, {26, 20, 64}}},
};
int s_world = -1; // the picture the renderer has
double s_tall = HIGH; // ... its height in squares, by its proportions
bool s_own;       // a virtual map: the game's sky
bool load(const std::string& name) {
    std::ifstream f(hd_file(name.c_str()), std::ios::binary);
    const std::vector<u8> png((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    tbmap::Image img;
    if (png.empty() || !tbmap::png_read(png.data(), png.size(), img, 8192)) return false;
    if (hd_env_toned()) for (u32& c : img.rgba) {
        u8 q[3] = {(u8)c, (u8)(c >> 8), (u8)(c >> 16)};
        hd_env_tone(q[0], q[1], q[2]);
        c = (c & 0xFF000000u) | q[0] | (u32)q[1] << 8 | (u32)q[2] << 16;
    }
    if (!g_renderer->hd_back_picture(img.rgba.data(), img.w, img.h)) return false;
    s_tall = std::max(HIGH, WIDE * img.h / img.w);
    return true;
}

bool show(int world) {
    const auto t0 = std::chrono::steady_clock::now();
    for (const std::string& name : {std::string("sfondo-") + WORLDS[world].name + ".png", std::string("sfondo.png")}) {
        if (!load(name)) continue;
        s_world = world;
        plog("hd backdrop: %s, %s, %.0f ms\n", WORLDS[world].name, name.c_str(), std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
        return true;
    }
    return false;
}

// The world of the map loaded, HD_VIRTUAL for a virtual one
int world_of_map() {
    const u32 tiles = mem_read32(GROUND);
    return tiles && mem_read32(VERTICES) ? std::max(hd_land_world(tiles), 0) : (int)HD_GREEN;
}

} // namespace

bool hd_back_on() {
    static int on = -1;
    if (on < 0) {
        const int world = hd_on() ? world_of_map() : (int)HD_GREEN;
        on = hd_on() && show(world == HD_VIRTUAL ? (int)HD_GREEN : world);
        if (hd_on() && !on) plog("hd backdrop: no picture, or not with this renderer\n");
    }
    return on != 0;
}

int hd_back_world() { return s_world; }
bool hd_back_own() { return s_own; }

// Another map takes the backdrop of its own world
static void look_at_map() {
    const u32 tiles = mem_read32(GROUND), vertices = mem_read32(VERTICES);
    if (!tiles || !vertices) return;
    // another map: a while without a battle's picture (loading, a menu), or most of the heights or of the pictures are others
    static std::vector<u32> old;
    static u64 last;
    if (!old.empty() && last == g_dbg_frames) return; // another view of the same picture
    std::vector<u32> now;
    const u32 corners = (u32)((hd_side() + 1) * (hd_side() + 1)), squares = (u32)(hd_side() * hd_side());
    now.reserve(corners + squares);
    for (u32 i = 0; i < corners; i++) now.push_back(mem_read16(vertices + i * 8));
    for (u32 i = 0; i < squares; i++) now.push_back(mem_read16(tiles + i * 16 + 2) | (u32)mem_read16(tiles + i * 16 + 6) << 16);
    int moved = 0, changed = 0;
    if (old.size() == now.size()) for (size_t i = 0; i < now.size(); i++) (i < corners ? moved : changed) += now[i] != old[i];
    const bool other = old.size() != now.size() || g_dbg_frames - last > 25 || moved > (int)corners / 5 || changed > (int)squares / 2;
    last = g_dbg_frames;
    if (!other) return;
    old.swap(now);
    const int world = world_of_map();
    s_own = world == HD_VIRTUAL;
    if (s_own) plog("hd backdrop: virtual map, the game's sky\n");
    else if (world != s_world) show(world);
}

// Its colours are made when the level is loaded (ENG 80097090)
static HdOwnSky game_sky(u32 part_of_screen) {
    constexpr int ROUNDED_UP = 7;              // the cells reach the end of what is seen of the view, and mostly a little beyond
    const u32 COLOURS = ra(0x800C00E8u);
    HdOwnSky sky;
    sky.cell_wide = (view_picture::shown_wide(part_of_screen) + ROUNDED_UP) / HD_SKY_CELLS;
    sky.cell_high = (view_picture::shown_high(part_of_screen) + ROUNDED_UP) / HD_SKY_CELLS;
    for (u32 i = 0; i < sky.colours.size(); i++) sky.colours[i] = mem_read32(COLOURS + i * 4);
    return sky;
}

void hd_back_note(u32 part_of_screen, HdView& view) {
    if (!hd_back_on()) return;
    look_at_map();
    view.backdrop = true;
    if (s_own) view.own_sky = game_sky(part_of_screen);
}

// The game's sky as it draws it: 8 x 8 shaded cells fixed on the screen, cut in two as it cuts them. The whole of it: the game
// leaves out the cells its own 4:3 picture would not show, and in 16:9 these showed what an older picture had left there.
static void own_sky(const HdOwnSky& sky, std::vector<HdBackVertex>& o) {
    o.clear();
    for (int x = 0; x < HD_SKY_CELLS; x++) for (int y = 0; y < HD_SKY_CELLS; y++) {
        auto at = [&](int i, int j) {
            const u32 c = sky.colours[(size_t)((y + j) * (HD_SKY_CELLS + 1) + x + i)];
            return HdBackVertex{(float)((x + i) * sky.cell_wide), (float)((y + j) * sky.cell_high), 1, 0, 0, {(u8)c, (u8)(c >> 8), (u8)(c >> 16)}, -1};
        };
        const int l = x < HD_SKY_CELLS / 2 ? 0 : 1; // the cut leans the other way on the right
        for (const auto& v : {at(l, 0), at(1 - l, 0), at(l, 1), at(1 - l, 0), at(l, 1), at(1 - l, 1)}) o.push_back(v);
    }
}

// What stands around the map keeps its place in the world, so it is made once and lies in the graphics card's memory (hd_kept.h):
// a picture only picks which pieces of it are seen. Made anew for another map, world or picture; where an explosion lowers the
// rim, the bushes there alone.
namespace {
const int STEPS = 14, LAYERS = 4, BUSH_POINTS = LAYERS * (STEPS + 4), BUSH_CORNERS = LAYERS * (STEPS * 3 + 6);
const double THICK[LAYERS] = {0, 0.07, 0.22, 0.5}; // line, light band, body, middle: one in the other, all with a straight way down
const double PI = std::acos(-1.0);
struct Range { u32 from, n; };
struct Piece { Rim a, b; Range wall, deep; }; // of the wall, and what goes on down below it
struct Bush { int row, n; size_t i; double t, x, z, dx, dz, size, up; bool whole; Range strip; }; // i: beside the rim's piece from i - 1 to i, t from its start. whole: nothing of it is above the rim. strip: else what is below
struct Around {
    std::vector<double> key;       // what it was made for
    std::vector<double> heights;   // of the rim's points
    std::vector<double> way;       // of the rim's points, along it
    std::vector<Piece> pieces;     // from the rim's point i to i + 1
    Piece past[4][2];              // where a side goes on past its corners
    size_t from[4], to[4]; int sides = 0; // the four sides, without the bends between them
    std::vector<Bush> bushes;
    size_t bush_points = 0; u32 bush_order = 0;
    HdSolid solid, strip;          // strip: the bushes cut along the rim
    bool strip_old = true;
    u8 tint[5][3];
} s_around;

void corner_at(HdSolid& o, double x, double z, double up, const u8 (&rgb)[3]) {
    o.points.push_back(solid_point({(float)((x - hd_mid()) * 512), (float)(-up * 512), (float)((z - hd_mid()) * 512)}, {0, 0, 0}, {0, 0, 0}, rgb, 1, SOLID_OWN | SOLID_DARK));
}
void quad(HdSolid& o) { const u32 n = (u32)o.points.size() - 4; for (const u32 k : {0, 1, 2, 2, 1, 3}) o.order.push_back(n + k); } // of the last four

void make_deep(Piece& p, double foot) {
    HdSolid& o = s_around.solid;
    p.deep = {(u32)o.order.size(), 6};
    for (const double up : {foot, foot - DEEP_DOWN}) for (const Rim* r : {&p.a, &p.b}) corner_at(o, r->out[0], r->out[1], up, s_around.tint[EVEN]);
    quad(o);
}
void make_wall(Piece& p, int cells, double foot) {
    HdSolid& o = s_around.solid;
    p.wall.from = (u32)o.order.size();
    const double from = p.a.along * cells, to = p.b.along * cells;
    for (double u = from; u < to - 1e-9;) { // the picture is read in cells: cut where they meet
        const double e = std::min(to, std::floor(u + 1e-9) + 1), s0 = (u - from) / (to - from), s1 = (e - from) / (to - from);
        const int column = (int)std::floor(u + 1e-9), cell = HD_BACK_COLUMNS - 1 - (column % HD_BACK_COLUMNS + HD_BACK_COLUMNS) % HD_BACK_COLUMNS; // seen from inside, the way round runs leftwards
        const float u0 = (float)(1 - (u - column)), u1 = (float)(1 - (e - column));
        for (int row = 0; row < 2; row++) {
            const double top = foot + s_tall - row * s_tall / 2, low = top - s_tall / 2;
            for (int k = 0; k < 4; k++) {
                const double s = k & 1 ? s1 : s0, up = k & 2 ? top : low, x = p.a.out[0] + (p.b.out[0] - p.a.out[0]) * s, z = p.a.out[1] + (p.b.out[1] - p.a.out[1]) * s;
                o.points.push_back(solid_point({(float)((x - hd_mid()) * 512), (float)(-up * 512), (float)((z - hd_mid()) * 512)}, {k & 1 ? u1 : u0, k & 2 ? 0.f : 1.f, 0}, {0, 0, 0},
                                               {(u8)(cell + row * HD_BACK_COLUMNS), 0, 0}, 1, SOLID_PICTURE));
            }
            quad(o);
        }
        u = e;
    }
    p.wall.n = (u32)o.order.size() - p.wall.from;
}

double bush_up(const std::vector<Rim>& r, const Bush& b) { // how high it stands: by the rim beside it
    const std::vector<double>& h = s_around.heights, & way = s_around.way;
    const double l = std::hypot(r[b.i].in[0] + r[b.i].away[0] * 0.02 - r[b.i - 1].in[0] - r[b.i - 1].away[0] * 0.02, r[b.i].in[1] + r[b.i].away[1] * 0.02 - r[b.i - 1].in[1] - r[b.i - 1].away[1] * 0.02);
    double up = h[b.i - 1] + (h[b.i] - h[b.i - 1]) * b.t / l + 0.55 - b.row * 0.62 - 0.25 * (hdp::dice(b.row, b.n) % 100) / 100;
    if (b.row) return up;
    size_t first = b.i, last = b.i; // the rim's pieces beside it
    while (first > 1 && way[first - 1] - way[b.i - 1] - b.t >= -HALF) first--;
    while (last + 1 < r.size() && way[last] - way[b.i - 1] - b.t <= HALF) last++;
    for (size_t j = first; j <= last; j++) { // not below the rim beside its middle, however steep that is
        const double from = way[j - 1] - way[b.i - 1] - b.t, to = way[j] - way[b.i - 1] - b.t;
        if (to - from < 1e-6 || from > HALF || to < -HALF) continue;
        for (int k = 0; k <= 8; k++) {
            const double off = std::clamp(from + (to - from) * k / 8, -HALF, HALF);
            up = std::max(up, h[j - 1] + (h[j] - h[j - 1]) * (off - from) / (to - from) + b.size - std::sqrt(b.size * b.size - off * off) + 0.04);
        }
    }
    return up;
}
void bush_shape(const Bush& b, HdSolid& o) { // BUSH_POINTS more
    for (int c = 0; c < LAYERS; c++) {
        const double k = b.size - THICK[c], mid = b.up - b.size;
        const u8 (&rgb)[3] = s_around.tint[c];
        corner_at(o, b.x, b.z, mid, rgb);
        for (int q = 0; q <= STEPS; q++) corner_at(o, b.x + b.dx * k * std::cos(PI * q / STEPS), b.z + b.dz * k * std::cos(PI * q / STEPS), mid + k * std::sin(PI * q / STEPS), rgb);
        for (const double e : {-k, k}) corner_at(o, b.x + b.dx * e, b.z + b.dz * e, mid - DEEP_DOWN, rgb);
    }
}

void make_strip(const std::vector<Rim>& r) { // the bushes once more, cut along the rim, to be drawn over the ground
    HdSolid& o = s_around.strip;
    const std::vector<double>& h = s_around.heights;
    o.points.clear(); o.order.clear();
    std::vector<double> whole, cut, rest;
    for (Bush& b : s_around.bushes) {
        struct Beside { double s0, s1, h0, slope; };
        std::vector<Beside> beside; // the rim's pieces it reaches, in a line with its own
        const Rim& a = r[b.i - 1];
        for (size_t j = b.i > 4 ? b.i - 4 : 1; j < std::min(r.size(), b.i + 4); j++) {
            const Rim& e = r[j - 1], & f = r[j];
            const double s0 = (e.in[0] - a.in[0]) * b.dx + (e.in[1] - a.in[1]) * b.dz - b.t, s1 = (f.in[0] - a.in[0]) * b.dx + (f.in[1] - a.in[1]) * b.dz - b.t;
            if (std::fabs((e.in[0] - a.in[0]) * b.dz - (e.in[1] - a.in[1]) * b.dx) > 1e-6 || std::fabs((f.in[0] - a.in[0]) * b.dz - (f.in[1] - a.in[1]) * b.dx) > 1e-6 || s1 - s0 < 1e-6) continue;
            beside.push_back({s0, s1, h[j - 1] - (b.up - b.size), (h[j] - h[j - 1]) / (s1 - s0)});
        }
        double reach = -b.size;
        b.whole = true;
        for (const Beside& e : beside) {
            if (e.s1 <= -b.size || e.s0 >= b.size) continue;
            if (e.s0 > reach + 1e-6) b.whole = false;
            reach = std::max(reach, e.s1);
            for (int k = 0; k <= 16 && b.whole; k++) {
                const double u = std::clamp(e.s0 + (e.s1 - e.s0) * k / 16, -b.size, b.size);
                if (std::sqrt(b.size * b.size - u * u) > e.h0 + e.slope * (u - e.s0) - 0.02) b.whole = false;
            }
        }
        if (reach < b.size - 1e-6) b.whole = false;
        b.strip = {(u32)o.order.size(), 0};
        if (b.whole) continue;
        for (int c = 0; c < LAYERS; c++) {
            const double k = b.size - THICK[c];
            whole = {k, -DEEP_DOWN, k, 0}; // along the side from its middle, up from there
            for (int q = 1; q < STEPS; q++) { whole.push_back(k * std::cos(PI * q / STEPS)); whole.push_back(k * std::sin(PI * q / STEPS)); }
            for (const double e : {-k, 0.0, -k, -DEEP_DOWN}) whole.push_back(e);
            for (const Beside& e : beside) {
                cut = whole;
                for (int side = 0; side < 3; side++) {
                    auto in = [&](size_t n) { const double u = cut[n], v = cut[n + 1]; return side == 0 ? u - e.s0 : side == 1 ? e.s1 - u : e.h0 + e.slope * (u - e.s0) - v; };
                    rest.clear();
                    for (size_t n = 0; n < cut.size(); n += 2) {
                        const size_t m = (n + 2) % cut.size();
                        const double p = in(n), q = in(m);
                        if (p >= 0) { rest.push_back(cut[n]); rest.push_back(cut[n + 1]); }
                        if ((p >= 0) != (q >= 0)) for (size_t g = 0; g < 2; g++) rest.push_back(cut[n + g] + (cut[m + g] - cut[n + g]) * p / (p - q));
                    }
                    cut.swap(rest);
                }
                const u32 first = (u32)o.points.size();
                for (size_t n = 0; n < cut.size(); n += 2) corner_at(o, b.x + b.dx * cut[n], b.z + b.dz * cut[n], b.up - b.size + cut[n + 1], s_around.tint[c]);
                for (u32 n = 2; n < cut.size() / 2; n++) for (const u32 m : {0u, n - 1, n}) o.order.push_back(first + m);
            }
        }
        b.strip.n = (u32)o.order.size() - b.strip.from;
    }
    if (o.order.empty()) { corner_at(o, 0, 0, 0, s_around.tint[0]); o.order.push_back(0); }
    o.done();
    s_around.strip_old = false;
}

void make_around(const std::vector<Rim>& r, int cells) {
    Around& w = s_around;
    std::memcpy(w.tint, WORLDS[std::max(s_world, 0)].c, sizeof w.tint);
    for (auto& c : w.tint) hd_env_tone(c[0], c[1], c[2]);
    w.way = {0};
    for (size_t i = 1; i < r.size(); i++) w.way.push_back(w.way.back() + std::hypot(r[i].in[0] - r[i - 1].in[0], r[i].in[1] - r[i - 1].in[1]));
    w.sides = 0;
    for (size_t i = 1; i < r.size() && w.sides < 4; i++) {
        if (r[i].away[0] != r[i - 1].away[0] || r[i].away[1] != r[i - 1].away[1]) continue;
        w.from[w.sides] = i - 1;
        while (i + 1 < r.size() && r[i + 1].away[0] == r[i].away[0] && r[i + 1].away[1] == r[i].away[1]) i++;
        w.to[w.sides++] = i;
    }
    const double foot = FOOT + HIGH - s_tall;
    w.solid.points.clear(); w.solid.order.clear();
    w.pieces.clear();
    for (size_t i = 1; i < r.size(); i++) w.pieces.push_back({r[i - 1], r[i], {}, {}});
    for (int k = 0; k < w.sides && w.sides == 4; k++) for (const int end : {-1, 1}) {
        const Rim& a = r[w.from[k]], & b = r[w.to[k]];
        const double l = std::hypot(b.out[0] - a.out[0], b.out[1] - a.out[1]);
        Rim c = end < 0 ? a : b;
        for (int g = 0; g < 2; g++) c.out[g] += (b.out[g] - a.out[g]) / l * PAST * end;
        c.along += end * PAST * (b.along - a.along) / l;
        w.past[k][end > 0] = {end < 0 ? c : a, end < 0 ? a : c, {}, {}};
        if (end > 0) w.past[k][1].a = b;
    }
    auto all = [&](const auto& make) { // those past the corners first, as they are drawn
        if (w.sides == 4) for (auto& p : w.past) for (Piece& q : p) make(q);
        for (Piece& q : w.pieces) make(q);
    };
    all([&](Piece& p) { make_deep(p, foot); });
    all([&](Piece& p) { make_wall(p, cells, foot); });
    w.bush_points = w.solid.points.size();
    w.bush_order = (u32)w.solid.order.size();
    w.bushes.clear();
    for (int row = 0; row < ROWS; row++) {
        const double out = 0.02;
        double next = row & 1 ? 0.6 : 0, at = 0;
        int n = row * 37;
        for (size_t i = 1; i < r.size(); i++) {
            const Rim& a = r[i - 1], & b = r[i];
            const double ax = a.in[0] + a.away[0] * out, az = a.in[1] + a.away[1] * out, bx = b.in[0] + b.away[0] * out, bz = b.in[1] + b.away[1] * out;
            const double l = std::hypot(bx - ax, bz - az);
            if (l < 1e-6) continue;
            const double dx = (bx - ax) / l, dz = (bz - az) / l;
            for (; next < at + l; next += 1.2, n++) {
                const double t = next - at;
                w.bushes.push_back({row, n, i, t, ax + dx * t, az + dz * t, dx, dz, 0.95 + 0.4 * (hdp::dice(n, row) % 100) / 100, 0, false, {}});
                Bush& q = w.bushes.back();
                q.up = bush_up(r, q);
                const u32 first = (u32)w.solid.points.size();
                bush_shape(q, w.solid);
                for (u32 c = 0; c < LAYERS; c++) {
                    const u32 o = first + c * (STEPS + 4), low = o + STEPS + 2;
                    for (u32 s = 1; s <= STEPS; s++) for (const u32 k : {o, o + s, o + s + 1}) w.solid.order.push_back(k);
                    for (const u32 k : {o + STEPS + 1, o + 1, low, low, o + 1, low + 1}) w.solid.order.push_back(k);
                }
            }
            at += l;
        }
    }
    w.solid.done();
    w.strip_old = true;
}

void around_now(const std::vector<Rim>& r, int cells) { // as the map, its world and its rim's heights are now
    Around& w = s_around;
    static std::vector<double> key, heights;
    key = {(double)s_world, s_tall, (double)cells, (double)hd_mid()};
    heights.clear();
    for (const Rim& p : r) { for (const double e : {p.in[0], p.in[1]}) key.push_back(e); heights.push_back(high(p.in)); }
    if (key != w.key) {
        w.key = key;
        w.heights = heights;
        make_around(r, cells);
        return;
    }
    if (heights == w.heights) return;
    w.heights = heights;
    w.strip_old = true;
    HdSolid one;
    for (size_t k = 0; k < w.bushes.size(); k++) {
        Bush& b = w.bushes[k];
        const double up = bush_up(r, b);
        if (up == b.up) continue;
        b.up = up;
        one.points.clear();
        bush_shape(b, one);
        const size_t at = w.bush_points + k * BUSH_POINTS;
        std::copy(one.points.begin(), one.points.end(), w.solid.points.begin() + (std::ptrdiff_t)at);
        w.solid.changed.push_back({(u32)at, (u32)BUSH_POINTS});
    }
    if (w.solid.changed.size() > 256) w.solid.done(); // no card empties it, or all of it is others
}
} // namespace

// `box`: the part of the screen drawn on, in the camera's coordinates
static void seen_around(const HdView& cam, const double (&box)[4], HdShown& out) {
    int repeats;
    const std::vector<Rim>& r = rim(repeats);
    Around& w = s_around;
    around_now(r, repeats * HD_BACK_COLUMNS);
    out.clear();
    HdBodySeen seen = {};
    for (int i = 0; i < 3; i++) for (int k = 0; k < 4; k++) seen.m[i][k] = (float)cam.m[i][k];
    seen.screen[2] = seen.screen[3] = 1;
    out.seen.push_back(seen);
    auto see = [&](double x, double z, double up) {
        const double p[4] = {(x - hd_mid()) * 512, -up * 512, (z - hd_mid()) * 512, 1};
        double v[3];
        for (int i = 0; i < 3; i++) v[i] = cam.m[i][0] * p[0] + cam.m[i][1] * p[1] + cam.m[i][2] * p[2] + cam.m[i][3];
        return Clip{v[0], v[1], v[2]};
    };
    auto hidden = [&](const Clip* c, int n) { // all beyond one side of the box
        int all = 31;
        for (int k = 0; k < n; k++)
            all &= (c[k].x < box[0] * c[k].w ? 1 : 0) | (c[k].x > box[2] * c[k].w ? 2 : 0) | (c[k].y < box[1] * c[k].w ? 4 : 0) |
                   (c[k].y > box[3] * c[k].w ? 8 : 0) | (c[k].w <= 0 ? 16 : 0);
        return all != 0;
    };
    auto draw = [&](const HdSolid& s, Range g) { // together with the one before, if it follows that
        if (!g.n) return;
        if (!out.runs.empty() && out.runs.back().solid == &s && out.runs.back().first + out.runs.back().n == g.from) out.runs.back().n += g.n;
        else out.runs.push_back({&s, 0, g.from, g.n, true});
    };
    if (!cam.strip) {
        const double foot = FOOT + HIGH - s_tall;
        // which side of it is seen: the sign of the triangle in the camera's space, whatever is behind the camera
        auto faces = [&](const Rim& a, const Rim& b) {
            const Clip p = see(a.out[0], a.out[1], foot), q = see(b.out[0], b.out[1], foot), t = see(a.out[0], a.out[1], FOOT + HIGH);
            return p.x * (q.y * t.w - q.w * t.y) - p.y * (q.x * t.w - q.w * t.x) + p.w * (q.x * t.y - q.y * t.x) > 0;
        };
        static std::vector<Range> walls, deeps;
        walls.clear(); deeps.clear();
        auto upright = [&](const Piece& p) {
            const Clip c[6] = {see(p.a.out[0], p.a.out[1], foot + s_tall), see(p.b.out[0], p.b.out[1], foot + s_tall), see(p.a.out[0], p.a.out[1], foot), see(p.b.out[0], p.b.out[1], foot),
                               see(p.a.out[0], p.a.out[1], foot - DEEP_DOWN), see(p.b.out[0], p.b.out[1], foot - DEEP_DOWN)};
            if (!hidden(c, 4)) walls.push_back(p.wall);
            if (!hidden(c + 2, 4)) deeps.push_back(p.deep); // below the picture
        };
        // where the camera is outside a side, the walls beside it go on straight past their corner with it: it looks along them
        for (int k = 0; k < w.sides && w.sides == 4; k++) {
            if (!faces(r[w.from[k]], r[w.to[k]])) continue;
            for (const int end : {-1, 1}) {
                const int n = (k + 4 + end) & 3;
                if (!faces(r[w.from[n]], r[w.to[n]])) upright(w.past[k][end > 0]);
            }
        }
        for (const Piece& p : w.pieces) if (faces(p.a, p.b)) upright(p);
        for (const Range& g : deeps) draw(w.solid, g);
        for (const Range& g : walls) draw(w.solid, g);
    }
    // where the camera is outside: rows of bushes straight down from the rim, where the game has its strip, each row over the
    // one above it. The first one's tops are behind the ground, which is drawn later, so nothing shows between the two.
    // cam.strip: once more when the ground is drawn, cut along the rim, over what is seen of the ground from behind
    if (cam.strip && w.strip_old) make_strip(r);
    auto outside = [&](const Bush& b) { // that side of the upright plane it stands in
        const Clip p = see(b.x, b.z, 0), q = see(b.x + b.dx, b.z + b.dz, 0), t = see(b.x, b.z, 1);
        return p.x * (q.y * t.w - q.w * t.y) - p.y * (q.x * t.w - q.w * t.x) + p.w * (q.x * t.y - q.y * t.x) < 0;
    };
    size_t beside = 0; // the rim's piece last asked about: all bushes beside it stand in one plane
    bool is_outside = false;
    for (size_t k = 0; k < w.bushes.size(); k++) {
        const Bush& b = w.bushes[k];
        if (b.i != beside) { beside = b.i; is_outside = outside(b); }
        if (!is_outside) continue;
        const double low = b.up - b.size - DEEP_DOWN;
        const Clip c[4] = {see(b.x - b.dx * b.size, b.z - b.dz * b.size, b.up), see(b.x + b.dx * b.size, b.z + b.dz * b.size, b.up), see(b.x - b.dx * b.size, b.z - b.dz * b.size, low), see(b.x + b.dx * b.size, b.z + b.dz * b.size, low)};
        if (hidden(c, 4)) continue;
        if (cam.strip && !b.whole) draw(w.strip, b.strip);
        else draw(w.solid, {w.bush_order + (u32)k * BUSH_CORNERS, (u32)BUSH_CORNERS});
    }
}

void hd_back_draw(const HdView& cam, float ox, float oy, const GpuDrawState& st) {
    static std::vector<HdBackVertex> back;
    if (!cam.backdrop) return;
    if (cam.own_sky) {
        own_sky(*cam.own_sky, back);
        g_renderer->hd_back(back.data(), (int)back.size(), ox, oy, st);
        return;
    }
    const double box[4] = {st.clip_x1 - ox, st.clip_y1 - oy, st.clip_x2 + 1 - ox, st.clip_y2 + 1 - oy};
    static HdShown out;
    seen_around(cam, box, out);
    if (!cam.strip) { // the sky's colour behind all of it
        const u8 (&c)[3] = s_around.tint[SKY];
        back.clear();
        for (const int k : {0, 1, 2, 2, 1, 3}) back.push_back({(float)box[k & 1 ? 2 : 0], (float)box[k & 2 ? 3 : 1], 1, 0, 0, {c[0], c[1], c[2]}, -1});
        g_renderer->hd_back(back.data(), (int)back.size(), ox, oy, st);
    }
    g_renderer->hd_back_shown(out, ox, oy, st);
}
