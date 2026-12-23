// hd_source.cpp - trial of the HD look (TB_HD): which square of the ground or which model every packet is, known from
// the game's routine that writes it and not from what it looks like.
//
// As hud_source.cpp does for the HUD: the routines are hooked (recomp/region_*.inc), the place they write to in RAM is
// noted, and when the list goes out (sched.cpp) every packet's address says what it is. Nothing is written into the
// game's memory, so the simulation is the same with it or without it (online too).
// The routines (USA build, ENG overlay):
//   800A3480  draws one view: nothing is noted outside it (the menus draw models too)
//   800AFA10  writes one square of the ground: at 800AFA3C r7 = its packet, r6 = its entry in the tile table; a square
//             cut in two passes there once per triangle
//   800947F4  draws one part of a model; 80098B58 and 800993F0 the crates
//   80096C1C, 80097234, 800975DC, 800979B0, 800980BC, 800985B4  the heads of the loops over each kind of object: the
//             object whose parts come next
#include "hd_world.h"
#include "region.h"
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

const u32 DRAW_BUF = ra(0x80042F50u); // -> the frame buffer record in use; its first word = where the next primitive goes
const u32 GROUND = ra(0x800BB3F4u);   // -> the tile table: 64 x 64, 16 bytes each, +10 how the square is cut
const u32 VERTICES = ra(0x800BB3E4u); // -> the ground's vertices
const u32 GT3 = 40;                   // bytes of a cut square's first packet

u32 prim_pos() { return mem_read32(mem_read32(DRAW_BUF)) & RAM_MASK; }

struct Square { s16 tile; u8 order, age; int view; };
struct Span { u32 lo, hi; int obj; int age; bool tree; int view; };
std::unordered_map<u32, Square> s_built; // squares written and not sent yet, by packet
std::vector<Span> s_spans;               // parts of models, the same
int s_views;                             // views drawn so far
bool s_view;                             // inside a view's drawing
bool s_tree;                             // that model is a tree
int s_obj, s_next_obj;                   // the model being drawn, 0 none; numbers given so far
int s_depth;
u32 s_open;

std::unordered_map<u32, HdPacket> s_list;               // the list going out
std::unordered_map<int, std::vector<u32>> s_models;
std::unordered_set<int> s_inked;                        // models whose ink is drawn
// The game sorts faces by distance, so squares of the ground under a model come between its far and its near faces, and
// would cover ink drawn before the first one. A model's faces wait for the last such square that touches it.
std::unordered_set<u32> s_held;                         // packets not drawn in their place...
std::unordered_map<u32, std::vector<u32>> s_after;      // ...but after this packet
const std::vector<u32> NONE;
std::unordered_map<u32, std::vector<HdLeftOut>> s_left_out;

struct Box { int x0 = 1 << 20, y0 = 1 << 20, x1 = -(1 << 20), y1 = -(1 << 20); float w = 0; int known = 0, corners = 0; }; // w: the sum of the distances known

