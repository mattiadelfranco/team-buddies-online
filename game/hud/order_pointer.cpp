// order_pointer.cpp - orders with the mouse (the setting mouse_orders; an Offline Battle's first player): with the pointer on a
// thing of the battle, or on the ground, the orders button gives the game's own order about that.
//
// A tap sends the free Buddy nearest to it. Held for half a second and let go, it sends them all. Held with a click on the
// thing, a menu asks who goes, and a click on a number there sends him. The right button, or the pause's, takes it back.
// While the button is down the order's word is at the pointer, what it is about has yellow corners and the Buddies wear
// their numbers, the one who would go on gold; the pods at the top have those numbers all the time.
//
// All of this is this machine's own. The battle gets one frame of the pad (pointer_orders.cpp) and does the rest, on
// every machine alike. With the pointer at rest for a while, with a controller in use or with the binoculars up the button
// is the game's own, about what the Buddy has ahead, as it is without the setting.
#include "game/platform/platform_common.h"
#include "hud_hd.h"
#include "game/battle/ai/ai_routines.h"
#include "game/battle/buddies/units.h"
#include "game/battle/input/input_routines.h"
#include "game/battle/match/battle_program.h"
#include "game/battle/memory/game_records.h"
#include "game/battle/memory/team_table.h"
#include "game/battle/physics/physics.h"
#include "game/battle/teams/teams.h"
#include "game/battle/weapons/shots.h"
#include "game/menus/loading_screen.h"
#include "game/recompiled/region.h"
#include "shared/keys.h"
#include "shared/settings.h"
#include <algorithm>
#include <cmath>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

