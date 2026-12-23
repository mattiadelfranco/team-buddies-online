// hd_source.cpp - trial of the HD look (TB_HD): which square of the ground or which model every packet is, known from
// the game's routine that writes it and not from what it looks like.
//
// As hud_source.cpp does for the HUD: the routines are hooked (recomp/region_*.inc), the place they write to in RAM is
// noted, and when the list goes out (sched.cpp) every packet's address says what it is. Nothing is written into the
// game's memory, so the simulation is the same with it or without it (online too).
// The routines (USA build, ENG overlay):
//   800A3480  draws one view: nothing is noted outside it (the menus draw models too)
//   800AFA10  writes one square of the ground: at 800AFA3C r7 = its packet, r6 = its entry in the tile table
//   800947F4  draws one part of a model; 80098B58 and 800993F0 the crates
//   80096C1C, 80097234, 800975DC, 800979B0, 800980BC, 800985B4  the heads of the loops over each kind of object: the
//             object whose parts come next
#include "hd_world.h"
#include "region.h"
#include <algorithm>
#include <cstdlib>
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

struct Square { s16 tile; u8 order, age; };
struct Span { u32 lo, hi; int obj; int age; };
std::unordered_map<u32, Square> s_built; // squares written and not sent yet, by packet
std::vector<Span> s_spans;               // parts of models, the same
bool s_view;                             // inside a view's drawing
int s_obj, s_next_obj;                   // the model being drawn, 0 none; numbers given so far
int s_depth;
u32 s_open;

std::unordered_map<u32, HdPacket> s_list;               // the list going out
std::unordered_map<int, std::vector<u32>> s_models;
std::unordered_set<int> s_inked;                        // its models whose ink is drawn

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
    s_obj = s_depth = 0;
}

void hd_src_view_end(CPU*) { s_view = false; }

void hd_src_square(u32 entry, u32 packet) {
    if (!s_view) return;
    const u32 n = (entry - mem_read32(GROUND)) / 16;
    if (n >= 64 * 64) return;
    const u32 cut = mem_read16(entry + 10), at = packet & RAM_MASK;
    const u8 way = (cut >> 1) & 1;
    if (!(cut & 1)) { s_built[at] = {(s16)n, way, 0}; return; }
    // a cut square comes here twice, once per triangle: the second one follows the first in the buffer
    static u32 s_first, s_first_n;
    const bool second = at == s_first + GT3 && n == s_first_n;
    s_first = second ? 0 : at;
    s_first_n = n;
    s_built[at] = {(s16)n, (u8)(2 + way * 2 + second), 0};
}

void hd_src_object(u32 object) {
    if (!s_view) return;
    s_depth = 0;
    s_obj = object ? s_next_obj = s_next_obj % 0x7FFF + 1 : 0;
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
    else s_spans.push_back({s_open, hi, s_obj, 0});
}

void hd_src_list(u32 addr) {
    if (!hd_on()) return;
    s_list.clear();
    s_models.clear();
    s_inked.clear();
    if (s_built.empty() && s_spans.empty()) return;
    std::sort(s_spans.begin(), s_spans.end(), [](const Span& a, const Span& b) { return a.lo < b.lo; });
    const bool ground = hd_ground_ready(mem_read32(GROUND), mem_read32(VERTICES));
    for (u32 guard = 0; guard < 0x100000; guard++) {
        const u32 hdr = mem_read32(0x80000000u | addr);
        if (hdr >> 24) {
            auto g = s_built.find(addr);
            if (g != s_built.end()) {
                if (ground && hd_ground_has(g->second.tile)) s_list[addr] = {g->second.tile, g->second.order, 0};
                s_built.erase(g);
            } else {
                auto s = std::upper_bound(s_spans.begin(), s_spans.end(), addr, [](u32 a, const Span& b) { return a < b.lo; });
                if (s != s_spans.begin() && addr < (--s)->hi) {
                    s->age = 100; // sent
                    s_list[addr] = {-1, 0, s->obj};
                    s_models[s->obj].push_back(addr);
                }
            }
        }
        if ((hdr & 0xFFFFFF) == 0xFFFFFF) break;
        addr = hdr & RAM_MASK & ~3u;
    }
    // what is left belongs to the next list, built meanwhile in the other buffer, or was never sent
    for (auto g = s_built.begin(); g != s_built.end();) g = ++g->second.age > 2 ? s_built.erase(g) : std::next(g);
    s_spans.erase(std::remove_if(s_spans.begin(), s_spans.end(), [](Span& s) { return ++s.age > 2; }), s_spans.end());
}

HdPacket hd_src_packet(u32 addr) {
    if (!s_list.empty()) {
        auto p = s_list.find(addr);
        if (p != s_list.end()) return p->second;
    }
    return {-1, 0, 0};
}

const std::vector<u32>& hd_src_model(int obj) { return s_models[obj]; }

bool hd_src_first(int obj) { return s_inked.insert(obj).second; }
