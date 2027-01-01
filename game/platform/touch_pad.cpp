// touch_pad.cpp - the fingers on a phone's screen and what they press (touch_pad.h).
//
// A finger is one of three things from where it lands until it leaves: the thumb on the stick (anywhere at the left that nothing
// else is on), the one on a button, which may slide to the next, or a pointer, on something of the HUD that is there to be clicked
// (MENU, the build boxes, the pods, the orders) or, out of the battle's play, on a menu.
#include "touch_pad.h"
#include "game/battle/match/battle_program.h"
#include "game/menus/loading_screen.h"
#include "game/recompiled/rec.h"
#include "game/recompiled/region.h"
#include "shared/settings.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <vector>

namespace touch_pad {

const Button BUTTON[BUTTONS] = {
    {PAD_SQUARE, {From::RIGHT, 0.38f, 0.58f, 0.078f}, "FIRE"},   {PAD_CROSS, {From::RIGHT, 0.24f, 0.71f, 0.078f}, "JUMP"},
    {PAD_CIRCLE, {From::RIGHT, 0.10f, 0.58f, 0.078f}, "BREAK"},  {PAD_TRIANGLE, {From::RIGHT, 0.24f, 0.45f, 0.078f}, "NEXT"},
    {PAD_R1, {From::RIGHT, 0.53f, 0.73f, 0.062f}, "LOCK ON"},    {PAD_R2, {From::RIGHT, 0.55f, 0.56f, 0.062f}, "LOOK"},
    {PAD_L1, {From::LEFT, 0.12f, 0.50f, 0.062f}, "ORDER"},       {PAD_L2, {From::LEFT, 0.12f, 0.34f, 0.062f}, "BUILD"},
    {PAD_SELECT, {From::MIDDLE, -0.21f, 0.07f, 0.050f}, "TURN"}, {PAD_L3, {From::MIDDLE, 0.21f, 0.07f, 0.050f}, "ZOOM"}};
const Place STICK = {From::LEFT, 0.44f, 0.68f, 0.15f};

Point middle_of(const Place& place, int window_w, int window_h) {
    const float x = place.x * (float)window_h, w = (float)window_w;
    const ScreenEdges edges = screen_edges();
    return {place.from == From::LEFT ? (float)edges.left + x : place.from == From::RIGHT ? w - (float)edges.right - x : w / 2 + x, place.y * (float)window_h};
}

namespace {

const u32 BATTLE_STATE = ra(0x800BDF8Cu);

enum class Task { STICK, BUTTON, POINTER, NONE };
struct Touch {
    long long id;
    Task task = Task::NONE;
    float x, y;             // where it is now
    Point origin{0, 0};     // the stick's middle; for a pointer, how far what it is on lies from it
    int button = -1;        // the one it is on, -1 none
    bool is_new = true;     // no frame has seen it
    bool left = false;      // it is gone: it goes with the frame that has seen it
};
std::vector<Touch> s_touches;
int s_back_frames;     // Back was pressed: Start is held for these
std::mutex s_mx;            // of the view, which the presenter reads
View s_view;

float apart(Point a, Point b) { return std::hypot(a.x - b.x, a.y - b.y); }

bool battle_is_played() {
    return mem_read32(BATTLE_STATE) == 1 && battle_is_loaded() && !battle_over() && !online_pause_open() && !chat_box_is_open() &&
           !loading_screen_is_on();
}

bool hud_button_under(int x, int y) {
    return menu_button_under(x, y) || build_hud_under(x, y) || buddy_pick_under(x, y) || order_pointer_under(x, y);
}

// The HUD's own buttons are made for a mouse, some smaller than a fingertip: a touch this near is on them. From the finger to there
bool hud_button_near(Point at, int window_h, Point& there) {
    const float NEAR_ENOUGH = 0.03f * (float)window_h;
    static const Point WAYS[] = {{0, 0}, {0, -1}, {0, 1}, {-1, 0}, {1, 0}, {-0.7f, -0.7f}, {0.7f, -0.7f}, {-0.7f, 0.7f}, {0.7f, 0.7f}};
    for (const Point& way : WAYS) {
        there = {way.x * NEAR_ENOUGH, way.y * NEAR_ENOUGH};
        if (hud_button_under((int)(at.x + there.x), (int)(at.y + there.y))) return true;
    }
    return false;
}

// the button whose middle is the nearest of those within `margin` times their size, -1 none
int button_at(Point at, int window_w, int window_h, float margin) {
    int nearest = -1;
    float best = margin;
    for (int i = 0; i < BUTTONS; i++) {
        const Place& place = BUTTON[i].place;
        const float far = apart(at, middle_of(place, window_w, window_h)) / (place.radius * (float)window_h);
        if (far < best) best = far, nearest = i;
    }
    return nearest;
}

void give_task(Touch& touch, bool played, int window_w, int window_h) {
    const float LANDS = 1.2f, LEFT_SIDE = 0.45f; // the stick's part of the window
    const Point at{touch.x, touch.y};
    if (!played) { touch.task = Task::POINTER; return; }
    if (hud_button_near(at, window_h, touch.origin)) { touch.task = Task::POINTER; return; }
    touch.button = is_on() ? button_at(at, window_w, window_h, LANDS) : -1;
    if (touch.button >= 0) { touch.task = Task::BUTTON; return; }
    if (order_pointer_takes_mouse()) { touch.task = Task::POINTER; touch.origin = {0, 0}; return; } // whom or what the order is about
    if (!is_on() || at.x > LEFT_SIDE * (float)window_w) return;
    touch.task = Task::STICK;
    const Point rest = middle_of(STICK, window_w, window_h);
    const float size = STICK.radius * (float)window_h;
    touch.origin = apart(at, rest) < size ? rest : at; // a thumb on it as it is drawn steers at once
}

// The stick at rest in its middle, all the way at STICK_REACH from it, and any thumb further out draws it along
void steer(Touch& touch, PadState& pad, View& seen, int window_h) {
    const float reach = STICK_REACH * (float)window_h, REST = 0.18f, DIRECTION = 0.38f;
    float dx = touch.x - touch.origin.x, dy = touch.y - touch.origin.y;
    const float far = std::hypot(dx, dy);
    if (far > reach) {
        dx *= reach / far;
        dy *= reach / far;
        touch.origin = {touch.x - dx, touch.y - dy};
    }
    seen.steering = true;
    seen.stick = touch.origin;
    seen.knob = {touch.origin.x + dx, touch.origin.y + dy};
    dx /= reach;
    dy /= reach;
    if (std::hypot(dx, dy) < REST) return;
    pad.lx = (u8)std::lround(128 + dx * 127);
    pad.ly = (u8)std::lround(128 + dy * 127);
    if (g_settings.analog_stick) return;
    pad.buttons |= dx < -DIRECTION ? PAD_LEFT : dx > DIRECTION ? PAD_RIGHT : 0;
    pad.buttons |= dy < -DIRECTION ? PAD_UP : dy > DIRECTION ? PAD_DOWN : 0;
}

// TB_TOUCH="frame=finger,x,y;frame=finger,up": fingers that land, move and leave at those input frames, in window pixels (test harness)
void scripted_fingers() {
    struct Step { int frame, id, x, y; bool up; };
    static std::vector<Step> steps;
    static bool parsed = false;
    static size_t next = 0;
    if (!parsed) {
        parsed = true;
        for (const char* p = getenv("TB_TOUCH"); p && *p; p = strchr(p, ';') ? strchr(p, ';') + 1 : nullptr) {
            Step s = {0, 0, 0, 0, false};
            char word[4] = "";
            if (sscanf(p, "%d=%d,%d,%d", &s.frame, &s.id, &s.x, &s.y) == 4) steps.push_back(s);
            else if (sscanf(p, "%d=%d,%3[a-z]", &s.frame, &s.id, word) == 3 && !strcmp(word, "up")) { s.up = true; steps.push_back(s); }
        }
    }
    for (; next < steps.size() && platform_input_frame() >= steps[next].frame; next++) {
        const Step& s = steps[next];
        const bool there = std::any_of(s_touches.begin(), s_touches.end(), [&](const Touch& t) { return t.id == s.id && !t.left; });
        finger(s.id, s.up ? Finger::UP : there ? Finger::MOVED : Finger::DOWN, s.x, s.y);
    }
}

} // namespace

void finger(long long id, Finger what, int x, int y) {
    if (what == Finger::DOWN) {
        Touch touch{};
        touch.id = id;
        touch.x = (float)x;
        touch.y = (float)y;
        s_touches.push_back(touch);
        return;
    }
    for (Touch& touch : s_touches) {
        if (touch.id != id || touch.left) continue;
        if (what == Finger::UP) touch.left = true;
        else touch.x = (float)x, touch.y = (float)y;
    }
}

void back() { s_back_frames = 2; }

void input(PadState& pad) {
    scripted_fingers();
    int window_w = 0, window_h = 0;
    if (!hud_window(window_w, window_h)) { s_touches.clear(); return; }
    // the ones that left, but for those that no frame has seen: a quick tap is a press too
    s_touches.erase(std::remove_if(s_touches.begin(), s_touches.end(), [](const Touch& t) { return t.left && !t.is_new; }), s_touches.end());
    const bool played = battle_is_played();
    const float SLIDES = 1.4f;
    View seen;
    seen.shown = is_on() && played;
    for (Touch& touch : s_touches) {
        if (touch.is_new) give_task(touch, played, window_w, window_h);
        touch.is_new = false;
        if (!seen.shown && touch.task != Task::POINTER) touch.task = Task::NONE; // the controller went from under it
        if (touch.task == Task::STICK) steer(touch, pad, seen, window_h);
        if (touch.task != Task::BUTTON) continue;
        touch.button = button_at({touch.x, touch.y}, window_w, window_h, SLIDES);
        if (touch.button >= 0) seen.held |= BUTTON[touch.button].bit;
    }
    pad.buttons |= seen.held;
    if (s_back_frames > 0) {
        s_back_frames--;
        pad.buttons |= PAD_START;
    }
    std::lock_guard<std::mutex> lock(s_mx);
    s_view = seen;
}

bool has_screen() {
    static const bool tested = getenv("TB_TOUCH") != nullptr;
    return ON_PHONE || tested;
}

bool is_on() {
    const int asked = g_settings.touch_controls;
    return has_screen() && (asked == TOUCH_ALWAYS || (asked == TOUCH_AUTO && gamepad_count() == 0));
}

bool pointer(int& x, int& y) {
    for (const Touch& touch : s_touches) {
        if (touch.task != Task::POINTER) continue;
        x = (int)(touch.x + touch.origin.x);
        y = (int)(touch.y + touch.origin.y);
        return true;
    }
    return false;
}

View view() {
    std::lock_guard<std::mutex> lock(s_mx);
    return s_view;
}

} // namespace touch_pad