namespace {

using pointer_order::Whom;

const u32 BATTLE_STATE = ra(0x800BDF8Cu); // 1: running
const int HOLD_FRAMES = 28;  // the button held this long is for all: the game's own half second
const int REST_FRAMES = 300; // a pointer that has not moved for this long is not looked at
const int MENU_FRAMES = 180; // the menu goes by itself with the pointer away from it for this long
const int SENT_FRAMES = 50;  // the pod of who was sent stays on gold for this long
const int HEAD = 400;        // world units from a Buddy's feet to just over its head
const int PLACES = team::UNIT_PLACES;
const u32 GOLD = 0xFFD84A, INK = 0x0D0D0E, WHITE = 0xFFFFFF;

enum Word { W_NONE, W_ATTACK, W_ATTACK_BASE, W_DEFEND_BASE, W_DESTROY, W_FETCH, W_GET_IN, W_FOLLOW, W_GO, WORDS };
const char* const WORD[WORDS] = {"", "ATTACK", "ATTACK THE BASE", "DEFEND THE BASE", "DESTROY", "FETCH THE CRATE", "GET IN", "FOLLOW ME", "GO THERE"};

// ---------------------------------------------------------------- the window
const float AT_POINTER = 1.3f; // what is at the pointer is read at a glance, in the middle of a fight: larger than the HUD's corners
struct Window { int w = 0, h = 0, left = 0, top = 0, wide = 0, high = 0; float u = 0; }; // the picture's place in it; the unit of what is drawn
Window window_of(int ww, int wh) {
    Window win;
    double vw, vh;
    picture_size(ww, wh, 240, vw, vh);
    win.w = ww;
    win.h = wh;
    win.left = (int)std::floor((ww - vw) / 2);
    win.top = (int)std::floor((wh - vh) / 2);
    win.wide = (int)std::lround(vw);
    win.high = (int)std::lround(vh);
    win.u = hud_hd_unit(vh) * AT_POINTER;
    return win;
}

struct Box {
    int x = 0, y = 0, w = 0, h = 0;
    bool has(int px, int py) const { return px >= x && py >= y && px < x + w && py < y + h; }
};

// The menu: the order's word and what it asks over rows of numbers, six in a row, and ALL after the last number
struct MenuLayout { int w = 0, h = 0; std::vector<Box> chips; }; // from its top left corner; the last chip is ALL
MenuLayout menu_layout(float u, int members) {
    const int IN_ROW = 6;
    const float edge = 18 * u, disc = 64 * u, gap = 12 * u, all_wide = 118 * u, head = 86 * u, least = 330 * u;
    MenuLayout m;
    float right = 0, bottom = head;
    for (int i = 0; i <= members; i++) {
        const bool all = i == members;
        const int row = all ? (std::max(members, 1) - 1) / IN_ROW : i / IN_ROW, column = all ? members - row * IN_ROW : i % IN_ROW;
        const float x = edge + column * (disc + gap), y = head + row * (disc + gap), w = all ? all_wide : disc;
        m.chips.push_back({(int)std::lround(x), (int)std::lround(y), (int)std::lround(w), (int)std::lround(disc)});
        right = std::max(right, x + w);
        bottom = std::max(bottom, y + disc);
    }
    m.w = (int)std::ceil(std::max(right + edge, least));
    m.h = (int)std::ceil(bottom + edge);
    return m;
}

// ---------------------------------------------------------------- what the pointer is on
struct Target {
    Word word = W_NONE;         // the order that can be given about it; W_NONE: there is nothing to give one about
    bool about_thing = false;
    ThingKind kind = KIND_UNIT;
    u32 thing = 0;
    maths::Vector place{};      // of the ground; a thing's own is read when the order goes
};

maths::Vector middle_of(u32 thing) { return shots::vector_at(thing + thing::BODY + body::POSITION); }
maths::Vector place_of(const Target& t) { return t.about_thing ? shots::vector_at(t.thing + thing::POSITION) : t.place; }

// The order the game's own menu of orders has for a thing (values/minds.txt, states 41 to 45): by whose it is
Word word_for(u32 me, ThingKind kind, u32 thing) {
    const u32 mine = unit::team(me);
    switch (kind) {
    case KIND_UNIT:
        if (teams::unit_is_enemy(mine, thing)) return W_ATTACK;
        return teams::has_unit(mine, thing) || teams::unit_is_ally(mine, thing) ? W_FOLLOW : W_NONE;
    case KIND_VEHICLE:
        if (teams::vehicle_is_enemy(mine, thing)) return W_ATTACK;
        return teams::has_vehicle(mine, thing) || teams::vehicle_is_ally(mine, thing) ? W_FOLLOW : W_GET_IN;
    case KIND_CRATE: return W_FETCH;
    case KIND_SCENERY:
        if (!pointer_orders::scenery_takes_orders(thing)) return W_NONE;
        if (teams::base_is_enemy(mine, thing)) return W_ATTACK_BASE;
        return teams::has_base(mine, thing) || teams::base_is_ally(mine, thing) ? W_DEFEND_BASE : W_DESTROY; // a tree, a bench: no team's
    default: return W_NONE;
    }
}

// The thing of a kind that the pointer is on: the nearest to it on the picture, within `reach` window pixels. The game's own
// search for what binoculars look at, with the pointer in the place of the picture's middle
u32 thing_at_pointer(ThingKind kind, const maths::Vector& near_place, int mx, int my, double reach) {
    const auto seen_at = [&](const maths::Vector& place) -> physics::FromMiddle {
        int wx = 0, wy = 0;
        if (!mouse_window_at(place, wx, wy) || std::abs(wx - mx) > 4 * reach || std::abs(wy - my) > 4 * reach) return {0, 0, false};
        const double to_dots = 95 / reach; // that search takes what is within 96 dots, and a dot for twice as high as wide
        return {(s32)std::lround((wx - mx) * to_dots), (s32)std::lround((wy - my) * to_dots / 1.41421356), true};
    };
    return physics::thing_in_middle(1u << kind, near_place, seen_at).thing;
}

// How far the pointer is from a piece of scenery, in window pixels: from the line through its middle that goes from the ground
// it stands on to as high over the middle, as a base or a tree is tall. Negative: it is not in the picture
double pixels_from_scenery(u32 one, int mx, int my) {
    const maths::Vector middle = middle_of(one), foot = shots::vector_at(one + thing::POSITION);
    int top_x = 0, top_y = 0, foot_x = 0, foot_y = 0;
    if (!mouse_window_at({middle.x, 2 * middle.y - foot.y, middle.z}, top_x, top_y) || !mouse_window_at(foot, foot_x, foot_y)) return -1;
    const double along_x = foot_x - top_x, along_y = foot_y - top_y, length = along_x * along_x + along_y * along_y;
    const double part = length > 0 ? std::clamp(((mx - top_x) * along_x + (my - top_y) * along_y) / length, 0.0, 1.0) : 0;
    return std::hypot(mx - (top_x + part * along_x), my - (top_y + part * along_y));
}

// The scenery the pointer is on, of what an order can be given about: a base, which is large and seen from far, or what stands
// near the place of the ground under the pointer. `away`: how far, of its reach; 1 and more is not on it
struct Scenery { u32 thing = 0; double away = 1; };
Scenery scenery_at_pointer(u32 me, const maths::Vector& near_place, int mx, int my, int high) {
    constexpr s32 REACH = 1024, MOST_SECTORS = 4;
    const double BASE_REACH = 0.14 * high, REACH_OF_OTHERS = 0.07 * high;
    Scenery found;
    const auto look = [&](u32 one, double reach) {
        if (word_for(me, KIND_SCENERY, one) == W_NONE) return;
        const double pixels = pixels_from_scenery(one, mx, my);
        if (pixels < 0 || pixels / reach >= found.away) return;
        found = {one, pixels / reach};
    };
    for (u32 number = 0; number < MOST_TEAMS; number++) {
        const u32 its_pad = team::pad(team_at(number));
        if (const u32 base = its_pad ? pad::base_thing(its_pad) : 0) look(base, BASE_REACH);
    }
    for (const u32 the_sector : physics::sectors_within(near_place, REACH, MOST_SECTORS))
        physics::for_each_in(the_sector, 1u << KIND_SCENERY, [&](u32 one) {
            if (!(scenery::flags(one) & scenery::BASE)) look(one, REACH_OF_OTHERS);
        });
    return found;
}

// The thing the pointer is nearest to, each kind counted by its own reach: a Buddy, a vehicle, a crate or a base. The ground
// when there is none of them
Target target_at(u32 me, int mx, int my, const Window& win) {
    if (!mouse_in_view(mx, my)) return {};
    maths::Vector ground{};
    const bool on_ground = mouse_ground_at(mx, my, ground);
    const maths::Vector near_place = on_ground ? ground : shots::vector_at(me + unit::POSITION);
    static const struct { ThingKind kind; double reach; } KINDS[] = {{KIND_UNIT, 0.055}, {KIND_VEHICLE, 0.085}, {KIND_CRATE, 0.065}};
    Target found;
    double least = 1; // of a kind's reach
    for (const auto& one : KINDS) {
        const double reach = one.reach * win.high;
        const u32 thing = thing_at_pointer(one.kind, near_place, mx, my, reach);
        const Word word = thing ? word_for(me, one.kind, thing) : W_NONE;
        int wx = 0, wy = 0;
        if (word == W_NONE || !mouse_window_at(middle_of(thing), wx, wy)) continue;
        const double away = std::hypot(wx - mx, wy - my) / reach;
        if (away >= least) continue;
        least = away;
        found = {word, true, one.kind, thing, {}};
    }
    const Scenery scenery = scenery_at_pointer(me, near_place, mx, my, win.high);
    if (scenery.away < least) found = {word_for(me, KIND_SCENERY, scenery.thing), true, KIND_SCENERY, scenery.thing, {}};
    if (found.word != W_NONE) return found;
    if (on_ground) return {W_GO, false, KIND_UNIT, 0, ground};
    return {};
}

// ---------------------------------------------------------------- who can be sent
struct Member {
    u32 unit;
    int place; // in the team's list: his number is one more
    bool operator==(const Member& o) const { return unit == o.unit && place == o.place; }
};

std::vector<Member> members_to_send(u32 me) {
    std::vector<Member> found;
    const u32 its_team = unit::team(me);
    if (!its_team) return found;
    for (int place = 0; place < PLACES; place++) {
        const u32 one = team::units(its_team, (u32)place);
        if (one && one != me && !(unit::state_flags(one) & unit::GONE) && unit_hears_orders(one)) found.push_back({one, place});
    }
    return found;
}

int place_of_member(const std::vector<Member>& members, u32 unit) {
    for (const Member& m : members) if (m.unit == unit) return m.place;
    return -1;
}

// An order to attack what only a weapon hurts: who has none would not go (ai_team_orders.cpp)
bool takes_weapon(u32 me, const Target& t) { return t.about_thing && ai_order_takes_weapon(me, t.kind, t.thing); }

// Those of them that an order about that can be given to
std::vector<Member> members_for(u32 me, const Target& t) {
    std::vector<Member> found = members_to_send(me);
    if (takes_weapon(me, t)) found.erase(std::remove_if(found.begin(), found.end(), [](const Member& m) { return !ai_unit_has_a_shot(m.unit); }), found.end());
    return found;
}

// The one the battle would send for a tap (ai_team_orders.cpp), 0 none
u32 who_would_go(u32 me, const Target& t) {
    return ai_member_for_pointer(me, pointer_order::NEAREST, 0, t.about_thing ? t.thing : 0, place_of(t), takes_weapon(me, t));
}

// ---------------------------------------------------------------- what the presenter draws
struct Tag { int x, y, number; bool gold; };
struct Shown {
    bool giving = false;            // the button is down: the word at the pointer
    int word = W_NONE, number = 0;  // number: of who would go, 0 no one
    bool all = false;
    bool unarmed = false;           // there is someone to send, but this order takes a weapon and no one has one
    int filled = 0;                 // of FILLED: how much of the half second has gone by
    int x = 0, y = 0;               // the pointer
    bool mark = false, mark_on_ground = false; // the corners round what it is about, or an arrow over the place
    int mark_x = 0, mark_y = 0, mark_w = 0, mark_h = 0;
    std::vector<Tag> tags;          // the numbers over the Buddies
    bool menu = false;
    int menu_x = 0, menu_y = 0, menu_word = W_NONE, hot = -1, nearest = -1; // chips: the one under the pointer, the nearest's
    std::vector<int> numbers;       // of the menu's chips; ALL comes after them
    OrderPods pods;
};
const int FILLED = 8;

std::mutex s_mx; // shared with the presenter
Shown s_shown;

void publish(const Shown& shown) {
    std::lock_guard<std::mutex> g(s_mx);
    s_shown = shown;
}

// ---------------------------------------------------------------- this machine's player gives an order
enum Phase { IDLE, HELD, MENU, OVER }; // OVER: given or taken back with the button still down, which does nothing more until let go
Phase s_phase;
int s_held;                                  // frames the button has been down
bool s_key_before, s_left_before, s_right_before, s_start_before;
bool s_start_taken;                          // the pause's button took an order back: it does not open the pause while it is down
int s_rest = REST_FRAMES, s_last_x = -1, s_last_y = -1;
u32 s_me;                                    // who gives it
Target s_menu_target;
std::vector<Member> s_menu_members;
MenuLayout s_menu;
int s_menu_x, s_menu_y, s_menu_nearest, s_away; // s_away: frames the pointer has been off the menu
std::optional<pointer_orders::Order> s_out;  // to go with the next frame of the pad
int s_sent_place = -1, s_sent_frames;        // whose pod is on gold after an order, -1 with s_sent_all: everyone's
bool s_sent_all;

void give(u32 me, const Target& t, Whom whom, int place) {
    pointer_orders::Order order;
    order.whom = whom;
    order.member = (u32)std::max(place, 0);
    order.about_thing = t.about_thing;
    order.kind = t.kind;
    order.place = place_of(t);
    s_out = order;
    s_sent_all = whom == pointer_order::ALL;
    s_sent_place = whom == pointer_order::MEMBER ? place : whom == pointer_order::NEAREST ? place_of_member(members_to_send(me), who_would_go(me, t)) : -1;
    s_sent_frames = SENT_FRAMES;
    plog("order with the mouse: %s, to %s\n", WORD[t.word], s_sent_all ? "all" : ("buddy " + std::to_string(s_sent_place + 1)).c_str());
}

// The corners round a thing, or the arrow over a place of the ground
void show_mark(Shown& shown, const Target& t, const Window& win) {
    if (t.word == W_NONE) return;
    int x = 0, y = 0;
    if (!t.about_thing) {
        if (!mouse_window_at(t.place, x, y)) return;
        shown.mark = shown.mark_on_ground = true;
        shown.mark_x = x;
        shown.mark_y = y;
        return;
    }
    const int MOST_OVER_MIDDLE = 420; // the corners go no higher over a thing's middle than this
    static const struct { ThingKind kind; int half_high; float wide; } SIZES[] = {{KIND_UNIT, 190, 0.8f}, {KIND_VEHICLE, 260, 1.5f}, {KIND_CRATE, 150, 1.1f},
                                                                             {KIND_SCENERY, 150, 1.0f}};
    const maths::Vector middle = middle_of(t.thing);
    for (const auto& size : SIZES) {
        int top = 0, bottom = 0, unused = 0;
        if (size.kind != t.kind || !mouse_window_at(middle, x, y)) continue;
        // scenery stands on the ground, a base or a tree far below its middle
        const int below = t.kind == KIND_SCENERY ? std::max(size.half_high, place_of(t).y - middle.y) : size.half_high;
        if (!mouse_window_at({middle.x, middle.y - std::min(below, MOST_OVER_MIDDLE), middle.z}, unused, top)) continue;
        if (!mouse_window_at({middle.x, middle.y + below, middle.z}, unused, bottom)) continue;
        shown.mark = true;
        shown.mark_x = x;
        shown.mark_y = (top + bottom) / 2;
        shown.mark_h = std::clamp(bottom - top, (int)(40 * win.u), win.high * 2 / 3);
        shown.mark_w = (int)(shown.mark_h * size.wide);
    }
}

// The numbers over the Buddies that can be sent: on gold the one in `gold_place`, or all of them
void show_tags(Shown& shown, const std::vector<Member>& members, int gold_place, bool all_gold) {
    for (const Member& m : members) {
        const maths::Vector feet = shots::vector_at(m.unit + unit::POSITION);
        int x = 0, y = 0;
        if (mouse_window_at({feet.x, feet.y - HEAD, feet.z}, x, y)) shown.tags.push_back({x, y, m.place + 1, all_gold || m.place == gold_place});
    }
    shown.pods.chosen = gold_place;
    shown.pods.all = all_gold;
}

bool open_menu(u32 me, const Target& t, int mx, int my, const Window& win) {
    s_menu_members = members_for(me, t);
    if (s_menu_members.empty()) return false;
    s_menu_target = t;
    s_menu = menu_layout(win.u, (int)s_menu_members.size());
    // the first choice is already under the pointer: the one a tap would have sent
    const int nearest = place_of_member(s_menu_members, who_would_go(me, t));
    s_menu_nearest = 0;
    for (int i = 0; i < (int)s_menu_members.size(); i++) if (s_menu_members[i].place == nearest) s_menu_nearest = i;
    const Box& first = s_menu.chips[s_menu_nearest];
    const int edge = (int)(8 * win.u);
    s_menu_x = std::clamp(mx - first.x - first.w / 2, win.left + edge, std::max(win.left + edge, win.left + win.wide - s_menu.w - edge));
    s_menu_y = std::clamp(my - first.y - first.h / 2, win.top + edge, std::max(win.top + edge, win.top + win.high - s_menu.h - edge));
    s_away = 0;
    s_phase = MENU;
    return true;
}

// The button is down
void held_step(Shown& shown, u32 me, bool key, bool click, bool back, bool have, int mx, int my, const Window& win) {
    s_held++;
    const Target t = have ? target_at(me, mx, my, win) : Target{};
    const std::vector<Member> members = members_for(me, t);
    if (back) { s_phase = OVER; return; }
    if (click && t.word != W_NONE && open_menu(me, t, mx, my, win)) return;
    const bool all = s_held >= HOLD_FRAMES;
    if (!key) {
        if (t.word != W_NONE && !members.empty()) give(me, t, all ? pointer_order::ALL : pointer_order::NEAREST, -1);
        s_phase = IDLE;
        return;
    }
    const int nearest = t.word == W_NONE ? -1 : place_of_member(members, who_would_go(me, t));
    shown.giving = have;
    shown.word = t.word;
    shown.all = all && !members.empty();
    shown.number = members.empty() ? 0 : nearest + 1;
    shown.unarmed = members.empty() && !members_to_send(me).empty();
    shown.filled = std::min(FILLED, s_held * FILLED / HOLD_FRAMES);
    shown.x = mx;
    shown.y = my;
    show_mark(shown, t, win);
    show_tags(shown, members, all || t.word == W_NONE ? -1 : nearest, all && t.word != W_NONE);
}

// The menu is open
void menu_step(Shown& shown, u32 me, bool key, bool click, bool back, bool have, int mx, int my, const Window& win) {
    const Target& t = s_menu_target;
    const bool there = !t.about_thing || pointer_orders::thing_at(t.kind, shots::vector_at(t.thing + thing::POSITION)) == t.thing;
    int hot = -1;
    for (int i = 0; have && i < (int)s_menu.chips.size(); i++)
        if (s_menu.chips[i].has(mx - s_menu_x, my - s_menu_y)) hot = i;
    const bool on_menu = have && Box{s_menu_x, s_menu_y, s_menu.w, s_menu.h}.has(mx, my);
    s_away = on_menu ? 0 : s_away + 1;
    const int members = (int)s_menu_members.size();
    if (click && hot >= 0 && there) {
        if (hot == members) give(me, t, pointer_order::ALL, -1);
        else give(me, t, pointer_order::MEMBER, s_menu_members[hot].place);
    }
    // what it was about is gone, someone of the team came or went, a click anywhere, or nobody looks at it any more
    if (!there || !(members_for(me, t) == s_menu_members) || click || back || s_away >= MENU_FRAMES) {
        s_phase = key ? OVER : IDLE;
        return;
    }
    shown.menu = true;
    shown.menu_x = s_menu_x;
    shown.menu_y = s_menu_y;
    shown.menu_word = t.word;
    shown.hot = hot;
    shown.nearest = s_menu_nearest;
    for (const Member& m : s_menu_members) shown.numbers.push_back(m.place + 1);
    show_mark(shown, t, win);
    show_tags(shown, s_menu_members, hot >= 0 && hot < members ? s_menu_members[hot].place : -1, hot == members);
}

} // namespace

