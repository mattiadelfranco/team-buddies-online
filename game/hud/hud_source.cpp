// hud_source.cpp - the battle HUD, which the port draws itself: the game's pieces of it are found by the game's routine
// that builds them, not by what they look like.
//
// The game builds every frame's primitives into a buffer (DRAW_BUF: its first word is where the next one goes) and
// sends the whole list to the GPU later (sched.cpp, the GPU's linked list DMA). The routines of the battle HUD are
// hooked at their entry and just before they return (recomp/region_*.inc): the buffer's write position at both ends
// is the span of RAM their primitives went to. When the list goes out, a packet in such a span is that piece of the
// HUD: it is not drawn (sched.cpp sets g_hud_src, gpu.cpp leaves it out) and the port draws the piece in its place, in
// split screen too (hud_views.cpp says where each is). The game's routines all run as before and nothing is written into
// the game's memory, so the simulation is as it was (online too).
// The routines (USA build, ENG overlay; region_pal.inc has the European ones):
//   80079510  the build icon left of the team's pods (the item's picture, the free build globe, the turn between
//             them), calling 80079A14 for each pod (the capsule, its fill as far as the buddy's health, what is drawn
//             in it, the marker under the one steered): HUD_SRC_ICON, and HUD_SRC_PODS inside it. These are only left out:
//             the port reads what it shows there from the team's records (hud_team.cpp)
//   80091B3C  a HUD counter, health, ammo or what a mission counts (a widget: +0 the unit, +32 its kind): HUD_SRC_STATS; inside it
//             8009200C draws its icon (HUD_SRC_STATS_ICON) and 80091F58 its number
//   80091F58  a number or the match timer (sprintf into its frame at sp+24, then drawn as text): HUD_SRC_TIMER when
//             it is not inside a counter; the text is read where it was formatted (80091FD0), as the game will draw it.
//             A counter mostly draws the text it keeps at +40 (80091E04 at 80091EA8), counting up to its value
// and the radar, the map of 3 or 4 views, the scores, Domination's zones and the health bars of four missions.
// Markers over units (HUD_SRC_MARK): the game projects the unit's middle with
// RTPS, as the world, and draws around that point after the world, so they looked like pieces of the HUD. They are drawn
// as they are, but as the world's (gpu.cpp, g_hud_mark: narrowed about their own middle, never moved with the HUD):
//   8009D204  the target ring: around the unit aimed at, the one locked on (R1), the one in a weapon's sight
//   8009E108  the health bar beside a unit in a sight, or beside the one a healer or a mechanic faces
#include "game/console/psx.h"
#include "game/recompiled/region.h"
#include "game/platform/platform_common.h"
#include "game/recompiled/rec.h"
#include "hud_routines.h"
#include "hud_views.h"
#include "game/menus/hd_front.h"
#include "game/menus/loading_screen.h"
#include <algorithm>
#include <cstring>
#include <string>
#include <vector>

int g_hud_src = HUD_SRC_NONE, g_hud_src_kind = 0, g_hud_mark = 0;

namespace {

const u32 DRAW_BUF = ra(0x80042F50u); // -> the frame buffer record in use; its first word = where the next primitive goes
const u32 STATS_KIND = 32;            // a counter's kind: 0 health, 1 ammo, 3 what a mission counts ("2/10")

u32 prim_pos() { return mem_read32(mem_read32(DRAW_BUF)) & RAM_MASK; }

struct Open { int src; u32 lo; u32 widget; };
int kind_of(u32 widget) { return (int)mem_read32(widget + STATS_KIND); }
Open s_open[8];
int s_depth;

struct Span { u32 lo, hi; int src, kind; bool sent; int age; int view; }; // kind: a counter's; a marker's number; view: hud_view_now
std::vector<Span> s_spans;  // of the lists built and not sent yet
std::vector<Span> s_whole;  // the same of whole views, the world too
int s_open_view = -1;       // the view being built, -1 none
u32 s_view_from;            // and where its first packet goes

void keep_unsent(std::vector<Span>& spans) {
    std::vector<Span> keep;
    for (Span& s : spans) if (!s.sent && ++s.age < 3) keep.push_back(s);
    spans.swap(keep);
}

} // namespace

bool hud_src_open() { return s_depth > 0; }

void hud_src_view_opens() {
    s_open_view = hud_view_now();
    s_view_from = prim_pos();
}
void hud_src_view_end() {
    const u32 to = prim_pos();
    if (s_open_view >= 0 && to > s_view_from && s_whole.size() < 64) s_whole.push_back({s_view_from, to, HUD_SRC_NONE, 0, false, 0, s_open_view});
    s_open_view = -1;
}