void grow(Box& b, u32 addr) { // by the polygons of a packet
    const u32 cnt = mem_read32(0x80000000u | addr) >> 24;
    for (u32 i = 0; i < cnt;) {
        const u32 cmd = mem_read32(0x80000000u | (addr + 4 + i * 4)) >> 24;
        if (cmd == 0 || cmd >= 0xE1) { i++; continue; }
        if ((cmd & 0xE0) == 0x60) { // a sprite
            const u32 xy = mem_read32(0x80000000u | (addr + 4 + (i + 1) * 4)), size = (cmd >> 3) & 3;
            const u32 wh = size ? (size == 1 ? 1 : size == 2 ? 8 : 16) * 0x10001u : mem_read32(0x80000000u | (addr + 4 + (i + 2 + ((cmd >> 2) & 1)) * 4));
            const int x = (s32)(xy << 21) >> 21, y = (s32)(xy << 5) >> 21;
            b.x0 = std::min(b.x0, x); b.x1 = std::max(b.x1, x + (int)(wh & 0x3FF));
            b.y0 = std::min(b.y0, y); b.y1 = std::max(b.y1, y + (int)((wh >> 16) & 0x1FF));
            i += 2 + ((cmd >> 2) & 1) + (size ? 0 : 1);
            continue;
        }
        if ((cmd & 0xE0) != 0x20) return;
        const u32 n = cmd & 8 ? 4 : 3, per = 1 + ((cmd >> 4) & 1) + ((cmd >> 2) & 1);
        for (u32 k = 0; k < n; k++) {
            const u32 xy = mem_read32(0x80000000u | (addr + 4 + (i + 1 + k * per) * 4));
            const int x = (s32)(xy << 21) >> 21, y = (s32)(xy << 5) >> 21;
            b.x0 = std::min(b.x0, x); b.x1 = std::max(b.x1, x);
            b.y0 = std::min(b.y0, y); b.y1 = std::max(b.y1, y);
            b.corners++;
            const u32 key = (xy & 0x7FF) | ((xy >> 16) & 0x7FF) << 11;
            const PgxpEntry& p = g_pgxp_tab[pgxp_slot(key)];
            if (p.key == key && p.w > 0 && g_gte_frame - p.gen <= 1) { b.w += p.w; b.known++; }
        }
        i += 1 + n * per - ((cmd >> 4) & 1);
    }
}

struct Entry { u32 addr; int obj, view; }; // the list, in order: ground (obj 0), models, others (-1)
void hold_models(const std::vector<Entry>& order) {
    std::unordered_map<int, std::pair<size_t, size_t>> range; // a model's first and last packet
    for (size_t i = 0; i < order.size(); i++)
        if (order[i].obj > 0) { auto r = range.insert({order[i].obj, {i, i}}); r.first->second.second = i; }
    std::unordered_map<u32, Box> squares;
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
        if (!last) continue;
        for (size_t i = m.second.first; i < last; i++)
            if (order[i].obj == m.first) { s_held.insert(order[i].addr); s_after[order[last].addr].push_back(order[i].addr); }
    }
}

// The same with a depth (gpu_hw.h): the ground remembers how far it is, and each face of a model is hidden where nearer
// ground is. So a model comes as a whole after all the ground it touches on the screen, and whatever the game draws over
// it stays over it.
void place_models(const std::vector<Entry>& order, const std::map<int, const HdCamera*>& cameras) {
    struct Item { int obj, view; size_t mid, last; Box box; std::vector<u32> packets; bool moved; };
    std::vector<Item> items;
    std::unordered_map<int, size_t> of; // a model's item
    std::unordered_map<int, std::vector<size_t>> places, ground; // a model's packets; a view's squares
    for (size_t i = 0; i < order.size(); i++) {
        const Entry& e = order[i];
        if (!cameras.count(e.view) || !cameras.at(e.view)) continue;
        if (e.obj == 0) { ground[e.view].push_back(i); continue; }
        if (e.obj < 0) {
            Box b;
            grow(b, e.addr);
            if (b.x1 >= b.x0) items.push_back({-1, e.view, i, i, b, {e.addr}, false});
            continue;
        }
        auto m = of.insert({e.obj, items.size()});
        if (m.second) items.push_back({e.obj, e.view, i, i, {}, {}, false});
        Item& it = items[m.first->second];
        grow(it.box, e.addr);
        it.packets.push_back(e.addr);
        places[e.obj].push_back(i);
        it.last = i;
    }
    std::vector<Box> squares(order.size());
    for (const auto& g : ground) for (size_t i : g.second) grow(squares[i], order[i].addr);
    auto meet = [](const Box& a, const Box& b, int by) { return a.x0 <= b.x1 + by && a.x1 >= b.x0 - by && a.y0 <= b.y1 + by && a.y1 >= b.y0 - by; };
    for (Item& it : items) {
        const std::vector<size_t> own = {it.mid}, &p = it.obj < 0 ? own : places[it.obj];
        it.mid = p[p.size() / 2];
        if (!it.box.known) continue;
        // a shadow, a flash: the world's own if every corner's distance is known, and among the ground in the list
        if (it.obj < 0 && (it.box.known < it.box.corners || it.box.corners < 3 || it.mid > ground[it.view].back())) continue;
        const HdCamera& cam = *cameras.at(it.view);
        const float w = it.box.w / (float)it.box.known, unit = std::sqrt(cam.m[2][0] * cam.m[2][0] + cam.m[2][1] * cam.m[2][1] + cam.m[2][2] * cam.m[2][2]);
        for (u32 a : it.packets) { HdPacket& h = s_list.insert({a, {-1, 0, 0, nullptr}}).first->second; h.w = w; h.unit = unit; }
        const std::vector<size_t>& g = ground[it.view];
        for (size_t k = g.size(); k-- > 0 && g[k] > p[0];) // 12: rounded, a square may reach over its corners
            if (meet(squares[g[k]], it.box, 12)) { it.last = std::max(it.last, g[k]); it.moved = true; break; }
    }
    std::stable_sort(items.begin(), items.end(), [](const Item& a, const Item& b) { return a.mid < b.mid; });
    for (size_t i = 0; i < items.size(); i++) {
        Item& it = items[i];
        for (size_t k = 0; k < i; k++) {
            const Item& o = items[k];
            if (o.moved && o.view == it.view && o.last > (it.obj < 0 ? it.last : it.mid) && meet(o.box, it.box, 0)) { it.moved = true; it.last = std::max(it.last, o.last); }
        }
        if (!it.moved) continue;
        for (u32 a : it.packets) { s_held.insert(a); s_after[order[it.last].addr].push_back(a); }
    }
}

