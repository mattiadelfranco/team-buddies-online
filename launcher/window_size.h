// window_size.h - how large the launcher's window opens and how small it may get, for both windows (main_win.cpp,
// linux/main_linux.cpp). DIPs; the size the player left it at is in the ini (launcher_width, launcher_height).
#pragma once
#include <algorithm>
#include <cmath>

namespace winsize {
const float kMinW = 1040, kMinH = 680; // what every page fits in
const float kOpenW = 1100, kOpenH = 820;
const float kTitleButtons = 268;        // the title bar's right end, for its buttons (app.cpp, title_bar): the rest moves the window
const float kEdge = 6;                 // how deep the border that resizes is

struct Fit { float zoom, w, h; }; // zoom: on top of the screen's scale; w, h: the window, in zoomed DIPs

// the window for a screen with work_w x work_h DIPs free (its taskbar out): the size asked for (0: none), as much of it
// as fits. On a screen too small for the least size (a low laptop with enlarged text) everything is drawn smaller instead.
inline Fit fit(float work_w, float work_h, float want_w, float want_h) {
    if (work_w < 1 || work_h < 1) return {1, kOpenW, kOpenH};
    const float zoom = std::max(0.5f, std::min({1.0f, work_w / kMinW, work_h / kMinH}));
    const bool asked = want_w >= 1 && want_h >= 1;
    return {zoom, std::max(kMinW, std::min(asked ? want_w : kOpenW, std::floor(work_w / zoom))),
            std::max(kMinH, std::min(asked ? want_h : kOpenH, std::floor(work_h / zoom)))};
}

// the part of the border at x, y of a w x h window: -1, 0, 1 across and down
struct Side { int x, y; };
inline Side side(float x, float y, float w, float h) {
    Side s = {x < kEdge ? -1 : x >= w - kEdge ? 1 : 0, y < kEdge ? -1 : y >= h - kEdge ? 1 : 0};
    const float corner = kEdge * 2.5f; // a corner is easier to hit than its border is deep
    if (s.y && !s.x) s.x = x < corner ? -1 : x >= w - corner ? 1 : 0;
    if (s.x && !s.y) s.y = y < corner ? -1 : y >= h - corner ? 1 : 0;
    return s;
}
} // namespace winsize