void hud_src_enter(int src, u32 a0) {
    if (src == HUD_SRC_ICON) s_depth = 0; // the outermost: a fresh start, should a return have been missed
    if (src == HUD_SRC_STATS || src == HUD_SRC_MARK) s_depth = 0;
    if (src == HUD_SRC_RADAR || src == HUD_SRC_MAP || src == HUD_SRC_SCORES || src == HUD_SRC_ZONES || src == HUD_SRC_BARS || src == HUD_SRC_WORD) s_depth = 0;
    hud_view_enter(src, a0);
    if (s_depth >= 8) return;
    s_open[s_depth++] = {src, prim_pos(), a0};
}

// a2 how full (4096: all), a3 its height; the same routine draws the one beside a unit in
// a sight, which stays the game's (HUD_SRC_MARK)
void hud_src_bar(CPU* c) {
    if (s_depth > 0 && s_open[s_depth - 1].src == HUD_SRC_BARS) hud_view_bar((int)c->r[7], (float)(s32)c->r[6] / 4096);
}

void hud_src_leave(int src) {
    if (s_depth <= 0 || s_open[s_depth - 1].src != src) { s_depth = 0; return; } // out of step: nothing recorded
    const Open o = s_open[--s_depth];
    const u32 hi = prim_pos();
    hud_view_leave(src, o.widget);
    // a counter's icon: the counter's kind (its widget, one level out)
    int kind = src == HUD_SRC_STATS_ICON && s_depth > 0 && s_open[s_depth - 1].src == HUD_SRC_STATS ? kind_of(s_open[s_depth - 1].widget) : 0;
    static int marks;
    if (src == HUD_SRC_MARK) kind = marks = marks % 0xFFFF + 1;
    if (hi > o.lo && s_spans.size() < 512) s_spans.push_back({o.lo, hi, src, kind, false, 0, hud_view_now()});
}

// the text a number of the HUD is about to be drawn from: 80091F58's after its sprintf (sp+24 of its frame), or the
// one a counter keeps at +40 (80091E04, before its call to the text routine)
void hud_src_text(u32 str) {
    char t[16] = {};
    for (int i = 0; i < 15; i++) {
        t[i] = (char)mem_read8(str + (u32)i);
        if (!t[i]) break;
    }
    // inside a counter: its widget (80091B3C's a0) says which; else the timer
    int kind = -1;
    for (int i = s_depth - 1; i >= 0; i--)
        if (s_open[i].src == HUD_SRC_STATS) { kind = kind_of(s_open[i].widget); break; }
    hud_view_text(kind, t);
    hud_modern_text(kind < 0, t);
}

// the list goes out (sched.cpp): which piece each packet is, while it is sent
int hud_src_packet(u32 addr) {
    loading_screen_list();
    if (hd_front_packet(addr) || hd_words_packet(addr)) return HUD_SRC_PAGE;
    for (Span& s : s_whole)
        if (!s.sent && addr >= s.lo && addr < s.hi) {
            s.sent = true;
            if (!g_gpu_skip_draw) hud_view_reaches_screen(s.view);
        }
    int src = HUD_SRC_NONE;
    u32 best = ~0u;
    int view = -1;
    for (Span& s : s_spans)
        if (addr >= s.lo && addr < s.hi) {
            s.sent = true;
            if (s.hi - s.lo < best) { best = s.hi - s.lo; src = s.src; view = s.view; g_hud_src_kind = s.kind; } // the innermost
        }
    g_hud_mark = src == HUD_SRC_MARK ? g_hud_src_kind : 0;
    if (g_hud_mark) return HUD_SRC_NONE;
    if (view < 0) return HUD_SRC_NONE; // drawn outside any view: not the battle's HUD
    // it goes to the screen: hud_views.cpp draws it. The timer is no view's, the game writes it before
    // the first one begins; a big word may come between two views, and the port's own is there without it (hd_words.cpp)
    const bool by_its_view = src != HUD_SRC_NONE && src != HUD_SRC_TIMER && src != HUD_SRC_WORD;
    if (by_its_view && !g_gpu_skip_draw) hud_view_sent(view, src);
    return src;
}

void hud_src_list_end() {
    hud_view_list_end();
    hd_front_list_end();
    hd_words_list_end();
    // spans of this list are done; those of the next one, built meanwhile in the other buffer, wait for it
    keep_unsent(s_spans);
    keep_unsent(s_whole);
}