// The camera of every view: each corner of the ground is known both on the map and, with its depth (PGXP), on the
// screen, and between the two lies one linear map. Least squares over the corners drawn, twice: PGXP knows a vertex by
// its pixel, so where two share one the depth may be the other's (1 triangle in 50), and those are left out.
std::vector<HdCamera> s_cameras(8);
struct Known { double at[4], to[3]; };
bool solve(const std::vector<Known>& k, const HdCamera* near_to, HdCamera& cam) {
    double m[4][7] = {};
    size_t used = 0;
    for (const Known& p : k) {
        if (near_to) {
            const float* c = near_to->m[2];
            const double w = c[0] * p.at[0] + c[1] * p.at[1] + c[2] * p.at[2] + c[3];
            if (std::fabs(w - p.to[2]) > 0.01 * p.to[2]) continue;
        }
        used++;
        for (int i = 0; i < 4; i++) {
            for (int j = 0; j < 4; j++) m[i][j] += p.at[i] * p.at[j];
            for (int j = 0; j < 3; j++) m[i][4 + j] += p.at[i] * p.to[j];
        }
    }
    if (used < 8) return false;
    for (int i = 0; i < 4; i++) {
        int best = i;
        for (int r = i + 1; r < 4; r++) if (std::fabs(m[r][i]) > std::fabs(m[best][i])) best = r;
        std::swap(m[i], m[best]);
        if (std::fabs(m[i][i]) < 0.05) return false; // only level ground in sight: up is not known, nor needed
        const double p = m[i][i];
        for (double& v : m[i]) v /= p;
        for (int r = 0; r < 4; r++) if (r != i) { const double q = m[r][i]; for (int c = 0; c < 7; c++) m[r][c] -= q * m[i][c]; }
    }
    for (int r = 0; r < 3; r++) for (int c = 0; c < 4; c++) cam.m[r][c] = (float)m[c][4 + r];
    return true;
}

