// buddy_pick.cpp - a click on a buddy's pod, at the top right of the battle's HUD (hud_views.cpp draws them), steers him.
//
// The game goes from buddy to buddy with one button, in the order of the team's list: a unit that reads it as pressed
// (ENG 80055CB4, bit 80 of +586 held and +588 newly pressed) asks for the next one at its player's +16, and ENG 800A0454, once
// a tick, does the change: the camera, the HUD, who the computer steers, and a wait of 6 ticks before another. A pick is
// that same press, seen by the player's unit alone, and the buddy clicked in the place of the next one in the list. So it is
// possible exactly when the game's own button is, and everything else about the change is the game's.
// The pick goes out as this machine's own pad input of one frame, before netplay_sync, as the build boxes' (build_hud.cpp): all
// four directions at once, which no pad can press, with SELECT to tell it from theirs (not START: netplay_sync takes that off
// the pads in a battle), and the buddy's place in the team's list
// in the four shape buttons. After netplay_sync every machine takes it off that player's pad and
// carries it out at the same frame. It waits up to a second for the game to allow the change (thrown about, the 6 ticks).
#include "game/battle/match/battle_program.h"
#include "game/battle/memory/game_records.h"
#include "game/platform/platform_common.h"
#include "game/recompiled/rec.h"
#include "game/recompiled/region.h"
#include "game/online/snapshot.h"
#include "game/battle/weapons/weapon_set.h"
#include "input_routines.h"
#include <mutex>
#include <map>

namespace {

const u32 BATTLE_STATE = ra(0x800BDF8Cu); // 1: running
const u32 UNIT_IN_HAND = 188, UNIT_FLAGS2 = 264, UNIT_HELD = 586, UNIT_PRESSED = 588;
const u32 GONE = 0x300;       // +264: dead or dying, passed over by the game too
const u16 NEXT_BUDDY = 0x80;  // the game's bit in +586 and +588
const u16 DPAD = PAD_UP | PAD_RIGHT | PAD_DOWN | PAD_LEFT, SHAPES = PAD_TRIANGLE | PAD_CIRCLE | PAD_CROSS | PAD_SQUARE;
const int PLACES = team::UNIT_PLACES, WAIT_FRAMES = 60, PLAYERS = 8;

inline bool in_ram(u32 a) { return a >= 0x80000000u && a < 0x80000000u + RAM_BYTES; }

static_assert(PLACES <= 16, "the four shape buttons hold no larger number");

// every machine's, from the players' inputs: the unit a player asked for and for how many more frames
struct Want { u32 unit = 0; int frames = 0; } s_want[PLAYERS];

// --battle-now give=: how many ticks player 1 has steered each of his units for; the weapon is given at GIVE_TICK, once
std::map<u32, int> s_steered;
const int GIVE_TICK = 30;

// this machine's side
int s_place = -1; // to send with the next frame's input
bool s_mouse_prev;
std::mutex s_mx;  // shared with the presenter
BuddyPods s_pods;
int s_hot = -1;

bool in_battle() {
    return mem_read32(BATTLE_STATE) == 1 && battle_is_loaded();
}

int pod_at(int x, int y) { // s_mx held; its index, -1 none
    for (int i = 0; i < s_pods.n; i++)
        if (x >= s_pods.x[i] && y >= s_pods.y[i] && x < s_pods.x[i] + s_pods.w[i] && y < s_pods.y[i] + s_pods.h[i]) return i;
    return -1;
}

// the buddy player p can go on to in that place of his team's list, 0 if none
u32 buddy_in(int p, int place) {
    const u32 now = unit_of_player(p), team = now ? unit::team(now) : 0;
    const u32 u = in_ram(team) ? team::units(team, (u32)place) : 0;
    return in_ram(u) && u != now && !(mem_read32(u + UNIT_FLAGS2) & GONE) ? u : 0;
}

} // namespace

void buddy_pick_pods(const BuddyPods& pods) {
    std::lock_guard<std::mutex> g(s_mx);
    s_pods = pods;
}

bool buddy_pick_under(int x, int y) {
    std::lock_guard<std::mutex> g(s_mx);
    return pod_at(x, y) >= 0;
}

int buddy_pick_hot() {
    std::lock_guard<std::mutex> g(s_mx);
    return s_hot;
}

void buddy_pick_input() {
    const bool battle = in_battle() && !netplay_warping() && !battle_over() && !online_pause_open();
    int mx = -1, my = -1, hot = -1;
    bool down = false;
    const bool have = hud_mouse(mx, my, down), click = have && down && !s_mouse_prev;
    s_mouse_prev = have && down;
    {
        std::lock_guard<std::mutex> g(s_mx);
        const int i = battle && have ? pod_at(mx, my) : -1;
        s_hot = hot = i >= 0 ? s_pods.place[i] : -1;
    }
    if (!battle) { s_place = -1; return; }
    if (click && hot >= 0) s_place = hot;
    PadState& pad = g_pads[0];
    if (s_place < 0 || (pad.buttons & DPAD) == DPAD) return; // a pick in the build boxes goes first
    if (buddy_in(netplay_active() ? netplay_local_slot() : 0, s_place))
        pad.buttons = (u16)((pad.buttons & ~SHAPES) | DPAD | PAD_SELECT | (s_place << 12));
    s_place = -1;
}

