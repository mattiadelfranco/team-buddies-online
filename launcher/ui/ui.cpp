// ui.cpp - input routing, animation and the widgets of the launcher (their look is the web site's, look.h), on the drawing primitives of a
// backend (ui_d2d.cpp: Direct2D on Windows; ui_soft.cpp: software drawing on Linux).
#include "ui_backend.h"
#include "frame.h"
#include "look.h"
#include "words.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <cstring>
#include <unordered_map>
#include <vector>

namespace ui {
Input in;
float W = 0, H = 0;

static std::unordered_map<int, Rc> s_rects;
static bool s_animating, s_again;
static int s_active;            // widget the mouse went down on
static double s_dt = 1.0 / 60;
static std::unordered_map<int, float> s_anim;

struct Popup {
    bool open = false, drawing = false;
    bool fresh = false;             // opened in this frame: the press that opened it is not a press outside it
    int id = 0;
    Rc anchor;
    std::vector<std::wstring> items;
    std::wstring why;               // under the items: what they depend on
    int selected = -1;
    int cursor = -1;                // the item the keys are on
    float scroll = -1;              // list offset when it is taller than the window (-1: place the choice in view)
    int result_id = 0, result = -1; // choice made, delivered to dropdown(id) on the next frame
} static s_pop;

// ---------------------------------------------------------------- the selection (ui.h)
struct Offer { int id; Rc r, clip; int group; };  // something that can be selected, as this frame drew it
static std::vector<Offer> s_offers, s_before;     // this frame's, and the frame before's: a move goes by those
static std::vector<Move> s_moves;                 // waiting, one a frame
static std::vector<Rc> s_clips;                   // push_clip()'s, each already inside the one before
static std::vector<int> s_adjustable, s_adjustable_before;
static bool s_keys;               // the keys or a controller were used last
static int s_selected, s_selected_page; // 0 none; _page: the last one that was not in a dialog, to come back to
static int s_first;               // select_first()
static int s_chosen;              // MV_CHOOSE on it: this frame it answers clicked()
static int s_main, s_main_before; // the button_hero() that can be pressed, for MV_MAIN
static int s_adjust;              // left or right on something adjusted(): -1, 1
static int s_group, s_groups;     // of what is being drawn: 0 the page, a new one for each dialog
static bool s_off;                // selection_off()
static bool s_has_stray;
static Move s_stray;
static float s_last_mx = -1, s_last_my = -1;
static bool s_pad;                // pad_in_use()
static int s_kb;                  // the text_field() the on-screen keyboard is open for, 0 closed
static void keyboard_close();

static Rc inside(Rc a, Rc b) {
    const float x = std::max(a.x, b.x), y = std::max(a.y, b.y);
    return {x, y, std::max(0.0f, std::min(a.r(), b.r()) - x), std::max(0.0f, std::min(a.b(), b.b()) - y)};
}
static Rc clip_now() { return s_clips.empty() ? Rc{0, 0, W, H} : s_clips.back(); }
void push_clip(Rc r) {
    s_clips.push_back(inside(clip_now(), r));
    detail::clip_push(r);
}
void pop_clip() {
    if (!s_clips.empty()) s_clips.pop_back();
    detail::clip_pop();
}

static const Offer* offer_of(const std::vector<Offer>& list, int id) {
    for (const Offer& o : list)
        if (o.id == id) return &o;
    return nullptr;
}
// What a move from `from` reaches: the nearest whose middle is that way, one in line before one to the side
static int nearest(const std::vector<Offer>& list, const Offer& from, Move m) {
    const bool across = m == MV_LEFT || m == MV_RIGHT;
    const float sign = m == MV_LEFT || m == MV_UP ? -1.0f : 1.0f;
    int best = 0;
    float best_score = 0;
    for (const Offer& o : list) {
        if (o.id == from.id) continue;
        const float along = sign * (across ? (o.r.x + o.r.w / 2) - (from.r.x + from.r.w / 2) : (o.r.y + o.r.h / 2) - (from.r.y + from.r.h / 2));
        if (along <= 1) continue;
        // how far apart their edges are that way, and to the side (0: one is in line with the other)
        const float gap = across ? std::max(o.r.x - from.r.r(), from.r.x - o.r.r()) : std::max(o.r.y - from.r.b(), from.r.y - o.r.b());
        const float side = across ? std::max(o.r.y - from.r.b(), from.r.y - o.r.b()) : std::max(o.r.x - from.r.r(), from.r.x - o.r.r());
        const float middles = across ? std::fabs((o.r.y + o.r.h / 2) - (from.r.y + from.r.h / 2)) : std::fabs((o.r.x + o.r.w / 2) - (from.r.x + from.r.w / 2));
        // a button on a larger one (the cross of a key's slot) is reached from it, and it from the button
        const bool on_it = (inside(o.r, from.r).w == o.r.w && inside(o.r, from.r).h == o.r.h) || (inside(o.r, from.r).w == from.r.w && inside(o.r, from.r).h == from.r.h);
        if (!on_it && gap < -0.5f * std::min(across ? o.r.w : o.r.h, across ? from.r.w : from.r.h)) continue; // over each other: not that way
        const float score = std::max(gap, 0.0f) + 4 * std::max(side, 0.0f) + 0.15f * middles + 0.01f * along;
        if (!best || score < best_score) { best = o.id; best_score = score; }
    }
    return best;
}
// As a page is read: left to right, top to bottom
static bool reads_before(const Offer& a, const Offer& b) {
    return a.r.y + a.r.h <= b.r.y + 1 || (b.r.y + b.r.h > a.r.y + 1 && a.r.x < b.r.x);
}
static int in_reading_order(const std::vector<Offer>& list, int from, int step) {
    std::vector<const Offer*> order;
    for (const Offer& o : list) order.push_back(&o);
    std::stable_sort(order.begin(), order.end(), [](const Offer* a, const Offer* b) { return reads_before(*a, *b); });
    if (order.empty()) return 0;
    for (size_t i = 0; i < order.size(); i++)
        if (order[i]->id == from) return order[(i + order.size() + step) % order.size()]->id;
    return order[0]->id;
}
static void popup_move(Move m);
static bool blocked();
static void typing_frame(bool end);

// Test harness. Of what the last frame offered (the top dialog's, as frame_finish() left it), how many the arrows never
// reach from where the selection starts; one that its list cuts is reached with another of that list, which scrolls to it
int unreachable(std::vector<Rc>* which, int* of) {
    std::vector<Offer> list = s_offers;
    std::vector<int> cut; // by the list they are in: only the part in sight counts, the rest may be under something else
    for (Offer& o : list) {
        const Rc seen = inside(o.r, o.clip);
        if (seen.w != o.r.w || seen.h != o.r.h) cut.push_back(o.id);
        o.r = seen;
    }
    if (which) which->clear();
    if (of) *of = (int)list.size();
    if (list.empty()) return 0;
    const int start = offer_of(list, s_selected) ? s_selected : offer_of(list, s_first) ? s_first : in_reading_order(list, 0, 1);
    std::vector<int> reached{start};
    const auto is_reached = [&](int id) { return std::find(reached.begin(), reached.end(), id) != reached.end(); };
    for (size_t i = 0; i < reached.size(); i++) {
        const Offer& from = *offer_of(list, reached[i]);
        const bool adjusts = std::find(s_adjustable.begin(), s_adjustable.end(), from.id) != s_adjustable.end(); // left and right change it
        for (Move m : {MV_LEFT, MV_RIGHT, MV_UP, MV_DOWN}) {
            if (adjusts && (m == MV_LEFT || m == MV_RIGHT)) continue;
            const int to = nearest(list, from, m);
            if (to && !is_reached(to)) reached.push_back(to);
        }
        if (i + 1 < reached.size()) continue;
        for (const Offer& o : list) { // nothing more by the arrows alone: those a list will scroll to
            if (is_reached(o.id) || std::find(cut.begin(), cut.end(), o.id) == cut.end()) continue;
            for (const Offer& other : list)
                if (is_reached(other.id) && other.clip.x == o.clip.x && other.clip.y == o.clip.y && other.clip.w == o.clip.w && other.clip.h == o.clip.h) {
                    reached.push_back(o.id);
                    break;
                }
        }
    }
    if (which)
        for (const Offer& o : list)
            if (!is_reached(o.id)) which->push_back(o.r);
    return (int)(list.size() - reached.size());
}
// TB_LAUNCHER_REACH=1: each picture of the harness is also checked, and a screen with something out of reach is a line on stderr
static bool s_reach_failed;
bool reach_failed() { return s_reach_failed; }
void detail::snapshot_drawn(const std::wstring& png) {
    const char* on = getenv("TB_LAUNCHER_REACH");
    if (!on || *on != '1') return;
    std::string name;
    for (wchar_t c : png.substr(png.find_last_of(L"/\\") + 1)) name += (char)c;
    if (s_pop.open) { fprintf(stderr, "reach: %s: a menu is open, not checked\n", name.c_str()); return; }
    std::vector<Rc> which;
    int of = 0;
    const int n = unreachable(&which, &of);
    if (!of) fprintf(stderr, "reach: %s: nothing to select\n", name.c_str());
    if (!n) return;
    s_reach_failed = true;
    fprintf(stderr, "unreachable: %s: %d of %d", name.c_str(), n, of);
    for (const Rc& r : which) fprintf(stderr, " [%d,%d %dx%d]", (int)r.x, (int)r.y, (int)r.w, (int)r.h);
    fprintf(stderr, "\n");
}

static int s_heard;                    // what this frame did that is worth a sound (Heard), the strongest

// One waiting move, by what the frame before drew
static void take_move() {
    s_chosen = s_adjust = 0;
    s_has_stray = false;
    if (s_moves.empty()) return;
    const Move m = s_moves.front();
    s_moves.erase(s_moves.begin());
    if (!s_moves.empty()) s_again = true;
    if (m == MV_BACK && s_kb) { keyboard_close(); return; } // its text stays
    if (m == MV_BACK) { in.escape = true; return; }
    if (m == MV_ERASE || m == MV_SPACE) { if (s_kb) type_char(m == MV_ERASE ? L'\b' : L' '); return; }
    if (s_pop.open) { popup_move(m); return; }
    if (m == MV_MAIN) { s_chosen = s_main_before; return; }
    if (m == MV_SCROLL_UP || m == MV_SCROLL_DOWN) { s_has_stray = true; s_stray = m; return; }
    const Offer* from = offer_of(s_before, s_selected);
    if (!from) { // the first key only shows where the selection is
        s_selected = offer_of(s_before, s_first) ? s_first : in_reading_order(s_before, 0, 1);
        if (m == MV_PAGE_UP || m == MV_PAGE_DOWN) { s_has_stray = true; s_stray = m; }
        return;
    }
    if (m == MV_CHOOSE) { s_chosen = s_selected; return; }
    if (m == MV_NEXT || m == MV_PREV) { s_selected = in_reading_order(s_before, s_selected, m == MV_NEXT ? 1 : -1); return; }
    if ((m == MV_LEFT || m == MV_RIGHT) && std::find(s_adjustable_before.begin(), s_adjustable_before.end(), s_selected) != s_adjustable_before.end()) {
        s_adjust = m == MV_LEFT ? -1 : 1;
        return;
    }
    const int to = m == MV_PAGE_UP || m == MV_PAGE_DOWN ? 0 : nearest(s_before, *from, m);
    if (to) s_selected = to;
    else { s_has_stray = true; s_stray = m; }
}

void move(Move m) {
    s_keys = true;
    if (s_moves.size() < 8) s_moves.push_back(m);
}
bool selection_shows() { return s_keys; }
Heard heard() { const int h = s_heard; s_heard = 0; return (Heard)h; }
void mouse_in_use() { s_keys = s_pad = false; }
bool selected(int id) { return s_keys && s_selected == id; }
void select(int id) { s_selected = id; }
void select_first(int id) { s_first = id; }
void selection_off(bool off) { s_off = off; }
int adjusted(int id) {
    s_adjustable.push_back(id);
    return s_selected == id ? s_adjust : 0;
}
bool stray(Move& m) {
    if (!s_has_stray) return false;
    m = s_stray;
    return true;
}

// The dialog drawn last that has something to select: only in it can the selection be (0: the page)
static int top_group() {
    int top = 0;
    for (const Offer& o : s_offers) top = std::max(top, o.group);
    return top;
}

void selection_ring() {
    if (!s_keys || s_pop.open) return;
    const Offer* o = offer_of(s_offers, s_selected);
    if (!o || o->group != top_group()) return;
    const float rad = std::min(14.0f, o->r.h * 0.3f);
    push_clip({o->clip.x - 8, o->clip.y - 8, o->clip.w + 16, o->clip.h + 16});
    stroke(o->r.inset(-7, -7), kInk, rad + 7, 2);
    stroke(o->r.inset(-5, -5), 0xFFFFFFFF, rad + 5, 4);
    stroke(o->r.inset(-1.5f, -1.5f), 0xFF1E4FD8, rad + 1.5f, 3);
    pop_clip();
}

// ---------------------------------------------------------------- a finger (in.touch)
// It is wider than a mouse's point and never quite still: what it lands beside is taken as touched, and until it has gone
// some way it is where it landed. Once it has, up or down, it moves the list it is on; let go in motion, the list runs on
static const float kFingerBeside = 14, kFingerStill = 10; // DIPs
struct Finger {
    float from_x = 0, from_y = 0; // where it landed
    float at_x = 0, at_y = 0;     // what it touched: the same, or the nearest thing beside
    float last_y = 0;             // the frame before's
    bool moves = false, scrolls = false;
    float speed = 0;              // of a list it moves, DIPs a second
};
static Finger s_finger;
static struct { float x = 0, y = 0, speed = 0; } s_running; // the list that runs on, by its place

static float beside(Rc r, float x, float y) { return std::hypot(std::max({r.x - x, x - r.r(), 0.0f}), std::max({r.y - y, y - r.b(), 0.0f})); }
static void finger_start() {
    if (!in.touch) return;
    if (in.cancelled) {
        in.pressed = in.released = false;
        s_active = 0;
        s_finger.scrolls = false;
        return;
    }
    if (in.pressed) {
        s_finger = {in.mx, in.my, in.mx, in.my, in.my};
        s_running.speed = 0;
        const Offer* best = nullptr;
        float least = kFingerBeside;
        if (!s_pop.open && !s_kb)
            for (const Offer& o : s_before) {
                const float away = beside(inside(o.r, o.clip), in.mx, in.my);
                if (away < least || (best && away == least)) { best = &o; least = away; } // of two in one place, the one drawn over
            }
        if (best && least > 0) {
            const Rc r = inside(best->r, best->clip);
            s_finger.at_x = std::clamp(in.mx, r.x + 1, std::max(r.x + 1, r.r() - 2));
            s_finger.at_y = std::clamp(in.my, r.y + 1, std::max(r.y + 1, r.b() - 2));
        }
    }
    const float dx = in.mx - s_finger.from_x, dy = in.my - s_finger.from_y;
    if (!s_finger.moves && std::hypot(dx, dy) > kFingerStill) {
        s_finger.moves = true;
        s_finger.scrolls = std::fabs(dy) > std::fabs(dx);
    }
    if (!s_finger.moves) { in.mx = s_finger.at_x; in.my = s_finger.at_y; }
}
static void finger_end() {
    if (!in.touch) return;
    s_finger.last_y = in.my;
    if (!in.down) in.mx = in.my = -1; // nothing stays lit under a finger that is gone
}
static void finger_scroll(Rc view, float most, float& scroll) {
    if (most <= 0) return;
    if (s_running.speed != 0 && s_running.x == view.x && s_running.y == view.y) {
        scroll -= s_running.speed * (float)s_dt;
        s_running.speed *= (float)std::exp(-3.5 * s_dt);
        if (std::fabs(s_running.speed) < 20 || scroll < 0 || scroll > most) s_running.speed = 0;
        request_frame();
    }
    if (!in.touch || !s_finger.scrolls || (!in.down && !in.released) || !view.in(s_finger.from_x, s_finger.from_y)) return;
    s_active = 0; // not a press of what is under it
    const float by = in.my - s_finger.last_y;
    scroll -= by;
    if (in.released) s_running = {view.x, view.y, std::fabs(s_finger.speed) > 60 ? s_finger.speed : 0};
    else s_finger.speed += ((float)(by / std::max(s_dt, 0.001)) - s_finger.speed) * 0.4f;
    request_frame();
}

float scroll_area(Rc view, float content, float& scroll, float wheel_step) {
    const float most = std::max(0.0f, content - view.h);
    if (!blocked()) finger_scroll(view, most, scroll);
    if (hovered(view)) scroll -= in.wheel * wheel_step;
    Move m;
    if (stray(m) && most > 0 && !blocked()) {
        // up and down with nothing further to select that way move the view the selection is in; the others any view
        const Offer* o = offer_of(s_before, s_selected);
        const bool here = (m != MV_UP && m != MV_DOWN) || !o || (o->r.x < view.r() && o->r.r() > view.x && o->r.y < view.b() + 1 && o->r.b() > view.y - 1);
        const float page = std::max(wheel_step, view.h - wheel_step);
        const float by = m == MV_UP || m == MV_SCROLL_UP ? -wheel_step : m == MV_DOWN || m == MV_SCROLL_DOWN ? wheel_step : m == MV_PAGE_UP ? -page : m == MV_PAGE_DOWN ? page : 0;
        if (here && by != 0 && (by < 0 ? scroll > 0 : scroll < most)) { scroll += by; s_has_stray = false; request_frame(); }
    }
    // the selection, if it is in this view and not all in sight (its offer is as wide as its clip lets it be seen)
    if (s_keys)
        if (const Offer* o = offer_of(s_before, s_selected); o && o->clip.x == view.x && o->clip.y == view.y && o->clip.w == view.w && o->clip.h == view.h) {
            const float margin = std::min(24.0f, view.h / 6);
            if (o->r.y < view.y + margin) { scroll -= view.y + margin - o->r.y; request_frame(); }
            else if (o->r.b() > view.b() - margin) { scroll += o->r.b() - (view.b() - margin); request_frame(); }
        }
    scroll = std::clamp(scroll, 0.0f, most);
    return most;
}

void detail::frame_start(double dt, bool snap) {
    s_dt = dt;
    s_animating = s_again = false;
    // the mouse moved, pressed or turned its wheel: it is the one in use
    if ((in.mx >= 0 && (in.mx != s_last_mx || in.my != s_last_my)) || in.pressed || in.wheel != 0) s_keys = s_pad = false;
    s_last_mx = in.mx;
    s_last_my = in.my;
    finger_start();
    const int was = s_selected, cursor_was = s_pop.cursor;
    take_move();
    if (in.escape) s_heard = std::max(s_heard, (int)HEARD_BACK);
    else if (s_selected != was || s_pop.cursor != cursor_was || s_adjust) s_heard = std::max(s_heard, (int)HEARD_MOVE);
    if (s_kb && in.escape) { keyboard_close(); in.escape = false; } // Esc closes the keyboard alone
    typing_frame(false);
    if (!snap && s_pop.open && in.escape) s_pop.open = in.escape = false; // the menu alone, not the dialog it is in
    s_offers.clear();
    s_adjustable.clear();
    s_clips.clear();
    s_group = s_groups = 0;
    s_off = false;
    s_first = s_main = 0;
}

bool detail::frame_finish() {
    // only the dialog drawn last can be selected in; the selection that is on nothing drawn goes back to where it was on
    // the page, or to where the page or the dialog has it start
    const int top = top_group();
    s_offers.erase(std::remove_if(s_offers.begin(), s_offers.end(), [top](const Offer& o) { return o.group != top; }), s_offers.end());
    if (!s_pop.open) {
        if (!offer_of(s_offers, s_selected))
            s_selected = !top && offer_of(s_offers, s_selected_page) ? s_selected_page : offer_of(s_offers, s_first) ? s_first : 0;
        if (!top && s_selected) s_selected_page = s_selected;
        s_before = s_offers;
        s_main_before = offer_of(s_offers, s_main) ? s_main : 0;
        s_adjustable_before = s_adjustable;
    }
    typing_frame(true);
    finger_end();
    if (in.released) s_active = 0;
    in.pressed = in.released = in.cancelled = in.enter = in.escape = false;
    in.wheel = 0;
    return s_animating || s_again;
}

// ui.h's glyphs (Segoe Fluent Icons) and the arrows the fonts lack, as Material Symbols
unsigned detail::icon_glyph(unsigned c) {
    static const struct { unsigned from, to; } map[] = {
        {0xE768, 0xE037}, {0xE713, 0xE8B8}, {0xE8A5, 0xEF42}, {0xE958, 0xE019}, {0xE7FC, 0xEA28}, {0xE74E, 0xE161},
        {0xE70D, 0xE5CF}, {0xE70E, 0xE5CE}, {0xE73E, 0xE668}, {0xE921, 0xE15B}, {0xE8BB, 0xE5CD}, {0xE72C, 0xF053},
        {0xE8B7, 0xE2C8}, {0xE7BA, 0xF083}, {0xE765, 0xE312}, {0xE946, 0xE88E}, {0xE896, 0xF090}, {0xE895, 0xE627}, {0xE70F, 0xF097},
        {0xE735, 0xE65F},
        {0xE7C1, 0xF889}, {0xE9E9, 0xE429}, {0xE716, 0xF233}, {0xE8BD, 0xE8AF}, {0xE707, 0xE55B}, {0xE916, 0xE425},
        {0xE7B8, 0xF720}, {0xE99A, 0xF06C}, {0xE81D, 0xF04E}, {0xE890, 0xE8F4}, {0xEA18, 0xE90E}, {0xE8C8, 0xE14D},
        {0xF3B1, 0xE9BA}, {0xE945, 0xEA0B}, {0xE8D7, 0xE73C}, {0xE774, 0xE80B}, {0xE72E, 0xE899}, {0xE724, 0xE163},
        {0xE8FA, 0xE7F0}, {0xE922, 0xE3C6}, {0xE923, 0xE3E0}, {0xE77B, 0xF0D3}, {0xE734, 0xF09A}, {0xE823, 0xE88B},
        {0xE74D, 0xE92E}, {0xE898, 0xF09B}, {0xE8B9, 0xE3F4}, {0xE8E5, 0xE89C}, {0xE721, 0xEF7A}, {0xE943, 0xE86F}, {0xE8A7, 0xE89E}, {0xE767, 0xE050}, {0xE74F, 0xE04F}, {0xE7F4, 0xE30C}, {0xE8EA, 0xE7BA},
        {0x2190, 0xE5C4}, {0x2191, 0xE5D8}, {0x2192, 0xE5C8}, {0x2193, 0xE5DB}};
    for (const auto& m : map)
        if (m.from == c) return m.to;
    return 0;
}
// Material Symbols draw a 20-unit icon in a 24-unit em; minimize and close are larger still
float detail::icon_scale(unsigned c) { return c == 0xE921 || c == 0xE8BB ? 2.0f : 1.25f; }

Rc last_rect(int id) { auto it = s_rects.find(id); return it == s_rects.end() ? Rc{} : it->second; }

void request_frame() { s_again = true; }

// ---------------------------------------------------------------- interaction
static bool s_modal, s_modal_drawing; // a dialog is up; its own widgets are being drawn

void set_modal(bool open) { s_modal = open; }
void modal_drawing(bool on) {
    s_modal_drawing = on;
    s_group = on ? ++s_groups : 0;
}

static bool s_kb_drawing;
static bool blocked() {
    if (s_pop.open) return !s_pop.drawing; // the open menu is over everything, a dialog's own too
    if (s_kb) return !s_kb_drawing;        // and so is the on-screen keyboard
    return s_modal && !s_modal_drawing;
}

// not while the selection shows: the pointer is where it was left, and lights nothing
bool hovered(Rc r) { return !blocked() && !s_keys && inside(r, clip_now()).in(in.mx, in.my); }

bool clicked(int id, Rc r) {
    s_rects[id] = r;
    if (blocked()) return false;
    const Rc seen = inside(r, clip_now()); // of a list that scrolls, the part in its view
    if (!s_off && !s_pop.drawing && seen.w >= std::min(r.w, 8.0f) && seen.h >= std::min(r.h, 8.0f)) s_offers.push_back({id, r, clip_now(), s_group});
    if (s_chosen == id) { s_chosen = 0; s_heard = HEARD_CHOSEN; request_frame(); return true; }
    if (in.pressed && seen.in(in.mx, in.my)) s_active = id;
    const bool done = in.released && s_active == id && seen.in(in.mx, in.my);
    if (done) s_heard = HEARD_CHOSEN;
    return done;
}

bool held(int id) { return s_active == id && in.down; }

float anim(int id, float target, float rate) {
    auto it = s_anim.find(id);
    if (it == s_anim.end()) { s_anim[id] = target; return target; }
    float& v = it->second;
    v += (target - v) * (float)(1.0 - std::exp(-rate * s_dt));
    if (std::fabs(target - v) < 0.002f) v = target;
    else s_animating = true;
    return v;
}

void state_layer(Rc r, int id, u32 on_color, float radius) {
    float a = held(id) ? 0.10f : hovered(r) ? 0.08f : 0.0f;
    if (a > 0) fill(r, col::alpha(on_color, a), radius);
}

static u32 lerp_color(u32 a, u32 b, float t) {
    auto ch = [&](int s) { return (u32)std::lround(((a >> s) & 255) + (((int)((b >> s) & 255) - (int)((a >> s) & 255)) * t)) << s; };
    return ch(24) | ch(16) | ch(8) | ch(0);
}

// ---------------------------------------------------------------- buttons
// A plate that goes down when pressed; without a face (bg 0), words in the links' colour.
static bool button(int id, Rc r, const std::wstring& label, wchar_t glyph, bool enabled, u32 bg, u32 side, u32 fg, bool big = false) {
    const float rad = std::min(12.0f, r.h * 0.3f), depth = big ? 5.0f : 4.0f;
    Rc face = {r.x, r.y, r.w, bg ? r.h - depth : r.h};
    const u32 off = col::on_surface;
    if (!enabled) {
        if (bg) {
            fill(face, col::alpha(off, 0.08f), rad);
            stroke(face, col::alpha(off, 0.30f), rad, 2);
        }
        fg = col::alpha(off, 0.55f);
    } else if (bg) {
        const bool down = held(id) && hovered(r);
        look::plate(r, hovered(r) ? lerp_color(bg, 0xFFFFFFFF, bg == 0xFFFFFFFF ? 0.0f : 0.25f) : bg, side, rad, down ? 0.75f : 0.0f, depth);
        if (bg == 0xFFFFFFFF && hovered(r)) fill(Rc{face.x, face.y + (down ? depth * 0.75f : 0), face.w, face.h}.inset(2, 2), 0x30FFAB14, rad - 2);
        if (down) face.y += depth * 0.75f;
    } else state_layer(r, id, fg, rad);
    const Font tf = big ? F_HEAD : bg ? F_BUTTON : F_LABEL;
    const float gs = big ? 22.0f : 18.0f; // the glyph's box
    float tw = text_width(label, tf), gw = glyph ? gs + (label.empty() ? 0 : 8) : 0;
    float x = face.x + (face.w - tw - gw) / 2;
    if (glyph) icon(glyph, {x, face.y, gs, face.h}, fg, big ? F_ICON_LARGE : F_ICON);
    text(label, {x + gw, face.y, tw + 2, face.h}, tf, fg);
    if (big && enabled) s_main = id;
    return enabled && clicked(id, r);
}

bool button_filled(int id, Rc r, const std::wstring& l, wchar_t g, bool e) { return button(id, r, l, g, e, col::primary, col::primary_side, col::on_primary); }
bool button_hero(int id, Rc r, const std::wstring& l, wchar_t g, bool e) { return button(id, r, l, g, e, col::primary, col::primary_side, col::on_primary, true); }
bool button_tonal(int id, Rc r, const std::wstring& l, wchar_t g, bool e) { return button(id, r, l, g, e, 0xFFFFFFFF, 0xFFCBB27A, 0xFF1C1406); }
bool button_tertiary(int id, Rc r, const std::wstring& l, wchar_t g, bool e) { return button(id, r, l, g, e, col::primary, col::primary_side, col::on_primary); }
bool button_outlined(int id, Rc r, const std::wstring& l, wchar_t g, bool e) { return button(id, r, l, g, e, 0xFFFFFFFF, 0xFFCBB27A, 0xFF1C1406); }
bool button_text(int id, Rc r, const std::wstring& l, wchar_t g, bool e) { return button(id, r, l, g, e, 0, 0, col::link); }

bool icon_button(int id, Rc r, wchar_t glyph, u32 hover_bg) {
    bool h = hovered(r);
    if (hover_bg && h) fill(r, hover_bg, 0);
    else state_layer(r, id, col::on_surface, hover_bg ? 0 : std::min(r.w, r.h) / 2);
    icon(glyph, r, hover_bg && h ? 0xFFFFFFFF : col::on_surface_variant, F_ICON);
    return clicked(id, r);
}

// ---------------------------------------------------------------- switch
bool toggle(int id, Rc r, bool& v, bool enabled) {
    Rc t = {r.r() - 54, r.y + (r.h - 30) / 2, 54, 30};
    const float k = anim(id, v ? 1.0f : 0.0f), alpha = enabled ? 1.0f : 0.38f;
    fill(t, col::alpha(kInk, alpha), 15);
    fill(t.inset(2, 2), enabled ? lerp_color(col::surface_high, col::on, k) : col::surface_low, 13);
    const float cx = t.x + 15 + 24 * k, cy = t.y + 15;
    circle(cx, cy, 13, col::alpha(kInk, alpha));
    circle(cx, cy, 11, enabled && hovered(t) ? 0xFFFFE29B : 0xFFFFFFFF);
    if (k > 0.5f) icon(ic::check, {cx - 8, cy - 8, 16, 16}, col::alpha(kInk, alpha * (k - 0.5f) * 2), F_ICON);
    if (enabled && clicked(id, t.inset(-4, -4))) { v = !v; return true; }
    return false;
}

// ---------------------------------------------------------------- segmented buttons
static float seg_w(const std::wstring& s) { return text_width(s, F_LABEL) + 18 + 8 + 28; }

float segmented_width(const std::vector<std::wstring>& items) {
    float w = 0;
    for (auto& s : items) w += seg_w(s);
    return w;
}

bool segmented(int id, Rc r, const std::vector<std::wstring>& items, int& v, bool enabled) {
    float w = segmented_width(items);
    const Rc box = {r.r() - w, r.y + (r.h - 38) / 2, w, 38}, inner = box.inset(2, 2);
    const u32 ink = enabled ? 0xFF1C1406 : 0xFF7A6C4E;
    bool changed = false;
    float x = box.x;
    fill(box, enabled ? kInk : 0xFF7A6C4E, 11);
    fill(inner, enabled ? 0xFFFFFFFF : col::surface_low, 9);
    for (int i = 0; i < (int)items.size(); i++) {
        float sw = seg_w(items[i]);
        Rc s = {x, box.y, sw, box.h};
        bool sel = i == v;
        // only the outer corners are round: the whole box, clipped to this segment
        const u32 back = sel ? (enabled ? col::on : col::surface_high) : enabled && hovered(s) ? 0xFFFFE9B5 : 0;
        push_clip(s);
        if (back) fill(inner, back, 9);
        pop_clip();
        float tw = text_width(items[i], F_LABEL);
        float cx = s.x + (sw - tw - (sel ? 26 : 0)) / 2;
        if (sel) { icon(ic::check, {cx, s.y, 18, s.h}, ink); cx += 26; }
        text(items[i], {cx, s.y, tw + 2, s.h}, F_LABEL, ink);
        if (i > 0) fill({x - 1, box.y, 2, box.h}, enabled ? kInk : 0xFF7A6C4E);
        if (enabled && clicked(id * 32 + i, s) && v != i) { v = i; changed = true; }
        x += sw;
    }
    return changed;
}

// ---------------------------------------------------------------- dropdown
bool popup_open() { return s_pop.open; }
bool dialog_open() { return s_modal; }
void close_popup() { s_pop.open = false; }

// the choice made in id's menu since the last frame
static bool menu_result(int id, const std::vector<std::wstring>& items, int& v) {
    if (s_pop.result_id != id) return false;
    s_pop.result_id = 0;
    if (s_pop.result < 0 || s_pop.result >= (int)items.size() || s_pop.result == v) return false;
    v = s_pop.result;
    return true;
}
static void open_menu(int id, Rc r, const std::vector<std::wstring>& items, int v, const std::wstring& why = L"") {
    s_pop.open = s_pop.fresh = true;
    s_pop.id = id;
    s_pop.anchor = r;
    s_pop.items = items;
    s_pop.why = why;
    s_pop.selected = v;
    s_pop.cursor = std::clamp(v, 0, std::max(0, (int)items.size() - 1));
    s_pop.scroll = -1;
    request_frame();
}

bool dropdown(int id, Rc r, const std::vector<std::wstring>& items, int& v, bool enabled) {
    const bool changed = menu_result(id, items, v);
    const float alpha = enabled ? 1.0f : 0.5f;
    const u32 ink = 0xFF1C1406;
    bool open = s_pop.open && s_pop.id == id;
    if (enabled) look::field(r, open);
    else { fill(r, col::alpha(col::on_surface, 0.08f), 10); stroke(r, col::alpha(col::on_surface, 0.30f), 10, 2); }
    if (enabled && !open && hovered(r)) fill(r.inset(2, 2), 0xFFFFF2D2, 8);
    std::wstring cur = v >= 0 && v < (int)items.size() ? items[v] : L"";
    text(cur, {r.x + 14, r.y, r.w - 48, r.h}, F_BODY, col::alpha(ink, alpha));
    float k = anim(id, open ? 1.0f : 0.0f, 22);
    // chevron flips while the menu is open
    Rc cv = {r.r() - 36, r.y, 24, r.h};
    if (k > 0.5f) icon(ic::chevron_up, cv, col::alpha(ink, alpha));
    else icon(ic::chevron, cv, col::alpha(ink, alpha));
    if (enabled && clicked(id, r)) open_menu(id, r, items, v);
    return changed;
}

// ---------------------------------------------------------------- a setting's tile
static void choice_face(Rc r, wchar_t glyph, const std::wstring& name, const std::wstring& value, bool enabled, bool open, bool plain) {
    const float a = enabled || plain ? 1.0f : 0.5f;
    if (plain) fill(r, col::surface_low, 10);
    else if (enabled) look::field(r, open);
    else { fill(r, col::alpha(col::on_surface, 0.06f), 10); stroke(r, col::alpha(col::on_surface, 0.25f), 10, 2); }
    if (enabled && !plain && !open && hovered(r)) fill(r.inset(2, 2), 0xFFFFF2D2, 8);
    icon(glyph, {r.x + 10, r.y, 24, r.h}, col::alpha(col::on_surface_variant, a), F_ICON_LARGE);
    const float x = r.x + 42, w = r.w - 42 - (plain ? 8 : 28), y = r.y + (r.h - 38) / 2;
    text(name, {x, y, w, 17}, F_LABEL_SMALL, col::alpha(col::on_surface_variant, a));
    text(value, {x, y + 17, w, 21}, F_LABEL, col::alpha(0xFF1C1406, a));
    if (!plain) icon(open ? ic::chevron_up : ic::chevron, {r.r() - 28, r.y, 20, r.h}, col::alpha(0xFF1C1406, a));
}
bool choice(int id, Rc r, wchar_t glyph, const std::wstring& name, const std::vector<std::wstring>& items, int& v, bool enabled, const std::wstring& shown, const std::wstring& why) {
    const bool changed = menu_result(id, items, v);
    choice_face(r, glyph, name, !shown.empty() ? shown : v >= 0 && v < (int)items.size() ? items[v] : L"", enabled, s_pop.open && s_pop.id == id, false);
    if (enabled && clicked(id, r)) open_menu(id, r, items, v, why);
    return changed;
}
bool choice_button(int id, Rc r, wchar_t glyph, const std::wstring& name, const std::wstring& value, bool enabled) {
    choice_face(r, glyph, name, value, enabled, false, false);
    return enabled && clicked(id, r);
}
void choice_fixed(Rc r, wchar_t glyph, const std::wstring& name, const std::wstring& value) { choice_face(r, glyph, name, value, true, false, true); }

// the open menu takes the moves: up and down go through its items, MV_CHOOSE picks
static void popup_move(Move m) {
    const int count = (int)s_pop.items.size();
    if (!count) return;
    if (m == MV_UP || m == MV_PREV) s_pop.cursor = std::max(0, s_pop.cursor - 1);
    else if (m == MV_DOWN || m == MV_NEXT) s_pop.cursor = std::min(count - 1, s_pop.cursor + 1);
    else if (m == MV_PAGE_UP) s_pop.cursor = std::max(0, s_pop.cursor - 6);
    else if (m == MV_PAGE_DOWN) s_pop.cursor = std::min(count - 1, s_pop.cursor + 6);
    else if (m == MV_CHOOSE) {
        s_pop.result_id = s_pop.id;
        s_pop.result = s_pop.cursor;
        s_pop.open = false;
    }
}

void popups() {
    if (!s_pop.open) return;
    s_pop.drawing = true;
    look::use_board();
    // a tap is press and release in one frame: the one that opened the menu neither picks the item that appears
    // under the pointer nor closes the menu again
    const bool fresh = s_pop.fresh;
    s_pop.fresh = false;
    const float ih = 40;
    float mw = s_pop.anchor.w;
    for (auto& s : s_pop.items) mw = std::max(mw, text_width(s, F_BODY) + 64);
    const float why_h = s_pop.why.empty() ? 0 : text_height(s_pop.why, F_BODY_SMALL, mw - 28) + 18;
    // a list taller than the window scrolls (wheel), opened with the current choice in view
    const float full = ih * s_pop.items.size() + 16 + why_h, mh = std::min(full, H - 16), maxs = full - mh;
    Rc m = {s_pop.anchor.r() - mw, s_pop.anchor.b() + 4, mw, mh};
    if (m.b() > H - 8) m.y = s_pop.anchor.y - 4 - mh; // no room below: open upwards
    m.y = std::max(8.0f, m.y);
    if (s_pop.scroll < 0) s_pop.scroll = std::clamp(8 + ih * s_pop.selected + ih / 2 - mh / 2, 0.0f, maxs);
    finger_scroll(m, maxs, s_pop.scroll);
    if (maxs > 0 && m.in(in.mx, in.my)) s_pop.scroll = std::clamp(s_pop.scroll - in.wheel * ih * 2, 0.0f, maxs);
    if (s_keys && maxs > 0) // the keys' item stays in sight
        s_pop.scroll = std::clamp(s_pop.scroll, 8 + ih * (s_pop.cursor + 1) - mh + 8, std::max(8 + ih * (s_pop.cursor + 1) - mh + 8, std::min(maxs, 8 + ih * s_pop.cursor - 8)));
    if (!s_anim.count(0x7FFF0000 + s_pop.id)) s_anim[0x7FFF0000 + s_pop.id] = 0.0f;
    float k = anim(0x7FFF0000 + s_pop.id, 1.0f, 24); // grows in from the field
    Rc grow = {m.x, m.y, m.w, m.h * (0.85f + 0.15f * k)};
    look::board({grow.x - 2, grow.y - 2, grow.w + 4, grow.h + 9}, 14);
    push_clip(grow);
    for (int i = 0; i < (int)s_pop.items.size(); i++) {
        Rc it = {m.x, m.y + 8 + ih * i - s_pop.scroll, m.w, ih};
        if (it.b() <= m.y || it.y >= m.b()) continue;
        bool sel = i == s_pop.selected;
        if (sel) fill(it, col::on, 0);
        state_layer(it, 0x7FFE0000 + i, col::on_surface, 0);
        if (sel) icon(ic::check, {it.x + 12, it.y, 20, ih}, col::on_secondary_container);
        text(s_pop.items[i], {it.x + 44, it.y, it.w - 56, ih}, F_BODY, sel ? col::on_secondary_container : col::on_surface);
        if (s_keys && i == s_pop.cursor) { stroke(it.inset(3, 3), 0xFFFFFFFF, 8, 4); stroke(it.inset(4, 4), 0xFF1E4FD8, 7, 3); }
        const float hy = std::max(it.y, m.y);
        if (!fresh && clicked(0x7FFE0000 + i, {it.x, hy, it.w, std::min(it.b(), m.b()) - hy})) { // only its visible part
            s_pop.result_id = s_pop.id;
            s_pop.result = i;
            s_pop.open = false;
            request_frame();
        }
    }
    if (why_h > 0) {
        const float y = m.y + 8 + ih * (float)s_pop.items.size() - s_pop.scroll;
        fill({m.x + 12, y + 3, m.w - 24, 1}, col::outline_variant);
        text(s_pop.why, {m.x + 14, y + 11, m.w - 28, why_h - 14}, F_BODY_SMALL, col::on_surface_variant, A_LEFT, true);
    }
    pop_clip();
    if (maxs > 0) { // scroll position
        float th = std::max(32.0f, mh * mh / full), ty = m.y + (mh - th) * (s_pop.scroll / maxs);
        fill({m.r() - 6, ty + 4, 4, th - 8}, col::alpha(col::on_surface_variant, 0.38f), 2);
    }
    s_pop.drawing = false;
    // a press outside the menu closes it without reaching what is underneath
    if (s_pop.open && in.pressed && !fresh && !m.in(in.mx, in.my)) { s_pop.open = false; s_anim.erase(0x7FFF0000 + s_pop.id); request_frame(); }
    if (!s_pop.open) s_anim.erase(0x7FFF0000 + s_pop.id);
}

// ---------------------------------------------------------------- slider
bool slider(int id, Rc r, int& v, int lo, int hi, bool enabled) {
    float alpha = enabled ? 1.0f : 0.38f;
    float cy = r.y + r.h / 2;
    Rc hit = {r.x - 10, cy - 20, r.w + 20, 40};
    const bool tapped = enabled && clicked(id, hit); // claims the drag on press; a quick tap is over within one frame
    bool changed = false;
    if (enabled && (held(id) || tapped)) {
        float t = std::clamp((in.mx - r.x) / r.w, 0.0f, 1.0f);
        int nv = lo + (int)std::lround(t * (hi - lo));
        if (nv != v) { v = nv; changed = true; }
    }
    if (const int by = enabled ? adjusted(id) : 0) { // left and right, a twentieth at a time
        const int nv = std::clamp(v + by * std::max(1, (hi - lo) / 20), lo, hi);
        if (nv != v) { v = nv; changed = true; }
    }
    float t = (float)(v - lo) / (hi - lo);
    float x = r.x + r.w * t;
    fill({r.x - 6, cy - 6, r.w + 12, 12}, col::alpha(kInk, alpha), 6);
    fill({r.x - 4, cy - 4, r.w + 8, 8}, 0xFFFFFFFF, 4);
    fill({r.x - 4, cy - 4, x - r.x + 4, 8}, col::on, 4);
    circle(x, cy, 12, col::alpha(kInk, alpha));
    circle(x, cy, 10, enabled && (hovered(hit) || held(id)) ? 0xFFFFC75C : col::primary);
    return changed;
}

// ---------------------------------------------------------------- typing (ui.h)
static int s_typing;                  // the text_field() typed in, 0 none
static bool s_typing_seen;            // it was drawn this frame
static bool s_typing_always;          // it is one that needs no choosing
static std::vector<wchar_t> s_typed;  // waiting for it: letters, '\b' erases, '\r' is Enter
static std::wstring s_phrase;         // waiting to be all of its text
static bool s_has_phrase;
static bool s_kb_left;                // the keyboard was closed: a field that had to be chosen is typed in no more
static int s_kb_page;                 // 0 small letters, 1 capitals, 2 signs
static Field s_kb_how;                // the field's, as it was drawn last
static std::wstring s_kb_text;
enum { ID_KB = 0x7FFD0000, ID_KB_SHIFT = ID_KB + 0x100, ID_KB_SIGNS, ID_KB_SPACE, ID_KB_ERASE, ID_KB_DONE, ID_KB_PHRASE = ID_KB + 0x200 };

static wchar_t capital(wchar_t c) { return c >= L'a' && c <= L'z' ? (wchar_t)(c - 32) : c; }
static bool takes(const Field& how, wchar_t c) {
    if (how.alphabet) return c > 0 && c < 128 && strchr(how.alphabet, (char)c);
    return (c >= L' ' && c <= L'~') || (how.latin && c > 0xA0 && c <= 0xFF && c != 0xAD);
}
static std::wstring wide(const std::string& value) { // UTF-8 of two bytes at most
    std::wstring w;
    for (size_t i = 0; i < value.size(); i++) {
        const unsigned char b = (unsigned char)value[i];
        if (b < 0x80) w += (wchar_t)b;
        else if ((b & 0xE0) == 0xC0 && i + 1 < value.size()) w += (wchar_t)((b & 0x1F) << 6 | ((unsigned char)value[++i] & 0x3F));
        else if ((b & 0xC0) != 0x80) w += L'?';
    }
    return w;
}
// The letter at the end of the text; false: not one the field takes, no room, or a space before anything else
static bool field_add(std::string& value, const Field& how, wchar_t c) {
    if (c == 0x2019) c = L'\''; // the apostrophe that phones and Macs write
    if (how.upper) c = capital(c);
    if (!takes(how, c) || (int)wide(value).size() >= how.most || (c == L' ' && value.empty())) return false;
    if (c < 0x80) value += (char)c;
    else {
        value += (char)(0xC0 | c >> 6);
        value += (char)(0x80 | (c & 0x3F));
    }
    return true;
}
static void field_drop(std::string& value) {
    while (!value.empty() && ((unsigned char)value.back() & 0xC0) == 0x80) value.pop_back();
    if (!value.empty()) value.pop_back();
}

bool typing() { return s_typing != 0; }
Rc typing_at() { return s_typing ? last_rect(s_typing) : Rc{}; }
void type_in(int id) {
    s_typing = id;
    s_kb = 0;
    s_kb_left = s_has_phrase = false;
    s_typed.clear();
    if (id) s_selected = id;
}
void type_char(wchar_t c) {
    if (c != L'\b' && (c < L' ' || c == 0x7F)) return; // Windows gives Enter, Tab and Esc as characters too
    if (s_typing && s_typed.size() < 64) s_typed.push_back(c);
    request_frame();
}
void pad_in_use(bool on) { s_pad = on; }
bool keyboard_open() { return s_kb != 0; }
bool keyboard_has(wchar_t c) { return s_kb && takes(s_kb_how, c); }
static void keyboard_close() {
    s_kb = 0;
    s_kb_left = true;
    request_frame();
}
static void keyboard_done() { // as Enter on the field
    s_typed.push_back(L'\r');
    keyboard_close();
}
bool type_enter() {
    if (!s_typing) return false;
    if (s_kb) { keyboard_done(); return true; }
    if (s_typing_always && s_keys && s_selected != s_typing) return false; // Enter is a press of what is selected
    s_typed.push_back(L'\r');
    return true;
}
// A field that is drawn no more is not typed in
static void typing_frame(bool end) {
    if (end && s_typing && !s_typing_seen) type_in(0);
    if (end && !s_typing) s_typed.clear();
    s_typing_seen = false;
}

int text_field(int id, Rc r, std::string& value, const Field& how) {
    const bool can = how.enabled && !(s_modal && !s_modal_drawing); // not under a dialog
    const bool always = how.always && !frame::phone(); // there the keys come up over the page: only for a field that was chosen
    if (s_typing == id && !can) type_in(0);
    if (can && clicked(id, r)) {
        type_in(id);
        if (s_pad) { // no keys at hand: the ones on the screen
            s_kb = id;
            s_kb_page = 0;
        }
        request_frame();
    }
    if (can && always && !s_typing) s_typing = id;
    // one that was chosen is left by a press elsewhere, or when the selection goes away from it. A finger's is one when it goes up: it can
    // be there to move the page, or for a gesture of the system
    const bool press = in.touch ? in.released && !s_finger.moves : in.pressed;
    if (s_typing == id && !always && !s_kb && !s_kb_left &&
        ((press && !inside(r, clip_now()).in(in.mx, in.my)) || (s_keys && s_selected != id))) type_in(0);
    int did = 0;
    if (s_typing == id) {
        s_typing_seen = true;
        s_typing_always = always;
        if (s_has_phrase) {
            value.clear();
            for (const wchar_t c : s_phrase) field_add(value, how, c);
            did |= TYPED;
        }
        for (const wchar_t c : s_typed) {
            if (c == L'\r') did |= ENTERED;
            else if (c == L'\b') { if (!value.empty()) { field_drop(value); did |= TYPED; } }
            else if (field_add(value, how, c)) did |= TYPED;
        }
        if ((did & TYPED) && s_keys && !s_kb && !s_kb_left) s_selected = id; // the ring comes to what is typed in
        s_typed.clear();
        s_has_phrase = false;
        if (s_kb_left && !s_kb) { // the keyboard went: so does the typing, if the field is not one always typed in
            s_kb_left = false;
            if (!always) s_typing = 0;
        }
        if (did) request_frame();
    }
    const bool lit = s_typing == id;
    const std::wstring w = wide(value);
    if (s_kb == id) { s_kb_how = how; s_kb_text = w; }
    if (how.cells > 0) {
        const float bw = (r.w - (how.cells - 1) * 3) / how.cells;
        for (int i = 0; i < how.cells; i++) {
            const Rc k = {r.x + i * (bw + 3), r.y, bw, r.h};
            look::field(k, lit && (int)w.size() == i, 8);
            if (i < (int)w.size()) text(std::wstring(1, w[(size_t)i]), k, F_HEAD, col::on_surface, A_CENTER);
        }
        return did;
    }
    look::field(r, lit);
    const bool typed = !w.empty() || lit;
    std::wstring line = typed ? w + (lit ? L"|" : L"") : how.hint;
    const float room = r.w - how.left - how.right;
    while (typed && line.size() > 1 && text_width(line, F_BODY) > room) line.erase(0, 1); // its end shows
    text(line, {r.x + how.left, r.y, room, r.h}, F_BODY, typed ? (how.ink ? how.ink : col::on_surface) : (how.hint_ink ? how.hint_ink : col::on_surface_variant));
    if (lit && w.empty()) text(how.hint, {r.x + how.left + 8, r.y, room - 8, r.h}, F_BODY, how.hint_ink ? how.hint_ink : col::on_surface_variant); // past the mark
    return did;
}

// ---------------------------------------------------------------- the on-screen keyboard
// Its rows of letters, only those the field takes. shift, signs: it has those keys (a few signs are with the letters)
static std::vector<std::wstring> keyboard_rows(const Field& how, int page, bool& shift, bool& signs) {
    static const wchar_t* const k_letters[] = {L"1234567890", L"qwertyuiop", L"asdfghjkl'", L"zxcvbnm,.?"};
    static const wchar_t k_signs[] = L"!\"#$%&()*+-_/:;<=>@~[]{}\\^`|\u00BF\u00A1\u00E0\u00E8\u00E9\u00EC\u00F2\u00F9\u00F1\u00E7\u00FC\u00F6";
    shift = !how.upper && takes(how, L'a') && takes(how, L'A');
    std::wstring more;
    for (const wchar_t* c = k_signs; *c; c++)
        if (takes(how, *c)) more += *c;
    std::vector<std::wstring> rows;
    for (const wchar_t* row : k_letters) {
        std::wstring keys;
        for (const wchar_t* c = row; *c; c++) {
            const wchar_t k = how.upper || (shift && page == 1) ? capital(*c) : *c;
            if (takes(how, k)) keys += k;
        }
        if (!keys.empty()) rows.push_back(keys);
    }
    if (rows.empty()) rows.push_back(L"");
    signs = rows.back().size() + more.size() > 10;
    if (!signs) rows.back() += more;
    else if (page == 2) {
        rows.clear();
        for (size_t i = 0; i < more.size(); i += 10) rows.push_back(more.substr(i, 10));
    }
    return rows;
}

Rc keyboard() {
    if (!s_kb) return {};
    if (s_typing != s_kb || s_pop.open) { s_kb = 0; return {}; }
    const Field& how = s_kb_how;
    bool shift = false, signs = false;
    if (s_kb_page == 2) keyboard_rows(how, 0, shift, signs);
    if (s_kb_page == 2 && !signs) s_kb_page = 0;
    const std::vector<std::wstring> rows = keyboard_rows(how, s_kb_page, shift, signs);
    const float key_h = 56, gap = 6, pad = 20, show_h = 60;
    const float pw = std::min(W - 32, 940.0f), kw = (pw - 2 * pad - 9 * gap) / 10;
    const bool phrases = !how.phrases.empty();
    const float ph = pad + show_h + 14 + (phrases ? key_h + 14 : 0) + (float)(rows.size() + 1) * (key_h + gap) - gap + pad;
    const Rc p = {(W - pw) / 2, std::max(8.0f, H - ph - 28), pw, ph};
    s_kb_drawing = true;
    s_group = ++s_groups;
    look::use_board();
    look::scrim();
    look::board(p, 20);
    // what is being typed, large
    const Rc show = {p.x + pad, p.y + pad, pw - 2 * pad, show_h};
    look::field(show, true, 12);
    std::wstring line = s_kb_text + L"|";
    while (line.size() > 1 && text_width(line, F_TITLE_LARGE) > show.w - 36) line.erase(0, 1);
    text(line, {show.x + 18, show.y, show.w - 36, show.h}, F_TITLE_LARGE, col::on_surface);
    if (s_kb_text.empty() && !how.hint.empty()) text(how.hint, {show.x + 30, show.y, show.w - 48, show.h}, F_TITLE, col::on_surface_variant);
    float y = show.b() + 14;
    if (phrases) {
        const int n = (int)how.phrases.size();
        const float w = (pw - 2 * pad - (n - 1) * gap) / n;
        for (int i = 0; i < n; i++)
            if (button_tonal(ID_KB_PHRASE + i, {p.x + pad + i * (w + gap), y, w, key_h}, how.phrases[(size_t)i])) {
                s_phrase = how.phrases[(size_t)i];
                s_has_phrase = true;
                keyboard_done();
            }
        y += key_h + 14;
    }
    int first = 0;
    for (const std::wstring& row : rows) {
        float x = p.x + (pw - ((float)row.size() * (kw + gap) - gap)) / 2;
        for (const wchar_t c : row) {
            if (!first) first = ID_KB + (int)c;
            if (button(ID_KB + (int)c, {x, y, kw, key_h}, std::wstring(1, c), 0, true, 0xFFFFFFFF, 0xFFCBB27A, 0xFF1C1406, true)) type_char(c);
            x += kw + gap;
        }
        y += key_h + gap;
    }
    // the last row: capitals, signs, the space, erase and Done; what the field has no use for is left out
    const bool space = takes(how, L' ');
    const float side = 1.5f * kw, done = 2 * kw + gap;
    const float rest = pw - 2 * pad - done - gap - (shift ? side + gap : 0) - (signs ? side + gap : 0) - (space ? side + gap : 0);
    float x = p.x + pad;
    if (shift) {
        if (button_tonal(ID_KB_SHIFT, {x, y, side, key_h}, s_kb_page == 1 ? L"abc" : L"ABC", 0, s_kb_page != 2)) s_kb_page = s_kb_page == 1 ? 0 : 1;
        x += side + gap;
    }
    if (signs) {
        if (button_tonal(ID_KB_SIGNS, {x, y, side, key_h}, s_kb_page == 2 ? L"abc" : L"#+=")) s_kb_page = s_kb_page == 2 ? 0 : 2;
        x += side + gap;
    }
    if (space) {
        if (button_tonal(ID_KB_SPACE, {x, y, rest, key_h}, T(L"Space"))) type_char(L' ');
        x += rest + gap;
    }
    const float erase_w = space ? side : std::min(rest, done);
    if (!space) x = p.r() - pad - done - gap - erase_w;
    if (button_tonal(ID_KB_ERASE, {x, y, erase_w, key_h}, L"", ic::back)) type_char(L'\b');
    x += erase_w + gap;
    if (button_filled(ID_KB_DONE, {x, y, done, key_h}, T(L"Done"), ic::check)) keyboard_done();
    s_main = ID_KB_DONE; // MV_MAIN
    select_first(first ? first : ID_KB_DONE);
    s_kb_drawing = false;
    s_group = 0;
    if (s_kb && in.pressed && !p.in(in.mx, in.my)) keyboard_close(); // a press outside it
    return p;
}
} // namespace ui