// The game draws no triangle that faces away. Behind an edge that is now round, part of one may come into sight: each is
// drawn just before the nearest of the triangles beside it, and only what faces the camera (gpu_hw.h).
void find_left_out(const std::vector<u32>& packets) {
    std::unordered_set<int> drawn; // square * 4 + the corner a triangle leaves out
    auto halves = [](const HdPacket& h, int (&out)[2]) { // of a packet
        const u8* c = k_hd_corners[h.order];
        if (h.order >= 2) { out[0] = 6 - c[0] - c[1] - c[2]; return 1; }
        out[0] = h.order ? 3 : 2; out[1] = h.order ? 0 : 1;
        return 2;
    };
    int o[2];
    for (u32 a : packets) { const HdPacket& h = s_list[a]; for (int i = halves(h, o) - 1; i >= 0; i--) drawn.insert(h.tile * 4 + o[i]); }
    std::vector<std::pair<int, u32>> ring; // triangles, and the packet each goes before
    for (u32 a : packets) { const HdPacket& h = s_list[a]; for (int i = halves(h, o) - 1; i >= 0; i--) ring.push_back({h.tile * 4 + o[i], a}); }
    for (int depth = 0; depth < 3; depth++) { // three deep: a slope that faces away may be several wide
        std::unordered_map<int, u32> before;
        std::vector<int> found;
        for (const auto& r : ring) {
            const int out = r.first % 4, tile = r.first / 4, x = tile % 64, z = tile / 64;
            auto beside = [&](int nx, int nz, int c0, int c1) { // the triangle of that square with both corners
                if (nx < 0 || nz < 0 || nx > 63 || nz > 63) return;
                const int t = nz * 64 + nx;
                if (!hd_ground_has(t)) return;
                const bool other = hd_ground_other_cut(t);
                const int one = other ? 3 : 2, two = other ? 0 : 1, half = t * 4 + (one != c0 && one != c1 ? one : two);
                if (drawn.count(half)) return;
                if (before.insert({half, 0}).second) found.push_back(half);
                before[half] = r.second;
            };
            if (out != 0 && out != 2) beside(x - 1, z, 1, 3);
            if (out != 1 && out != 3) beside(x + 1, z, 0, 2);
            if (out != 0 && out != 1) beside(x, z - 1, 2, 3);
            if (out != 2 && out != 3) beside(x, z + 1, 0, 1);
            beside(x, z, out, out); // the other half of the same square
        }
        ring.clear();
        for (int half : found) {
            static const int ORDER[4] = {4, 2, 3, 5}; // k_hd_corners, by the corner left out
            const u32 a = before[half];
            auto& list = s_left_out[a];
            list.insert(list.begin(), {half / 4, ORDER[half % 4]});
            drawn.insert(half);
            ring.push_back({half, a});
        }
    }
}

void find_cameras(const std::map<int, std::vector<u32>>& seen) {
    size_t view = 0;
    for (const auto& s : seen) {
        if (view >= s_cameras.size()) break;
        // positions from the middle of what is seen: the sums keep their precision
        double mid[2] = {};
        for (u32 addr : s.second) { mid[0] += s_list[addr].tile % 64; mid[1] += s_list[addr].tile / 64; }
        for (double& v : mid) v = std::floor(v / (double)s.second.size());
        std::vector<Known> known;
        for (u32 addr : s.second) {
            const HdPacket& h = s_list[addr];
            const u32 cmd = mem_read32(0x80000000u | (addr + 4)) >> 24;
            if ((cmd & 0xE0) != 0x20) continue;
            const u32 per = 1 + ((cmd >> 4) & 1) + ((cmd >> 2) & 1), n = cmd & 8 ? 4 : 3;
            for (u32 k = 0; k < n; k++) {
                const u32 xy = mem_read32(0x80000000u | (addr + 8 + k * per * 4)), key = (xy & 0x7FF) | ((xy >> 16) & 0x7FF) << 11;
                const PgxpEntry& p = g_pgxp_tab[pgxp_slot(key)];
                if (p.key != key || p.w <= 0 || g_gte_frame - p.gen > 1) continue;
                const int c = k_hd_corners[h.order][k], x = h.tile % 64 + (c & 1), z = h.tile / 64 + (c >> 1);
                known.push_back({{x - mid[0], hd_ground_height(x, z), z - mid[1], 1},
                                 {((double)((s32)(xy << 21) >> 21) + p.dx) * p.w, ((double)((s32)(xy << 5) >> 21) + p.dy) * p.w, p.w}});
            }
        }
        HdCamera first, cam;
        cam.known = solve(known, nullptr, first) && solve(known, &first, cam) && solve(known, &cam, first);
        if (cam.known) { cam = first; cam.known = true; cam.x = (float)mid[0]; cam.z = (float)mid[1]; }
        s_cameras[view] = cam;
        if (cam.known) for (u32 addr : s.second) s_list[addr].cam = &s_cameras[view];
        if (cam.known) find_left_out(s.second);
        view++;
    }
}

} // namespace

