// order_pointer.cpp - orders with the mouse, of this machine's player (offline the first; there is no setting for them, online the
// host says whether the match has them: MatchRules.orders): with the pointer on a thing of the battle, or on the ground, the orders
// button gives the game's own order about that.
//
// A tap sends the free Buddy nearest to it. Held for half a second and let go, it sends them all. Held with a click on the
// thing, a menu asks who goes, and a click on a number there sends him. The right button, or the pause's, takes it back.
// While the button is down the order's word is at the pointer, what it is about has yellow corners and the Buddies wear
// their numbers, the one who would go on gold, and with a gold line around him in the HD look (order_pointer_marks); the pods
// at the top have those numbers all the time.
//
// A teammate, or his pod, is spoken to himself: a tap calls him, and the click opens his own menu, where each row is something
// he can be told and a click on it tells him at once. Under the pods a panel says who is at what, as long as someone is: a
// click on a number there opens that one's menu, the cross of a row calls back those of the row, and a button calls everyone.
// A Buddy that is called drops what it was at: one with nothing to do goes with its player by itself, which is the game's.
// With the panel's tick on, a new order waits for its turn after what the Buddy is at (order_queue.cpp), and the row of who
// has more to do shows the signs of that: the pointer on one says what it is and marks what it is about, a click takes it out.
//
// With the binoculars up the middle of the picture is the pointer, for a controller as for the keys: a tap sends the nearest,
// and the button held brings the menu, which the pad's directions go through and letting go answers; one button takes it
// back and another turns the tick. The right stick's button puts the pad on the panel: its directions go through the tick, the
// numbers, the crosses and the signs, a button does there what a click would, and the one that takes an order back leaves it.
//
// All of this is this machine's own. The battle gets one frame of the pad (pointer_orders.cpp) and does the rest, on
// every machine alike. With the pointer at rest for a while or with a controller in use, and the binoculars down, the button
// is the game's own, about what the Buddy has ahead, as it is without the setting.
#include "order_queue.h"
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
#include <algorithm>
#include <cmath>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