void order_pointer_input() {
    PadState& pad = g_pads[0];
    const u32 me = unit_of_player(0);
    int mx = -1, my = -1, ww = 0, wh = 0;
    bool left = false;
    const bool have = hud_mouse(mx, my, left);
    const int right_button = key_by_mouse(3);
    const bool key = (pad.buttons & PAD_L1) != 0, start = (pad.buttons & PAD_START) != 0, right = right_button >= 0 && plat_key(right_button);
    const bool key_down = key && !s_key_before, click = have && left && !s_left_before;
    const bool back = (right && !s_right_before) || (start && !s_start_before);
    s_key_before = key;
    s_left_before = have && left;
    s_right_before = right;
    s_start_before = start;
    const bool battle = g_settings.mouse_orders && !netplay_active() && mem_read32(BATTLE_STATE) == 1 && battle_is_loaded() && !battle_over() &&
                        !online_pause_open() && !loading_screen_is_on() && me && hud_window(ww, wh);
    if (!battle) {
        s_phase = IDLE;
        s_rest = REST_FRAMES;
        s_sent_frames = 0;
        s_start_taken = false;
        s_out.reset();
        publish({});
        return;
    }
    const Window win = window_of(ww, wh);
    // is the pointer what the player looks at?
    if (have && (mx != s_last_x || my != s_last_y || left)) s_rest = 0;
    else if (s_rest < REST_FRAMES) s_rest++;
    s_last_x = mx;
    s_last_y = my;
    const bool pointing = have && s_rest < REST_FRAMES && !platform_pad_used() && !(pad.buttons & PAD_R2) && mouse_in_view(mx, my);
    if (me != s_me && s_phase != IDLE) s_phase = OVER; // the player went on to another Buddy: the order was the other's to give
    s_me = me;

    Shown shown;
    shown.pods.numbered = true;
    if (key_down && pointing && (s_phase == IDLE || s_phase == MENU)) {
        s_phase = HELD;
        s_held = 0;
    }
    const Phase phase = s_phase;
    if (phase == HELD) held_step(shown, me, key, click, back, have, mx, my, win);
    else if (phase == MENU) menu_step(shown, me, key, click, back, have, mx, my, win);
    else if (phase == OVER && !key) s_phase = IDLE;
    // the game's own orders do not hear the button meanwhile, nor does the pause open for the press that took an order back
    if (phase != IDLE) pad.buttons &= (u16)~PAD_L1;
    if (phase != IDLE && phase != OVER && back && start) s_start_taken = true;
    if (!start) s_start_taken = false;
    if (s_start_taken) pad.buttons &= (u16)~PAD_START;
    if (s_sent_frames > 0 && s_phase == IDLE) {
        s_sent_frames--;
        shown.pods.chosen = s_sent_place;
        shown.pods.all = s_sent_all;
    }
    publish(shown);
}