bool hd_on() {
    static const bool on = getenv("TB_HD") && *getenv("TB_HD");
    return on;
}

float hd_ink() {
    static const float w = getenv("TB_HD_INK") ? (float)atof(getenv("TB_HD_INK")) : 0.8f;
    return w;
}

void hd_src_view() {
    s_view = hd_on();
    s_views++;
    s_obj = s_depth = 0;
}

void hd_src_view_end(CPU*) { s_view = false; }

void hd_src_square(u32 entry, u32 packet) {
    if (!s_view) return;
    const u32 n = (entry - mem_read32(GROUND)) / 16;
    if (n >= 64 * 64) return;
    const u32 cut = mem_read16(entry + 10), at = packet & RAM_MASK;
    const u8 way = (cut >> 1) & 1;
    if (!(cut & 1)) { s_built[at] = {(s16)n, way, 0, s_views}; return; }
    static u32 s_last_at, s_last_n; // the first triangle, until its second comes right after it
    const bool second = s_last_n == n + 1 && at == s_last_at + GT3;
    s_last_at = at;
    s_last_n = second ? 0 : n + 1;
    s_built[at] = {(s16)n, (u8)((second ? 3 : 2) + way * 2), 0, s_views};
}

void hd_src_object(u32 object) {
    if (!s_view) return;
    s_depth = 0;
    s_obj = object ? s_next_obj = s_next_obj % 0x7FFF + 1 : 0;
    // an object of the scenery has its own address at +116; its kind is at +184: 0 a tree, 1 a tower, 16 a flag's pole
    s_tree = s_obj && !((mem_read32(object + 116) ^ object) & 0x1FFFFFFF) && mem_read32(object + 120) == 3 && mem_read32(object + 184) == 0;
}

void hd_src_part() {
    if (!s_view || !s_obj) return;
    if (!s_depth++) s_open = prim_pos();
}

void hd_src_part_end(CPU*) {
    if (!s_view || !s_obj || s_depth <= 0 || --s_depth) return;
    const u32 hi = prim_pos();
    if (hi <= s_open || s_spans.size() >= 8192) return;
    if (!s_spans.empty() && s_spans.back().obj == s_obj && s_spans.back().hi == s_open) s_spans.back().hi = hi;
    else s_spans.push_back({s_open, hi, s_obj, 0, s_tree, s_views});
}

