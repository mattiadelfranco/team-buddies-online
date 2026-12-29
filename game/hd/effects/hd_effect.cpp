// hd_effect.cpp - what of the game's own drawing of a battle is left out, because the port draws it from the battle's memory
// (game/hd/scene).
//
// The game's routines that draw such a thing are hooked (recomp/region_pal.inc), and where in the list of packets they write is
// noted: nothing is written into the game's memory. When the list goes out, those packets are passed over (HdPacket::fx).
#include "game/hd/ground/hd_world.h"
#include "game/hud/hud_hd.h"
#include "game/recompiled/region.h"
#include "game/tests/scene_check.h"
#include <algorithm>
#include <vector>

namespace {

const u32 DRAW_BUF = ra(0x80042F50u);
u32 next_packet() { return mem_read32(mem_read32(DRAW_BUF)) & RAM_MASK; }   // where the game writes its next one

struct LeftOut {
    u32 from, until;                               // its packets
    int view;
    bool is_sent = false;                          // it is in the list that goes out
    int lists_waited = 0;
};
std::vector<LeftOut> s_noted, s_in_list;           // of the lists being made; those that may be in the one that goes out

enum class Leaves { NOTHING, ONE_DRAWING, A_THING }; // a thing: all that the game draws of it, whatever that is
Leaves s_leaves = Leaves::NOTHING;                 // what the game draws now
u32 s_from;                                        // its first packet
bool s_in_view;                                    // the game draws a view of the battle, in the HD look
int s_view;                                        // the view's number

void begin(Leaves what) {
    s_leaves = what;
    s_from = next_packet();
}
void end(Leaves what) {
    if (what == Leaves::NOTHING || s_leaves != what) return;
    constexpr size_t MOST = 1024;
    s_leaves = Leaves::NOTHING;
    const u32 until = next_packet();
    if (until > s_from && s_noted.size() < MOST) s_noted.push_back({s_from, until, s_view});
}
// Within something that is left out already there is nothing to note
void leave_out_drawing() { if (s_in_view && s_leaves == Leaves::NOTHING) begin(Leaves::ONE_DRAWING); }

} // namespace

// ---------------------------------------------------------------- the game draws
void hd_fx_view(bool on) {
    s_in_view = on && hd_on();
    s_leaves = Leaves::NOTHING;
    if (on) s_view++;
}

// One of the game's effects (scene_effects.h)
void hd_fx_effect(u32 effect) {
    scene_check_effect(effect);
    leave_out_drawing();
}
void hd_fx_effect_end(CPU*) {
    scene_check_effect_ends();
    end(Leaves::ONE_DRAWING);
}

// The marks over a view (scene_aim.h, scene_numbers.h)
void hd_fx_mark() { leave_out_drawing(); }
void hd_fx_mark_end(CPU*) { end(Leaves::ONE_DRAWING); }

// A thing (hd_src_object): until the next one
void hd_fx_leave_out_thing() {
    end(s_leaves);
    if (s_in_view) begin(Leaves::A_THING);
}
void hd_fx_thing_ends() { end(Leaves::A_THING); }
void hd_fx_next_crates_end(CPU*) { hd_fx_thing_ends(); }

bool hd_fx_leaves_out() { return s_leaves != Leaves::NOTHING; }

// ---------------------------------------------------------------- the list goes out
void hd_fx_forget(u32 lo, u32 hi) { // the packets there are written over
    s_noted.erase(std::remove_if(s_noted.begin(), s_noted.end(), [&](const LeftOut& one) { return one.from >= lo && one.from < hi; }), s_noted.end());
}

void hd_fx_list() {
    s_in_list.clear();
    s_in_list.swap(s_noted);
    std::sort(s_in_list.begin(), s_in_list.end(), [](const LeftOut& a, const LeftOut& b) { return a.from < b.from; });
}

int hd_fx_packet(u32 addr) {
    auto one = std::upper_bound(s_in_list.begin(), s_in_list.end(), addr, [](u32 packet, const LeftOut& after) { return packet < after.from; });
    if (one == s_in_list.begin() || addr >= (--one)->until) return 0;
    one->is_sent = true;
    return one->view;
}

// What was not in this list is in the next one, made meanwhile in the other buffer, or was never sent
void hd_fx_sent() {
    constexpr int LONGEST_WAIT = 2;
    for (LeftOut& one : s_in_list) if (!one.is_sent && ++one.lists_waited <= LONGEST_WAIT) s_noted.push_back(one);
}