void buddy_pick_apply(AllPads& pads, int frames) {
    const bool battle = in_battle();
    if (!battle) s_steered.clear();
    for (int p = 0; p < PLAYERS; p++) {
        Want& w = s_want[p];
        if (!battle || (w.unit && w.frames <= frames)) w = Want{};
        else if (w.unit) w.frames -= frames;
        PadState& pad = pads[p];
        if ((pad.buttons & (DPAD | PAD_SELECT)) != (DPAD | PAD_SELECT)) continue;
        const int place = pad.buttons >> 12;
        pad.buttons &= (u16)~(DPAD | SHAPES | PAD_SELECT);
        const u32 u = battle && place < PLACES ? buddy_in(p, place) : 0;
        if (!u) continue;
        w = {u, WAIT_FRAMES};
        plog("buddy pick: player %d asks for the buddy in place %d\n", p + 1, place);
    }
}

// ---------------------------------------------------------------- the game's code calls these (recomp/region_pal.inc)
// calls one of the game's own routines in the middle of another, which finds its registers as they were
static void call_between(u32 routine, u32 a0, u32 a1, u32 a2, u32 a3) {
    CPU* c = &g_cpu;
    const CPU keep = *c;
    c->r[29] -= 128;
    c->r[4] = a0;
    c->r[5] = a1;
    c->r[6] = a2;
    c->r[7] = a3;
    c->r[31] = ra(0x80055BD8u);
    rt_call(c, routine);
    for (int i = 0; i < 32; i++) c->r[i] = keep.r[i];
    c->hi = keep.hi;
    c->lo = keep.lo;
    c->escape = keep.escape;
}

// the weapon asked for goes into the unit's hands, as the game does it when a Buddy picks one up
static void give_weapon(u32 u) {
    if (g_quick.give < 0 || !g_quick.on || netplay_active() || unit_of_player(0) != u) return;
    int& ticks = s_steered[u];
    if (ticks > GIVE_TICK || ++ticks <= GIVE_TICK || mem_read32(u + UNIT_IN_HAND)) return;
    call_between(ra(0x80077C00u), u, (u32)weapon_set_place(g_quick.give), 0, 1);
    plog("give: weapon %d to a Buddy of player 1, now holding %08X\n", g_quick.give, mem_read32(u + UNIT_IN_HAND));
}

// --battle-now ride=: the Buddy is put into the first empty vehicle of that number, however far, whenever he is on foot
static void give_ride(u32 u) {
    if (g_quick.ride < 0 || !g_quick.on || netplay_active() || unit_of_player(0) != u) return;
    if (unit::vehicle(u) || unit::carries(u) || !(unit::body_flags(u) & unit::ON_FOOT) || (mem_read32(u + UNIT_FLAGS2) & GONE)) return;
    const u32 VEHICLES = ra(0x8011736Cu), RECORDS_AT = ra(0x80117EF4u), DRIVERS_SEAT = 0;
    for (u32 place = game_list::first(VEHICLES); place != game_list::END; place = game_list::next(VEHICLES, place)) {
        const u32 one = mem_read32(RECORDS_AT) + place * vehicle_size();
        if (vehicle::number(one) != (u32)g_quick.ride || vehicle::riders(one)) continue;
        call_between(ra(0x80057CC0u), u, one, DRIVERS_SEAT, 0);
        plog("ride: a Buddy of player 1 into vehicle %d at %08X\n", g_quick.ride, one);
        return;
    }
}

// a player's unit has read its pad (ENG 800530E4, after 8009D834): the button that goes on to the next buddy, for a pick
void buddy_pick_unit(u32 u) {
    give_weapon(u);
    give_ride(u);
    for (int p = 0; p < PLAYERS; p++) {
        Want& w = s_want[p];
        if (!w.unit || unit_of_player(p) != u) continue;
        if (w.unit == u || (mem_read32(w.unit + UNIT_FLAGS2) & GONE)) { w = Want{}; continue; } // there already, or he died
        mem_write16(u + UNIT_HELD, mem_read16(u + UNIT_HELD) | NEXT_BUDDY);
        mem_write16(u + UNIT_PRESSED, mem_read16(u + UNIT_PRESSED) | NEXT_BUDDY);
    }
}

// the game's player (its record) goes on to `next`: to the one picked
u32 buddy_pick_next(u32 player, u32 next) {
    for (int p = 0; p < PLAYERS; p++) {
        Want& w = s_want[p];
        const u32 now = w.unit ? unit_of_player(p) : 0;
        if (!now || mem_read32(view_link_of_player(p) + 8) != player) continue;
        const u32 u = w.unit;
        w = Want{};
        if (mem_read32(u + UNIT_FLAGS2) & GONE) return now; // he died in this very tick: nobody else instead
        plog("buddy pick: player %d steers him\n", p + 1);
        return u;
    }
    return next;
}

// snapshot.h: both lists are worked out from the pads on every machine and change what the battle does, so a battle
// put back from another machine's snapshot needs them as that machine had them.
void buddy_pick_snap(Snap& s) {
    s.section("PICK");
    s.value(s_want);
    struct Steered { u32 unit; s32 ticks; };
    std::vector<Steered> steered;
    for (const auto& [unit, ticks] : s_steered) steered.push_back({unit, ticks});
    s.list(steered);
    if (!s.loading || !s.ok) return;
    s_steered.clear();
    for (const Steered& one : steered) s_steered[one.unit] = one.ticks;
}
