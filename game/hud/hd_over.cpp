// hd_over.cpp - the marks the game puts on a view's picture itself, drawn by the port: the binoculars' corners and the health of
// the one a medic or a mechanic aims at. Those over things of the world are the scene's (scene_marks.h).
//
// The game's routines that draw them are hooked (recomp/region_pal.inc): what they draw and the span of RAM its packets went
// to are kept, nothing is written into the game's memory. When the list goes out (sched.cpp) the packets of a span are left
// out and the port's drawing (mark_drawings.h) is drawn at the first of them. The software renderer has none of this: there
// the game's own marks stay.
#include "game/hd/effects/mark_drawings.h"
#include "game/platform/platform_common.h"
#include "game/console/psx.h"
#include "game/recompiled/rec.h"
#include "game/recompiled/region.h"
#include "shared/team_colours.h"
#include <algorithm>
#include <cmath>

namespace {

const u32 DRAW_BUF = ra(0x80042F50u); // hud_source.cpp's
u32 prim_pos() { return mem_read32(mem_read32(DRAW_BUF)) & RAM_MASK; }

using mark_drawings::Strip, mark_drawings::Strips, mark_drawings::drawing_of;
const int MARK_N = mark_drawings::POINTS; // points in a mark's height

const Strips* bar_mark(int full, int team) { // full: of 32
    return &drawing_of("bar " + std::to_string(full) + " " + std::to_string(team), MARK_N / 2.f,
                   [&](VecPic& p, float x, float y) { hd_unit_bar(p, x, y, MARK_N, (float)full / 32, team); });
}
const Strips* corners_mark(u32 tint) { // the game's brackets: 64 x 32 of its pixels; tint: the game's, blue its high byte
    const bool r = tint & 0x80, g = tint & 0x8000, b = tint & 0x800000;
    // a vehicle nobody is in, another side's, one's own (oneself, with no other in sight), none
    const u32 colour = r && g ? 0xF6C81C : r ? 0xDC2A20 : b ? 0x8CD4F6 : 0xE6ECEE;
    return &drawing_of("corners " + std::to_string(colour), MARK_N * 1.2f,
                   [&](VecPic& p, float x, float y) { hd_corners(p, x, y, MARK_N * .85f, MARK_N * .8f, MARK_N / 32.f * .35f, colour); });
}

struct Over {
    const Strips* strips = nullptr;
    float x = 0, top = 0, wide = 0, w = 0; // where its middle and its first row are, 1 of its strips in pixels of 640 across; w: depth (PGXP)
    float narrow = 1;                      // a wide picture's
    u32 lo = 0, hi = 0;
    int age = 0;
    bool drawn = false;
};
enum Who { NOBODY, SIGHT, BAR };
Who s_who;                         // whose mark is being written
Over s_now;
std::vector<Over> s_built, s_sent; // their list not sent yet; in the list going out, by their span

bool begin(Who who, const Strips* s) {
    if (!s) return false;
    s_who = who;
    s_now = Over{};
    s_now.strips = s;
    s_now.lo = prim_pos();
    return true;
}
void end(Who who) {
    if (s_who != who) return;
    s_who = NOBODY;
    s_now.hi = prim_pos();
    if (s_now.strips && s_now.wide > 0 && s_now.hi > s_now.lo && s_built.size() < 1024) s_built.push_back(s_now);
}
bool idle() { return s_who == NOBODY && g_renderer && g_renderer->hd(); }

void place_flat(float x, float y, float high) { // on the picture itself: its middle, lines high
    s_now.wide = high / .533f;
    s_now.x = x;
    s_now.top = y - high / 2;
    s_now.w = .05f;
    s_now.narrow = g_gpu_widescreen_hack ? g_gpu_widescreen_q16 / 65536.f : 1.f;
}

} // namespace

// a2 = 2: the binoculars'; their place and colour are the packet's
void hd_over_sight(CPU* c) {
    if (idle() && (c->r[6] & 0xFFFF) == 2) begin(SIGHT, corners_mark(0));
}
void hd_over_sight_end(CPU*) {
    if (s_who == SIGHT && prim_pos() > s_now.lo) {
        const u32 q = 0x80000000u | s_now.lo;
        auto mid = [&](u32 o) { return (float)((s16)mem_read16(q + 8 + o) + (s16)mem_read16(q + 32 + o)) / 2; };
        s_now.strips = corners_mark(mem_read32(q + 4));
        place_flat(mid(0), mid(2), 36); // the drawing's lines are a little inside
    }
    end(SIGHT);
}

// beside the unit a medic or a mechanic aims at: a0 its place, a2 how full (of 4096); its team by the colour
void hd_over_bar(CPU* c) {
    if (!idle()) return;
    const u32 at = c->r[4], colour = mem_read32(c->r[29] + 16) & 0xFFFFFF;
    int team = 0;
    while (team < team_colours::COLOURS && team_colours::as_in_game(team_colours::of(team).plain) != colour) team++;
    if (!team_colours::is_a_teams(team)) team = team_colours::NOBODY;
    begin(BAR, bar_mark(std::clamp((int)(c->r[6] * 32 / 4096), 0, 32), team));
    place_flat((float)(s16)mem_read16(at), (float)(s16)mem_read16(at + 2) - 16, 36);
    s_now.x += 4 * s_now.narrow;
}
void hd_over_bar_end(CPU*) { end(BAR); }

// ---------------------------------------------------------------- the list goes out (sched.cpp)
void hd_over_list_begin() {
    s_sent.clear();
    s_sent.swap(s_built);
    std::sort(s_sent.begin(), s_sent.end(), [](const Over& a, const Over& b) { return a.lo < b.lo; });
}

bool hd_over_packet(u32 addr, std::vector<HdVertex>& out) {
    out.clear();
    auto f = std::upper_bound(s_sent.begin(), s_sent.end(), addr, [](u32 a, const Over& b) { return a < b.lo; });
    if (f == s_sent.begin() || addr >= (--f)->hi) return false;
    if (f->drawn) return true;
    f->drawn = true;
    out.reserve(f->strips->size() * 6);
    for (const Strip& s : *f->strips) {
        auto put = [&](float x, float y) { out.push_back({f->x + x * f->wide * f->narrow, f->top + y * f->wide * .533f, f->w, s.r, s.g, s.b}); };
        put(s.left, s.top); put(s.right, s.top); put(s.left, s.bottom);
        put(s.right, s.top); put(s.right, s.bottom); put(s.left, s.bottom);
    }
    return true;
}

void hd_over_list_end() { // those of the next list, built meanwhile, or never sent
    for (Over& f : s_sent) if (!f.drawn && ++f.age <= 2) s_built.push_back(f);
}