namespace {

using namespace order_hud;

const u32 BATTLE_STATE = ra(0x800BDF8Cu); // 1: running
const int HOLD_FRAMES = 28;  // the button held this long is for all: the game's own half second
const int REST_FRAMES = 300; // a pointer that has not moved for this long is not looked at
const int MENU_FRAMES = 180; // the menu goes by itself with the pointer away from it for this long
const int SENT_FRAMES = 50;  // the pod of who was sent stays on gold for this long
const int HEAD = 400;        // world units from a Buddy's feet to just over its head
const int PLACES = team::UNIT_PLACES;

// ---------------------------------------------------------------- what the pointer is on
maths::Vector middle_of(u32 thing) { return shots::vector_at(thing + thing::BODY + body::POSITION); }

// The order the game's own menu of orders has for a thing (values/minds.txt, states 41 to 45): by whose it is
Word word_for(u32 me, ThingKind kind, u32 thing) {
    const u32 mine = unit::team(me);
    switch (kind) {
    case KIND_UNIT:
        if (unit::state_flags(thing) & unit::GONE) return W_NONE;   // it dies: it lies there for some seconds more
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
Scenery scenery_at_pointer(u32 me, const maths::Vector& near_place, int mx, int my, double BASE_REACH, double REACH_OF_OTHERS) {
    constexpr s32 REACH = 1024, MOST_SECTORS = 4;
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
// when there is none of them. The mouse on the HUD: the Buddy of the pod it is on, or nothing. binoculars: not 0 when the
// player looks through them and mx, my is the picture's middle: the window pixels round it that they take in, for every kind
Target target_at(u32 me, int mx, int my, double binoculars, const Window& win) {
    const bool mouse = binoculars <= 0;
    if (!mouse_in_view(mx, my)) return {};
    // a pod is its Buddy; the HUD's other buttons are their own, and no order is about what is behind them
    if (const int pod = mouse ? buddy_pick_hot() : -1; pod >= 0) {
        const u32 one = team::units(unit::team(me), (u32)pod);
        return one && word_for(me, KIND_UNIT, one) == W_FOLLOW ? Target{W_FOLLOW, true, KIND_UNIT, one, {}} : Target{};
    }
    if (mouse && (menu_button_under(mx, my) || build_hud_under(mx, my) || order_pointer_under(mx, my))) return {};
    maths::Vector ground{};
    const bool on_ground = mouse_ground_at(mx, my, ground);
    const maths::Vector near_place = on_ground ? ground : shots::vector_at(me + unit::POSITION);
    static const struct { ThingKind kind; double reach; } KINDS[] = {{KIND_UNIT, 0.055}, {KIND_VEHICLE, 0.085}, {KIND_CRATE, 0.065}};
    Target found;
    double least = 1; // of a kind's reach
    for (const auto& one : KINDS) {
        const double reach = mouse ? one.reach * win.high : binoculars;
        const u32 thing = thing_at_pointer(one.kind, near_place, mx, my, reach);
        const Word word = thing ? word_for(me, one.kind, thing) : W_NONE;
        int wx = 0, wy = 0;
        if (word == W_NONE || !mouse_window_at(middle_of(thing), wx, wy)) continue;
        const double away = std::hypot(wx - mx, wy - my) / reach;
        if (away >= least) continue;
        least = away;
        found = {word, true, one.kind, thing, {}};
    }
    const Scenery scenery = scenery_at_pointer(me, near_place, mx, my, mouse ? 0.14 * win.high : binoculars, mouse ? 0.07 * win.high : binoculars);
    if (scenery.away < least) found = {word_for(me, KIND_SCENERY, scenery.thing), true, KIND_SCENERY, scenery.thing, {}};
    if (found.word != W_NONE) return found;
    if (on_ground) return {W_GO, false, KIND_UNIT, 0, ground};
    return {};
}

// ---------------------------------------------------------------- who can be sent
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

Member member_at(const std::vector<Member>& members, int place) {
    for (const Member& m : members) if (m.place == place) return m;
    return {0, -1};
}

// A Buddy's place in his team's list, -1 none
int place_in_team(u32 one) {
    for (int place = 0; place < PLACES; place++) if (team::units(unit::team(one), (u32)place) == one) return place;
    return -1;
}

bool s_queued; // the panel's tick: a new order waits for its turn after what the Buddy is at

// An order to attack what only a weapon hurts: who has none would not go (ai_team_orders.cpp)
bool takes_weapon(u32 me, const Target& t) { return t.about_thing && ai_order_takes_weapon(me, t.kind, t.thing); }

// Those of them that an order about that can be given to. why_not: with none of them, whether it is for the weapon or for the
// jobs they already have
enum WhyNot { NO_ONE_THERE, UNARMED, FULL };
std::vector<Member> members_for(u32 me, const Target& t, WhyNot* why_not = nullptr) {
    std::vector<Member> found = members_to_send(me);
    const auto leave_out = [&](WhyNot why, auto cannot) {
        const bool any = !found.empty();
        found.erase(std::remove_if(found.begin(), found.end(), cannot), found.end());
        if (why_not && any && found.empty()) *why_not = why;
    };
    if (why_not) *why_not = NO_ONE_THERE;
    if (takes_weapon(me, t)) leave_out(UNARMED, [](const Member& m) { return !ai_unit_has_a_shot(m.unit); });
    leave_out(FULL, [&](const Member& m) { return !order_queue::has_room(m, t, s_queued); });
    return found;
}

// The one of them a tap sends, by his place: the nearest to what the order is about of who has nothing to do, or with no one
// free the nearest of all. -1 none
int who_would_go(const std::vector<Member>& members, const Target& t) {
    const maths::Vector place = place_of(t);
    int found = -1;
    bool found_free = false;
    s64 least = 0;
    for (const Member& m : members) {
        const maths::Vector at = shots::vector_at(m.unit + unit::POSITION);
        const s64 x = at.x - place.x, z = at.z - place.z, distance = x * x + z * z;
        const bool is_free = order_queue::is_free(m);
        if (found >= 0 && (found_free && !is_free)) continue;
        if (found >= 0 && found_free == is_free && distance >= least) continue;
        found = m.place;
        found_free = is_free;
        least = distance;
    }
    return found;
}

// The panel's rows: an order's word and who is at it. Who has more to do after it has a row of his own, and so have the driver
// whose vehicle takes the crates he fetches, and the Buddy the player steers when what he had waits for him
std::vector<PanelRow> rows_of(u32 me, const std::vector<Member>& members) {
    const auto words_then = [](u32 unit) {
        std::vector<int> words;
        for (const Target& t : order_queue::then(unit)) words.push_back(t.word == W_GO ? W_STAY : t.word);
        return words;
    };
    std::vector<PanelRow> rows, of_one;
    for (int word = W_NONE + 1; word < WORDS; word++) {
        PanelRow row;
        row.word = word;
        for (const Member& m : members) {
            if (order_queue::at(m) != word) continue;
            const std::vector<int> then = words_then(m.unit);
            const order_queue::Load its = word == W_FETCH ? order_queue::load_of(m.unit) : order_queue::Load{};
            if (then.empty() && !its.holds) row.places.push_back(m.place);
            else of_one.push_back({word, {m.place}, false, false, then, its.crates, its.holds});
        }
        row.everyone = row.places.size() > 1 && row.places.size() == members.size();
        if (!row.places.empty()) rows.push_back(row);
    }
    rows.insert(rows.end(), of_one.begin(), of_one.end());
    if (order_queue::waits(me)) rows.push_back({W_NONE, {place_in_team(me)}, false, true, words_then(me), 0, 0});
    return rows;
}

// The base of his team that a Buddy can be told to defend, 0 none
u32 base_of(u32 me) {
    const u32 its_pad = team::pad(unit::team(me)), base = its_pad ? pad::base_thing(its_pad) : 0;
    return base && word_for(me, KIND_SCENERY, base) == W_DEFEND_BASE ? base : 0;
}

// ---------------------------------------------------------------- what the presenter draws
std::mutex s_mx; // shared with the presenter
Shown s_shown;
Box s_panel_box, s_menu_box; // where the panel and the open menu are, for who asks what the pointer is on

void publish(const Shown& shown, const Box& panel, const Box& menu) {
    std::lock_guard<std::mutex> g(s_mx);
    s_shown = shown;
    s_panel_box = panel;
    s_menu_box = menu;
}

// ---------------------------------------------------------------- this machine's player gives an order
// HELD: the button is down. MENU, MATE: a menu is open, a thing's or a teammate's. OVER: given or taken back with the button
// still down, which does nothing more until let go. PANEL: the pad is on the panel
enum Phase { IDLE, HELD, MENU, MATE, OVER, PANEL };
Phase s_phase;
bool s_by_pad;                               // it is given with the binoculars up: the picture's middle points, the menus are the pad's
bool s_from_panel;                           // or the pad opened the menu from the panel: its button answers, and the pad goes back there
int s_pick;                                  // in a menu of the pad's: the chip or the row that letting go gives
int s_line, s_along;                         // the pad on the panel: which of its lines (lines_of), and how far along it
int s_way_x, s_way_y;                        // the pad's directions as they were held last
bool s_circle_before, s_square_before, s_cross_before, s_r3_before;
u16 s_buttons_taken;                         // the pad's buttons that an order or the panel took: theirs until they are let go
int s_held;                                  // frames the button has been down
bool s_key_before, s_left_before, s_right_before, s_start_before;
bool s_start_taken;                          // the pause's button took an order back: it does not open the pause while it is down
bool s_click_taken;                          // this frame's click was an order's: it is not a pick of a pod as well
int s_rest = REST_FRAMES, s_last_x = -1, s_last_y = -1;
u32 s_me;                                    // who gives it
Target s_menu_target;
std::vector<Member> s_menu_members;
MenuLayout s_menu;
int s_menu_x, s_menu_y, s_menu_nearest, s_away; // s_away: frames the pointer has been off the menu
Member s_mate;                               // whose menu is open
MateLayout s_mate_menu;
bool s_panel_open = true;
u32 s_sent;                                  // whose pods are on gold after an order, a bit for each place
int s_sent_frames;

u32 bits_of(const std::vector<Member>& members) {
    u32 bits = 0;
    for (const Member& m : members) bits |= 1u << m.place;
    return bits;
}

// An order has just gone to those: their pods go on gold for a while, and the controller in hand shakes
void show_sent(u32 bits) {
    s_sent = bits;
    s_sent_frames = SENT_FRAMES;
    if (platform_pad_used()) gamepad_tap();
}

void give(const Member& m, const Target& t) {
    order_queue::tell(m, t, s_queued);
    show_sent(1u << m.place);
}

// To all of them that it can be given to
void give_all(u32 me, const Target& t) {
    const std::vector<Member> members = members_for(me, t);
    order_queue::tell_all(members, members_to_send(me), t, s_queued);
    show_sent(bits_of(members));
}

// A Buddy is called: about himself, as a tap on him is
void call_back(const Member& m) { give(m, {W_FOLLOW, true, KIND_UNIT, m.unit, {}}); }
void call_everyone(u32 me) { give_all(me, {W_FOLLOW, true, KIND_UNIT, me, {}}); }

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

// The numbers over the Buddies that can be sent, on gold those of `gold`, a bit for each place; their pods too
void show_tags(Shown& shown, const std::vector<Member>& members, u32 gold) {
    for (const Member& m : members) {
        const maths::Vector feet = shots::vector_at(m.unit + unit::POSITION);
        int x = 0, y = 0;
        if (mouse_window_at({feet.x, feet.y - HEAD, feet.z}, x, y)) shown.tags.push_back({x, y, m.place + 1, (gold >> m.place & 1) != 0});
    }
    shown.pods.gold = gold;
}

// A menu's place: its corner at x, y if that is inside the picture, or as near as it fits
void put_menu(int x, int y, int w, int h, const Window& win) {
    const int edge = (int)(8 * win.u);
    s_menu_x = std::clamp(x, win.left + edge, std::max(win.left + edge, win.left + win.wide - w - edge));
    s_menu_y = std::clamp(y, win.top + edge, std::max(win.top + edge, win.top + win.high - h - edge));
    s_away = 0;
}

// What the player's hands do in a frame
struct Hand {
    bool key = false;             // the orders button is down
    bool let_go = false;          // it is let go; with the binoculars up, or they are
    bool click = false;           // of the left button, for the menus of the mouse
    bool back = false;            // what is being given is taken back
    bool have = false;            // the order points somewhere: x, y, a window pixel
    int x = 0, y = 0;
    double binoculars = 0;        // not 0 with the binoculars up: how far round x, y they take things in (target_at)
    int step_x = 0, step_y = 0;   // a direction of the pad just pressed, for its menus
    bool requeued = false;        // the pad's button has turned the tick
};

// What follows a menu
Phase after_menu(const Hand& hand) { return s_from_panel ? PANEL : hand.key ? OVER : IDLE; }

// A menu of the pad's is under the picture's middle, clear of what is looked at
void put_pad_menu(const Hand& hand, int w, int h, const Window& win) { put_menu(hand.x - w / 2, hand.y + (int)(90 * win.u), w, h, win); }

bool open_menu(u32 me, const Target& t, const Hand& hand, const Window& win) {
    s_menu_members = members_for(me, t);
    if (s_menu_members.empty()) return false;
    s_menu_target = t;
    s_menu = menu_layout(win.u, (int)s_menu_members.size(), s_by_pad);
    const int nearest = who_would_go(s_menu_members, t);
    s_menu_nearest = 0;
    for (int i = 0; i < (int)s_menu_members.size(); i++) if (s_menu_members[i].place == nearest) s_menu_nearest = i;
    if (s_by_pad) { // all of them are chosen at first, as the button held without the menu sends them all
        s_pick = (int)s_menu_members.size();
        put_pad_menu(hand, s_menu.w, s_menu.h, win);
    } else { // the first choice is already under the pointer: the one a tap would have sent
        const Box& first = s_menu.chips[s_menu_nearest];
        put_menu(hand.x - first.x - first.w / 2, hand.y - first.y - first.h / 2, s_menu.w, s_menu.h, win);
    }
    s_phase = MENU;
    return true;
}

// A teammate's menu, its corner at x, y: no row is under the pointer yet, so that a second click by mistake tells him nothing
void open_mate(const Member& mate, int x, int y, const Window& win) {
    s_mate = mate;
    s_mate_menu = mate_layout(win.u, s_by_pad);
    put_menu(x, y, s_mate_menu.w, s_mate_menu.h, win);
    s_phase = MATE;
}

// The teammate that an order about that is spoken to himself, by his place; -1: it is about something else
int mate_of(const std::vector<Member>& members, const Target& t) {
    return t.about_thing && t.kind == KIND_UNIT && t.word == W_FOLLOW ? place_of_member(members, t.thing) : -1;
}

// The button is down
void held_step(Shown& shown, u32 me, const Hand& hand, const Window& win) {
    s_held++;
    const Target t = hand.have ? target_at(me, hand.x, hand.y, hand.binoculars, win) : Target{};
    WhyNot why_not = NO_ONE_THERE;
    const std::vector<Member> members = members_for(me, t, &why_not);
    const int mate = mate_of(members, t);
    const int nearest = t.word == W_NONE ? -1 : mate >= 0 ? mate : who_would_go(members, t);
    const bool held_long = s_held >= HOLD_FRAMES;
    if (hand.back) { s_phase = OVER; return; }
    // the mouse's click, or the pad's button held: his menu, or the one that asks who goes
    if (s_by_pad ? held_long && !hand.let_go : hand.click) {
        if (mate >= 0 && s_by_pad) { // under the middle, with the row a tap gives chosen
            s_pick = ROW_FOLLOW;
            open_mate({t.thing, mate}, 0, 0, win);
            put_pad_menu(hand, s_mate_menu.w, s_mate_menu.h, win);
            return;
        }
        if (mate >= 0) { // beside the pointer; from his pod, under the pods
            int right = 0, under_pods = 0;
            const bool on_pod = buddy_pick_hot() >= 0 && hud_view_orders_place(right, under_pods);
            open_mate({t.thing, mate}, hand.x + (int)(30 * win.u), on_pod ? under_pods : hand.y - (int)(40 * win.u), win);
            return;
        }
        if (t.word != W_NONE && open_menu(me, t, hand, win)) return;
    }
    if (hand.let_go) {
        if (held_long && nearest >= 0) give_all(me, t);
        else if (nearest >= 0) give(member_at(members, nearest), t);
        s_phase = hand.key ? OVER : IDLE;
        return;
    }
    const bool all = held_long && !s_by_pad;
    shown.giving = hand.have;
    shown.word = t.word;
    shown.all = all && !members.empty();
    shown.number = members.empty() ? 0 : nearest + 1;
    shown.unarmed = why_not == UNARMED;
    shown.full = why_not == FULL;
    shown.to_mate = mate >= 0;
    shown.filled = std::min(FILLED, s_held * FILLED / HOLD_FRAMES);
    shown.x = hand.x;
    shown.y = hand.y;
    show_mark(shown, t, win);
    show_tags(shown, members, t.word == W_NONE ? 0 : all ? bits_of(members) : nearest >= 0 ? 1u << nearest : 0);
}

// The menu of a thing is open
void menu_step(Shown& shown, u32 me, const Hand& hand, const Window& win) {
    const Target& t = s_menu_target;
    const bool there = !t.about_thing || pointer_orders::thing_at(t.kind, shots::vector_at(t.thing + thing::POSITION)) == t.thing;
    // the tick turned: who can be told this is not the same
    if (hand.requeued && there && !members_for(me, t).empty()) open_menu(me, t, hand, win);
    const int members = (int)s_menu_members.size();
    int hot = -1;
    if (s_by_pad) hot = s_pick = (s_pick + hand.step_x + hand.step_y + members + 1) % (members + 1);
    for (int i = 0; !s_by_pad && hand.have && i < (int)s_menu.chips.size(); i++)
        if (s_menu.chips[i].has(hand.x - s_menu_x, hand.y - s_menu_y)) hot = i;
    const bool on_menu = s_by_pad || (hand.have && Box{s_menu_x, s_menu_y, s_menu.w, s_menu.h}.has(hand.x, hand.y));
    s_away = on_menu ? 0 : s_away + 1;
    const bool answered = s_by_pad ? hand.let_go : hand.click;
    if (answered && hot >= 0 && there) {
        if (hot == members) give_all(me, t);
        else give(s_menu_members[hot], t);
    }
    // what it was about is gone, someone of the team came or went, it is answered, or nobody looks at it any more
    if (!there || !(members_for(me, t) == s_menu_members) || answered || hand.back || s_away >= MENU_FRAMES) {
        s_phase = after_menu(hand);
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
    show_tags(shown, s_menu_members, hot == members ? bits_of(s_menu_members) : hot >= 0 ? 1u << s_menu_members[hot].place : 0);
}

// A row of a teammate's menu is clicked: he is told
void tell_mate(const Member& mate, MateRow row, u32 base) {
    switch (row) {
    case ROW_FOLLOW: call_back(mate); break;
    case ROW_DEFEND: give(mate, {W_DEFEND_BASE, true, KIND_SCENERY, base, {}}); break;
    case ROW_STAY: give(mate, {W_STAY, false, KIND_UNIT, 0, shots::vector_at(mate.unit + unit::POSITION)}); break;
    case ROW_SWITCH:
        buddy_pick_ask(mate.place);
        plog("order with the mouse: the player goes on to buddy %d\n", mate.place + 1);
        break;
    default: break;
    }
}

// The menu of a teammate is open
void mate_step(Shown& shown, u32 me, const Hand& hand, const Window& win) {
    const bool there = place_of_member(members_to_send(me), s_mate.unit) == s_mate.place;
    const u32 base = base_of(me);
    const auto can_be = [&](int row) { return row != ROW_DEFEND || base; };
    int hot = -1;
    if (s_by_pad) {
        const int step = hand.step_y + hand.step_x;
        do s_pick = (s_pick + step + MATE_ROWS) % MATE_ROWS;
        while (step && !can_be(s_pick));
        hot = can_be(s_pick) ? s_pick : -1;
    }
    for (int i = 0; !s_by_pad && hand.have && i < MATE_ROWS; i++)
        if (s_mate_menu.rows[i].has(hand.x - s_menu_x, hand.y - s_menu_y) && can_be(i)) hot = i;
    const bool on_menu = s_by_pad || (hand.have && Box{s_menu_x, s_menu_y, s_mate_menu.w, s_mate_menu.h}.has(hand.x, hand.y));
    s_away = on_menu ? 0 : s_away + 1;
    const bool answered = s_by_pad ? hand.let_go : hand.click;
    if (answered && hot >= 0 && there) tell_mate(s_mate, (MateRow)hot, base);
    // he is gone or the player steers him now, it is answered, or nobody looks at it any more
    if (!there || answered || hand.back || s_away >= MENU_FRAMES) {
        s_phase = after_menu(hand);
        return;
    }
    shown.mate = true;
    shown.mate_x = s_menu_x;
    shown.mate_y = s_menu_y;
    shown.mate_number = s_mate.place + 1;
    shown.mate_job = order_queue::at(s_mate);
    shown.mate_hot = hot;
    shown.mate_has_base = base != 0;
    show_mark(shown, {W_FOLLOW, true, KIND_UNIT, s_mate.unit, {}}, win);
    show_tags(shown, {s_mate}, 1u << s_mate.place);
}

// A number of a row opens that Buddy's menu: not the one that counts the others, nor the one of the Buddy the player steers
bool opens_menu(const PanelRow& row, int chip) { return !row.paused && !((int)row.places.size() > MOST_CHIPS && chip == MOST_CHIPS - 1); }

// What the pad can be on, line under line: the tick, a row's numbers and its cross, the signs of what its Buddy does after, the
// button that calls everyone
std::vector<std::vector<PanelHot>> lines_of(const std::vector<PanelRow>& rows, const PanelLayout& m) {
    std::vector<std::vector<PanelHot>> lines{{{PanelHot::QUEUE, -1, -1}}};
    for (int i = 0; i < (int)m.rows.size(); i++) {
        std::vector<PanelHot> numbers, then;
        for (int c = 0; c < (int)m.rows[i].chips.size(); c++)
            if (opens_menu(rows[i], c)) numbers.push_back({PanelHot::CHIP, i, c});
        numbers.push_back({PanelHot::BACK, i, -1});
        lines.push_back(numbers);
        for (int c = 0; c < (int)m.rows[i].then.size(); c++) then.push_back({PanelHot::THEN, i, c});
        if (!then.empty()) lines.push_back(then);
    }
    if (m.all.w > 0) lines.push_back({{PanelHot::ALL, -1, -1}});
    return lines;
}

// What the pad did for the panel in a frame: a direction just pressed, the button that does what a click would
struct OnPanel { int step_x = 0, step_y = 0; bool press = false; };

// The panel under the pods: the tick, and who is at what. Returns where it is; `click`: one that it may take, and then it is no
// one else's
Box panel_step(Shown& shown, u32 me, bool& click, bool have, int mx, int my, const OnPanel& pad, const Window& win) {
    int right = 0, top = 0;
    if (!hud_view_orders_place(right, top)) return {};
    const bool by_pad = s_phase == PANEL;
    if (by_pad) s_panel_open = true;
    const std::vector<Member> members = members_to_send(me);
    const std::vector<PanelRow> rows = rows_of(me, members);
    const PanelLayout m = panel_layout(win.u, rows, s_panel_open, by_pad);
    const Box box{right - m.w, top, m.w, m.h};
    const int x = mx - box.x, y = my - box.y;
    PanelHot hot;
    if (by_pad) { // where it was, or as near as there still is something
        const std::vector<std::vector<PanelHot>> lines = lines_of(rows, m);
        const int count = (int)lines.size();
        s_line = (std::min(s_line, count - 1) + pad.step_y + count) % count;
        const int in_line = (int)lines[s_line].size();
        s_along = (std::min(s_along, in_line - 1) + pad.step_x + in_line) % in_line;
        hot = lines[s_line][s_along];
    } else if (have && box.has(mx, my) && s_phase != MENU && s_phase != MATE) {
        if (m.head.has(x, y)) hot.part = PanelHot::HEAD;
        if (m.queue.has(x, y)) hot.part = PanelHot::QUEUE;
        if (m.all.has(x, y)) hot.part = PanelHot::ALL;
        for (int i = 0; i < (int)m.rows.size(); i++) {
            if (!m.rows[i].row.has(x, y)) continue;
            hot = {m.rows[i].back.has(x, y) ? PanelHot::BACK : PanelHot::ROW, i, -1};
            for (int c = 0; c < (int)m.rows[i].chips.size(); c++)
                if (m.rows[i].chips[c].has(x, y) && opens_menu(rows[i], c)) hot = {PanelHot::CHIP, i, c};
            for (int c = 0; c < (int)m.rows[i].then.size(); c++)
                if (m.rows[i].then[c].has(x, y)) hot = {PanelHot::THEN, i, c};
        }
    }
    // the Buddy of a row that is one's own
    const auto one_of = [&](const PanelRow& row) { return row.paused ? me : member_at(members, row.places[0]).unit; };
    if ((by_pad ? pad.press : click) && hot.part != PanelHot::NOTHING) {
        if (!by_pad) {
            click = false;
            s_click_taken = true;
        }
        switch (hot.part) {
        case PanelHot::HEAD: s_panel_open = !s_panel_open; break;
        case PanelHot::QUEUE: s_queued = !s_queued; break;
        case PanelHot::ALL: call_everyone(me); break;
        case PanelHot::BACK:
            if (rows[hot.row].paused) order_queue::drop_all(me);
            else if (rows[hot.row].everyone) call_everyone(me);
            else for (int place : rows[hot.row].places) call_back(member_at(members, place));
            break;
        case PanelHot::CHIP: { // his menu, beside the panel: the pad's with the row a tap on him gives chosen
            s_by_pad = s_from_panel = by_pad;
            s_pick = ROW_FOLLOW;
            const MateLayout its = mate_layout(win.u, by_pad);
            const int beside = by_pad ? box.y + m.rows[hot.row].row.y : my - (int)(40 * win.u);
            open_mate(member_at(members, rows[hot.row].places[hot.chip]), box.x - its.w - (int)(10 * win.u), beside, win);
            break;
        }
        case PanelHot::THEN: order_queue::drop(one_of(rows[hot.row]), hot.chip); break;
        default: break;
        }
    }
    shown.panel = true;
    shown.panel_right = right;
    shown.panel_top = top;
    shown.panel_open = s_panel_open;
    shown.panel_rows = rows;
    shown.panel_hot = hot;
    shown.panel_by_pad = by_pad;
    if (hot.row < 0 || (s_phase != IDLE && s_phase != PANEL)) return box;
    // the pointer on a row: who they are, in the battle and among the pods; on a sign of what comes after: what that is about
    std::vector<Member> theirs;
    for (int place : rows[hot.row].places)
        if (!rows[hot.row].paused && (hot.part != PanelHot::CHIP || place == rows[hot.row].places[hot.chip])) theirs.push_back(member_at(members, place));
    show_tags(shown, theirs, bits_of(theirs));
    if (hot.part == PanelHot::THEN) {
        const std::vector<Target> then = order_queue::then(one_of(rows[hot.row]));
        if (hot.chip < (int)then.size()) show_mark(shown, then[hot.chip], win);
    }
    return box;
}

} // namespace

void order_pointer_input() {
    const u16 DPAD = PAD_UP | PAD_RIGHT | PAD_DOWN | PAD_LEFT;
    const u8 STICK_LOW = 0x40, STICK_HIGH = 0xC0; // a stick this far from its middle is a direction held
    PadState& pad = g_pads[0];
    const u32 me = unit_of_player(netplay_local_slot());
    int mx = -1, my = -1, ww = 0, wh = 0;
    bool left = false;
    const bool have = hud_mouse(mx, my, left);
    const int right_button = key_by_mouse(3);
    const bool key = (pad.buttons & PAD_L1) != 0, start = (pad.buttons & PAD_START) != 0, right = right_button >= 0 && plat_key(right_button);
    const bool binoculars = (pad.buttons & PAD_R2) != 0, circle = (pad.buttons & PAD_CIRCLE) != 0, square = (pad.buttons & PAD_SQUARE) != 0;
    const bool cross = (pad.buttons & PAD_CROSS) != 0, r3 = (pad.buttons & PAD_R3) != 0;
    const int way_x = (pad.buttons & PAD_RIGHT || pad.lx > STICK_HIGH) - (pad.buttons & PAD_LEFT || pad.lx < STICK_LOW);
    const int way_y = (pad.buttons & PAD_DOWN || pad.ly > STICK_HIGH) - (pad.buttons & PAD_UP || pad.ly < STICK_LOW);
    const bool key_down = key && !s_key_before;
    const bool circle_down = circle && !s_circle_before, square_down = square && !s_square_before;
    const bool cross_down = cross && !s_cross_before, r3_down = r3 && !s_r3_before;
    const int step_x = way_x != s_way_x ? way_x : 0, step_y = way_y != s_way_y ? way_y : 0;
    const bool back = (right && !s_right_before) || (start && !s_start_before);
    bool click = have && left && !s_left_before;
    s_key_before = key;
    s_left_before = have && left;
    s_right_before = right;
    s_start_before = start;
    s_circle_before = circle;
    s_square_before = square;
    s_cross_before = cross;
    s_r3_before = r3;
    s_way_x = way_x;
    s_way_y = way_y;
    s_click_taken = false;
    const bool battle = netplay_rules().orders && mem_read32(BATTLE_STATE) == 1 && battle_is_loaded() && !battle_over() &&
                        !online_pause_open() && !loading_screen_is_on() && me && hud_window(ww, wh);
    if (!battle) {
        s_phase = IDLE;
        s_rest = REST_FRAMES;
        s_sent_frames = 0;
        s_start_taken = false;
        s_buttons_taken = 0;
        order_queue::forget();
        publish({}, {}, {});
        return;
    }
    const Window win = window_of(ww, wh);
    // is the pointer what the player looks at?
    const bool pointer_used = have && (mx != s_last_x || my != s_last_y || left);
    if (pointer_used) s_rest = 0;
    else if (s_rest < REST_FRAMES) s_rest++;
    s_last_x = mx;
    s_last_y = my;
    const bool by_mouse = have && s_rest < REST_FRAMES && !platform_pad_used() && mouse_in_view(mx, my);
    // the player went on to another Buddy: the order was the other's to give, and the pad is the new one's to steer
    if (me != s_me && s_phase != IDLE) s_phase = s_phase == PANEL ? IDLE : OVER;
    s_me = me;
    // the pad goes on the panel, at the first of those who are at something; it leaves by the same button, by the one that takes
    // an order back, when the pause opens or the mouse is used
    const bool on_panel = s_phase == PANEL; // as the frame begins: the press that leaves it is still the panel's
    if (on_panel && (r3_down || circle_down || start || pointer_used)) s_phase = IDLE;
    else if (s_phase == IDLE && r3_down) {
        s_phase = PANEL;
        s_line = 1;
        s_along = 0;
    }
    order_queue::step(me, members_to_send(me));

    Shown shown;
    shown.pods.numbered = true;
    if (key_down && (binoculars || by_mouse) && s_phase != HELD && s_phase != OVER) {
        s_phase = HELD;
        s_held = 0;
        s_by_pad = binoculars; // through them the picture's middle is what is pointed at, whatever the mouse is on
        s_from_panel = false;
    }
    const Phase phase = s_phase;
    const bool pad_gives = s_by_pad && (phase == HELD || phase == MENU || phase == MATE);
    const bool answers_by_press = pad_gives && s_from_panel;
    if (phase != IDLE && phase != PANEL && click) s_click_taken = true; // while an order is given every click is its own
    const Box panel = panel_step(shown, me, click, have, mx, my, {step_x, step_y, cross_down}, win);
    Hand hand;
    hand.key = key;
    hand.let_go = answers_by_press ? cross_down : !key || (pad_gives && phase == HELD && !binoculars);
    hand.click = click && !pad_gives;
    hand.back = back || (pad_gives && circle_down);
    hand.have = have;
    hand.x = mx;
    hand.y = my;
    if (pad_gives) { // the picture's middle points, and takes in what the game's binoculars do: 96 dots of its picture
        const double DOTS_IN_THE_MIDDLE = 96;
        double dot_wide = 0;
        hand.have = mouse_view_middle(hand.x, hand.y, dot_wide);
        hand.binoculars = DOTS_IN_THE_MIDDLE * dot_wide;
    }
    if (pad_gives && phase != HELD) {
        hand.step_x = step_x;
        hand.step_y = step_y;
    }
    if (pad_gives && square_down) {
        s_queued = !s_queued;
        hand.requeued = true;
    }
    shown.queued = s_queued;
    shown.by_pad = s_by_pad;
    shown.by_press = s_from_panel;
    if (s_phase == phase) // or else the panel has just opened a teammate's menu, which begins with the next frame
        switch (phase) {
        case HELD: held_step(shown, me, hand, win); break;
        case MENU: menu_step(shown, me, hand, win); break;
        case MATE: mate_step(shown, me, hand, win); break;
        case OVER: if (!key) s_phase = IDLE; break;
        case IDLE: case PANEL: break;
        }
    // the game's own orders do not hear the button meanwhile, nor does the pause open for the press that took an order back
    const bool giving = phase == HELD || phase == MENU || phase == MATE;
    if (giving || phase == OVER) pad.buttons &= (u16)~PAD_L1;
    if (giving && back && start) s_start_taken = true;
    if (!start) s_start_taken = false;
    if (s_start_taken) pad.buttons &= (u16)~PAD_START;
    // the pad's buttons that an order or the panel answers to are theirs until they are let go, so that the one that takes an
    // order back does not break a crate as well; in the pad's menus and on the panel the directions too: the Buddy stays
    const u16 theirs = (pad_gives ? PAD_CIRCLE | PAD_SQUARE : 0) | (on_panel ? PAD_CROSS | PAD_CIRCLE : 0) | (answers_by_press ? PAD_CROSS : 0);
    s_buttons_taken = (u16)((s_buttons_taken | theirs) & pad.buttons);
    pad.buttons &= (u16)~s_buttons_taken;
    if ((pad_gives && phase != HELD) || on_panel) {
        pad.buttons &= (u16)~DPAD;
        pad.lx = pad.ly = 0x80;
    }
    if (s_sent_frames > 0 && s_phase == IDLE && !shown.pods.gold) {
        s_sent_frames--;
        shown.pods.gold = s_sent;
    }
    const Box menu = s_phase == MENU ? Box{s_menu_x, s_menu_y, s_menu.w, s_menu.h} : s_phase == MATE ? Box{s_menu_x, s_menu_y, s_mate_menu.w, s_mate_menu.h} : Box{};
    publish(shown, panel, menu);
}

void order_pointer_send() { order_queue::send(g_pads[0]); }

bool order_pointer_takes_mouse() { return s_phase == HELD || s_phase == MENU || s_phase == MATE; }

bool order_pointer_took_click() { return s_click_taken; }

bool order_pointer_under(int x, int y) {
    std::lock_guard<std::mutex> g(s_mx);
    return s_panel_box.has(x, y) || s_menu_box.has(x, y);
}

bool order_pointer_on_menu() {
    int x = -1, y = -1;
    bool left = false;
    return hud_mouse(x, y, left) && order_pointer_under(x, y);
}

OrderPods order_pointer_pods() {
    std::lock_guard<std::mutex> g(s_mx);
    return s_shown.pods;
}

bool order_pointer_marks(u32 viewer, u32 buddy) {
    if (!viewer || viewer != s_me || unit::team(buddy) != unit::team(viewer)) return false;
    const int place = place_in_team(buddy);
    return place >= 0 && (order_pointer_pods().gold >> place & 1);
}

order_hud::Shown order_hud::shown_now() {
    std::lock_guard<std::mutex> g(s_mx);
    return s_shown;
}