void hd_src_list(u32 addr) {
    if (!hd_on()) return;
    s_list.clear();
    s_models.clear();
    s_inked.clear();
    s_held.clear();
    s_after.clear();
    s_left_out.clear();
    if (s_built.empty() && s_spans.empty()) return;
    std::sort(s_spans.begin(), s_spans.end(), [](const Span& a, const Span& b) { return a.lo < b.lo; });
    const bool ground = hd_ground_ready(mem_read32(GROUND), mem_read32(VERTICES));
    std::vector<Entry> order;
    std::map<int, std::vector<u32>> seen; // the ground's packets by view
    int view = 0;
    for (u32 guard = 0; guard < 0x100000; guard++) {
        const u32 hdr = mem_read32(0x80000000u | addr);
        if (hdr >> 24) {
            auto g = s_built.find(addr);
            if (g != s_built.end()) {
                if (ground && hd_ground_has(g->second.tile)) { s_list[addr] = {g->second.tile, g->second.order, 0, nullptr}; seen[g->second.view].push_back(addr); }
                order.push_back({addr, 0, view = g->second.view});
                s_built.erase(g);
            } else {
                auto s = std::upper_bound(s_spans.begin(), s_spans.end(), addr, [](u32 a, const Span& b) { return a < b.lo; });
                if (s != s_spans.begin() && addr < (--s)->hi) {
                    s->age = 100; // sent
                    s_list[addr] = {-1, 0, s->obj, nullptr, s->tree};
                    s_models[s->obj].push_back(addr);
                    order.push_back({addr, s->obj, view = s->view});
                } else order.push_back({addr, -1, view});
            }
        }
        if ((hdr & 0xFFFFFF) == 0xFFFFFF) break;
        addr = hdr & RAM_MASK & ~3u;
    }
    if (g_pgxp && ground) find_cameras(seen);
    if (g_renderer && g_renderer->hd_depth() && g_pgxp) { std::map<int, const HdCamera*> by; for (const auto& v : seen) by[v.first] = s_list[v.second[0]].cam; place_models(order, by); }
    else if (hd_ink() > 0) hold_models(order);
    // what is left belongs to the next list, built meanwhile in the other buffer, or was never sent
    for (auto g = s_built.begin(); g != s_built.end();) g = ++g->second.age > 2 ? s_built.erase(g) : std::next(g);
    s_spans.erase(std::remove_if(s_spans.begin(), s_spans.end(), [](Span& s) { return ++s.age > 2; }), s_spans.end());
}

HdPacket hd_src_packet(u32 addr) {
    if (!s_list.empty()) {
        auto p = s_list.find(addr);
        if (p != s_list.end()) return p->second;
    }
    return {-1, 0, 0, nullptr};
}

const std::vector<HdLeftOut>& hd_src_left_out(u32 addr) {
    static const std::vector<HdLeftOut> none;
    auto a = s_left_out.find(addr);
    return a == s_left_out.end() ? none : a->second;
}

// The unreleased version's trees: flat faces in one green, lighter where the light falls, on a brown trunk. The game's
// light on the face (grey, 0x2C in the shade to 0x7C) says how light; the part of the tree's picture it shows says which.
int hd_tree_face(int n, const u8 (*uv)[2], int light, u8 (&rgb)[3]) {
    int u0 = 255, v0 = 255, u1 = 0, v1 = 0;
    for (int k = 0; k < n; k++) { u0 = std::min<int>(u0, uv[k][0]); u1 = std::max<int>(u1, uv[k][0]); v0 = std::min<int>(v0, uv[k][1]); v1 = std::max<int>(v1, uv[k][1]); }
    if (u0 >= 192) { u0 -= 64; u1 -= 64; } // the two trees' pictures lie side by side
    if (u0 < 128 || u1 > 191 || v0 < 64 || v1 > 127) return TREE_NONE; // a stump
    static const u8 CROWN[2][3] = {{2, 52, 27}, {10, 118, 56}}, TRUNK[2][3] = {{62, 32, 24}, {112, 62, 42}};
    const bool trunk = u0 >= 160 && v1 <= 72;
    const float t = std::clamp((float)(light - 0x2C) / (0x7C - 0x2C), 0.f, 1.f);
    for (int k = 0; k < 3; k++) { const u8 (&c)[2][3] = trunk ? TRUNK : CROWN; rgb[k] = (u8)(c[0][k] + (c[1][k] - c[0][k]) * t + 0.5f); }
    return trunk ? TREE_TRUNK : TREE_CROWN;
}

bool hd_src_ink_due(int obj) { return s_inked.insert(obj).second; }

bool hd_src_held(u32 addr) { return !s_held.empty() && s_held.count(addr); }

const std::vector<u32>& hd_src_after(u32 addr) {
    if (s_after.empty()) return NONE;
    auto a = s_after.find(addr);
    return a == s_after.end() ? NONE : a->second;
}

const std::vector<u32>& hd_src_model(int obj) { return s_models[obj]; }