void order_pointer_send() {
    const u16 DPAD = PAD_UP | PAD_RIGHT | PAD_DOWN | PAD_LEFT;
    PadState& pad = g_pads[0];
    if (!s_out || (pad.buttons & DPAD) == DPAD) return; // a pick of a Buddy or of the build boxes goes first
    pointer_orders::put_in_frame(pad, *s_out);
    s_out.reset();
}

bool order_pointer_takes_mouse() { return s_phase == HELD || s_phase == MENU; }

bool order_pointer_on_menu() {
    int x = -1, y = -1;
    bool left = false;
    return s_phase == MENU && hud_mouse(x, y, left) && Box{s_menu_x, s_menu_y, s_menu.w, s_menu.h}.has(x, y);
}

OrderPods order_pointer_pods() {
    std::lock_guard<std::mutex> g(s_mx);
    return s_shown.pods;
}

// ---------------------------------------------------------------- the presenter draws it
namespace {

struct Piece {
    VecPic p;
    FpsOverlay o;
    std::string key;
    // true: it is to be painted again, w x h
    bool begin(const std::string& its_key, int w, int h) {
        if (its_key == key) return false;
        key = its_key;
        p.size(w, h);
        return true;
    }
    const FpsOverlay* at(int x, int y) {
        if (o.rgba != p.px.data() || o.w != p.w || o.h != p.h) o.version++;
        o.rgba = p.px.data();
        o.w = p.w;
        o.h = p.h;
        o.x = x;
        o.y = y;
        return &o;
    }
    void painted() { o.version++; }
};

Piece s_mark, s_tag[PLACES], s_word, s_menu_piece;

std::string words(const char* english) { return in_players_language(english); }

const FpsOverlay* mark_piece(const Shown& s, float u) {
    if (!s.mark) return nullptr;
    if (s.mark_on_ground) { // over the place, its tip on it
        const int size = (int)std::ceil(56 * u);
        if (s_mark.begin("arrow " + std::to_string(size), size, size)) {
            hd_arrow_down(s_mark.p, size / 2.f, size / 2.f, size * 0.86f);
            s_mark.painted();
        }
        return s_mark.at(s.mark_x - size / 2, s.mark_y - size);
    }
    const int room = (int)std::ceil(14 * u), w = s.mark_w + 2 * room, h = s.mark_h + 2 * room;
    if (s_mark.begin("corners " + std::to_string(w) + " " + std::to_string(h), w, h)) {
        hd_corners(s_mark.p, w / 2.f, h / 2.f, (float)s.mark_w, (float)s.mark_h, u, GOLD);
        s_mark.painted();
    }
    return s_mark.at(s.mark_x - w / 2, s.mark_y - h / 2);
}

const FpsOverlay* tag_piece(Piece& piece, const Tag& tag, float u) {
    const float r = 20 * u;
    const int size = (int)std::ceil(2 * r + 8 * u);
    if (piece.begin(std::to_string(tag.number) + (tag.gold ? " gold " : " ") + std::to_string(size), size, size)) {
        hd_number(piece.p, tag.number, size / 2.f, size / 2.f, r, u, tag.gold);
        piece.painted();
    }
    return piece.at(tag.x - size / 2, tag.y - size);
}

// The word at the pointer: the order, then who goes, and under them the half second that makes it everyone's
const FpsOverlay* word_piece(const Shown& s, const Window& win) {
    if (!s.giving || s.word == W_NONE) return nullptr;
    const float u = win.u, edge = 16 * u, high = 26 * u, disc = 19 * u;
    const std::string word = words(WORD[s.word]), all = words("ALL"), nobody = words(s.unarmed ? "NO ONE HAS A WEAPON" : "NO ONE TO SEND");
    const bool anyone = s.number > 0 || s.all;
    const std::string who = s.all ? all : anyone ? std::string() : nobody;
    const float word_w = vec_text_width(word, high / 0.71f), who_w = !who.empty() ? vec_text_width(who, high / 0.71f) : s.number > 0 ? 2 * disc : 0;
    // under them, small: that a click chooses who goes, which nobody finds out alone
    const std::string hint = anyone ? words("CLICK: WHO GOES?") : std::string();
    const float hint_high = 15 * u, hint_w = hint.empty() ? 0 : vec_text_width(hint, hint_high / 0.71f);
    const int w = (int)std::ceil(edge + std::max(word_w + 14 * u + who_w, hint_w) + edge), h = (int)std::ceil((hint.empty() ? 64 : 86) * u);
    const std::string key = word + "|" + who + "|" + hint + "|" + std::to_string(s.number) + "|" + std::to_string(s.filled) + "|" + std::to_string(w);
    if (s_word.begin(key, w, h)) {
        VecPic& p = s_word.p;
        hd_plate(p, 0, 0, (float)w, (float)h, 18 * u, u, PLATE_NIGHT, 0.9f);
        const float middle = 27 * u;
        hd_line(p, word, edge, middle, high, word_w + 1, -1, anyone ? GOLD : 0xB8C0BA);
        const float x = edge + word_w + 14 * u;
        if (!who.empty()) hd_line(p, who, x, middle, high, who_w + 1, -1, WHITE);
        else if (s.number > 0) hd_number(p, s.number, x + disc, middle, disc, u, true);
        // the bar fills while the button is held: full, it is for all
        const float bar_w = w - 2 * edge, bar_y = 49 * u, bar_h = 5 * u;
        if (anyone) {
            vec_rect(p, edge, bar_y, bar_w, bar_h, bar_h / 2, INK, 0.8f);
            if (s.filled > 0) vec_rect(p, edge, bar_y, bar_w * s.filled / FILLED, bar_h, bar_h / 2, s.all ? GOLD : WHITE);
        }
        if (!hint.empty()) hd_line(p, hint, edge, 69 * u, hint_high, hint_w + 1, -1, 0xB8C0BA);
        s_word.painted();
    }
    // below the pointer, to its right; inside the picture
    const int x = std::clamp(s.x + (int)(26 * u), win.left, std::max(win.left, win.left + win.wide - w));
    const int y = std::clamp(s.y + (int)(30 * u), win.top, std::max(win.top, win.top + win.high - h));
    return s_word.at(x, y);
}

const FpsOverlay* menu_piece(const Shown& s, const Window& win) {
    if (!s.menu) return nullptr;
    const float u = win.u;
    const int members = (int)s.numbers.size();
    const MenuLayout m = menu_layout(u, members);
    std::string key = std::to_string(s.menu_word) + "|" + std::to_string(s.hot) + "|" + std::to_string(s.nearest) + "|" + std::to_string(m.w) + "|" + std::to_string(g_settings.language);
    for (int number : s.numbers) key += "," + std::to_string(number);
    if (s_menu_piece.begin(key, m.w, m.h)) {
        VecPic& p = s_menu_piece.p;
        hd_plate(p, 0, 0, (float)m.w, (float)m.h, 22 * u, u, PLATE_NIGHT, 0.93f);
        const float edge = 18 * u, room = m.w - 2 * edge;
        hd_line(p, words(WORD[s.menu_word]), edge, 32 * u, 26 * u, room, -1, GOLD);
        hd_line(p, words("WHO GOES?"), edge, 64 * u, 16 * u, room, -1, WHITE);
        for (int i = 0; i <= members; i++) {
            const Box& c = m.chips[i];
            const bool hot = i == s.hot;
            const float cx = c.x + c.w / 2.f, cy = c.y + c.h / 2.f, r = c.h / 2.f - 3 * u;
            if (i < members) {
                // a ring round the one a tap would have sent
                if (i == s.nearest && !hot) vec_circle(p, cx, cy, r + 4 * u, VEC_NONE, GOLD, 3 * u);
                hd_number(p, s.numbers[i], cx, cy, r, u, hot);
                continue;
            }
            vec_rect(p, (float)c.x, c.y + 3 * u, (float)c.w, c.h - 6 * u, r, hot ? 0xF6C81C : WHITE, hot ? 1 : 0.9f);
            vec_rect(p, c.x + 2.5f * u, c.y + 5.5f * u, c.w - 5 * u, c.h - 11 * u, r - 2.5f * u, hot ? 0xF6C81C : INK);
            const std::string all = words("ALL");
            const float size = 30 * u, w = std::min(vec_text_width(all, size), c.w - 16 * u);
            vec_text(p, all, cx - w / 2, cy + size * 0.36f, size * w / std::max(1.f, vec_text_width(all, size)), 0, hot ? INK : WHITE);
        }
        s_menu_piece.painted();
    }
    return s_menu_piece.at(s.menu_x, s.menu_y);
}

} // namespace

int order_pointer_overlays(int ww, int wh, const FpsOverlay** out) {
    for (int i = 0; i < ORDER_OVERLAYS; i++) out[i] = nullptr;
    if (ww <= 0 || wh <= 0) return 0;
    Shown s;
    {
        std::lock_guard<std::mutex> g(s_mx);
        s = s_shown;
    }
    if (loading_screen_is_on() || !(s.giving || s.menu)) return 0;
    const Window win = window_of(ww, wh);
    int n = 0;
    out[n++] = mark_piece(s, win.u);
    for (int i = 0; i < (int)s.tags.size() && i < PLACES; i++) out[n++] = tag_piece(s_tag[i], s.tags[i], win.u);
    out[n++] = word_piece(s, win);
    out[n++] = menu_piece(s, win);
    return n;
}
