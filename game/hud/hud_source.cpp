// hud_source.cpp - which packets of the game's list are a view's, and which a mark over a unit.
//
// The game builds every frame's primitives into a buffer (DRAW_BUF: its first word is where the next one goes) and
// sends the whole list to the GPU later (sched.cpp, the GPU's linked list DMA). Where the buffer stood as a view began and as it
// ended is the span of RAM its primitives went to. Once a packet of it goes out the view is on the screen, and the port draws over the
// picture what it read of that view from the battle's records (hud_views.cpp, hd_words.cpp). The game's own routines for that do not
// run (recomp/region_pal.inc).
//
// A mark over a unit (ENG 8009F798, the target ring; 800A069C, the health bar beside a unit) is still the game's without HD graphics. It
// is drawn after the world, around the unit's middle on the picture, and gpu.cpp has to know it from the HUD (g_hud_mark): it is
// narrowed about its own middle, and hud_scale does not move it.
#include "game/console/psx.h"
#include "game/recompiled/region.h"
#include "game/platform/platform_common.h"
#include "game/recompiled/rec.h"
#include "hud_routines.h"
#include "hud_views.h"
#include "hd_words.h"
#include "game/menus/loading_screen.h"
#include <vector>

bool g_hud_src = false;
int g_hud_mark = 0;

namespace {

const u32 DRAW_BUF = ra(0x80042F50u); // -> the frame buffer record in use; its first word = where the next primitive goes

u32 prim_pos() { return mem_read32(mem_read32(DRAW_BUF)) & RAM_MASK; }

struct Span {
    u32 lo, hi;
    int number;                       // the view's (hud_view_now), or the mark's
    bool sent = false;
    int age = 0;                      // lists that went out since
    bool holds(u32 addr) const { return addr >= lo && addr < hi; }
};
// of the lists built and not sent yet
std::vector<Span> s_views, s_marks;
int s_open_view = -1;                 // the view being built, -1 none
u32 s_view_from;                      // and where its first packet goes
u32 s_mark_from;                      // where the first packet of the one being drawn goes

// those of the list that went out are done; those of the next one, built meanwhile in the other buffer, wait for it
void keep_unsent(std::vector<Span>& spans) {
    constexpr int KEPT = 3;           // lists
    std::vector<Span> unsent;
    for (Span& one : spans) if (!one.sent && ++one.age < KEPT) unsent.push_back(one);
    spans.swap(unsent);
}

} // namespace

void hud_src_view_opens() {
    s_open_view = hud_view_now();
    s_view_from = prim_pos();
}
void hud_src_view_end() {
    constexpr size_t MOST = 64;
    const u32 to = prim_pos();
    if (s_open_view >= 0 && to > s_view_from && s_views.size() < MOST) s_views.push_back({s_view_from, to, s_open_view});
    s_open_view = -1;
}

void hud_src_mark_begins() { s_mark_from = prim_pos(); }
void hud_src_mark_ends() {
    constexpr size_t MOST = 256;
    constexpr int NUMBERS = 0xFFFF;
    static int last;
    const u32 to = prim_pos();
    if (to <= s_mark_from || s_marks.size() >= MOST) return;
    last = last % NUMBERS + 1;
    s_marks.push_back({s_mark_from, to, last});
}

// the list goes out (sched.cpp): the mark that the packet is part of, 0 none
int hud_src_mark(u32 addr) {
    for (Span& mark : s_marks)
        if (mark.holds(addr)) {
            mark.sent = true;
            return mark.number;
        }
    return 0;
}

// ... and whether the port draws in this packet's place
bool hud_src_packet(u32 addr) {
    loading_screen_list();
    if (hd_words_packet(addr)) return true;
    for (Span& s : s_views)
        if (!s.sent && s.holds(addr)) {
            s.sent = true;
            if (!g_gpu_skip_draw) hud_view_reaches_screen(s.number);
        }
    return false;
}

void hud_src_list_end() {
    hud_view_list_end();
    hd_words_list_end();
    keep_unsent(s_views);
    keep_unsent(s_marks);
}
