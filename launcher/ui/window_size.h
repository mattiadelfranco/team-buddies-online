// window_size.h - how large the launcher's window opens and how small it may get, for both windows (main_win.cpp,
// main_linux.cpp). DIPs; the size the player left it at is in the ini (launcher_width, launcher_height).
#pragma once
#include <algorithm>
#include <cmath>

namespace winsize {
const float kMinW = 1040, kMinH = 680; // what every page fits in
const float kOpenW = 1100, kOpenH = 820;
const float kTitleButtons = 352;        // the title bar's right end, for its buttons (app.cpp, title_bar): the rest moves the window
const float kEdge = 6;                 // how deep the border that resizes is

struct Fit { float zoom, w, h; }; // zoom: on top of the screen's scale; w, h: the window, in zoomed DIPs

// how large the launcher is drawn (the launcher_size setting, settings.h): there is one layout, a larger one is the same
// drawn with more zoom. 0 automatic: as large as a window that fills its screen lets it be (filled_zoom)
inline float asked_zoom(int size) { return size == 2 ? 1.25f : size == 3 ? 1.5f : 1.0f; } // LauncherSize: large, larger

// the window for a screen with work_w x work_h DIPs free (its taskbar out): the size asked for (0: none), as much of it
// as fits. On a screen too small for the least size (a low laptop with enlarged text, or a size larger than the screen
// has room for) everything is drawn smaller instead.
inline Fit fit(float work_w, float work_h, float want_w, float want_h, int size = 0) {
    if (work_w < 1 || work_h < 1) return {asked_zoom(size), kOpenW, kOpenH};
    const float zoom = std::max(0.5f, std::min({asked_zoom(size), work_w / kMinW, work_h / kMinH}));
    const bool asked = want_w >= 1 && want_h >= 1;
    return {zoom, std::max(kMinW, std::min(asked ? want_w : kOpenW, std::floor(work_w / zoom))),
            std::max(kMinH, std::min(asked ? want_h : kOpenH, std::floor(work_h / zoom)))};
}

// the automatic size, for a window that fills its screen (maximized or full screen) and is w x h DIPs before any zoom:
// the most zoom in which the least size still fits, for a TV seen from far. Never less than zoom, the window's own (fit)
inline float filled_zoom(float w, float h, float zoom) {
    for (const float z : {2.0f, 1.75f, 1.5f, 1.25f})
        if (z > zoom && kMinW * z <= w && kMinH * z <= h) return z;
    return zoom;
}

// a phone's screen, w x h DIPs: everything is drawn smaller or larger, so that what the phone's layout (frame.h) needs fits
const float kPhoneW = 900, kPhoneH = 500;
inline float phone_zoom(float w, float h) { return std::clamp(std::min(w / kPhoneW, h / kPhoneH), 0.5f, 1.5f); }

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
