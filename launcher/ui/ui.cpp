// ui.cpp - input routing, animation and the widgets of the launcher (their look is the web site's, look.h), on the drawing primitives of a
// backend (ui_d2d.cpp: Direct2D on Windows; ui_soft.cpp: software drawing on Linux).
#include "ui_backend.h"
#include "look.h"
#include <algorithm>
#include <cmath>
#include <unordered_map>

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
    float scroll = -1;              // list offset when it is taller than the window (-1: place the choice in view)
    int result_id = 0, result = -1; // choice made, delivered to dropdown(id) on the next frame
} static s_pop;

void detail::frame_start(double dt, bool snap) {
    s_dt = dt;
    s_animating = s_again = false;
    if (!snap && s_pop.open && in.escape) s_pop.open = in.escape = false; // the menu alone, not the dialog it is in
}

bool detail::frame_finish() {
    if (in.released) s_active = 0;
    in.pressed = in.released = in.enter = in.escape = false;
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
        {0xE74D, 0xE92E}, {0xE898, 0xF09B}, {0xE8B9, 0xE3F4}, {0xE8E5, 0xE89C}, {0xE721, 0xEF7A}, {0xE943, 0xE86F}, {0xE8A7, 0xE89E}, {0xE767, 0xE050}, {0xE74F, 0xE04F},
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
void modal_drawing(bool on) { s_modal_drawing = on; }

static bool blocked() {
    if (s_pop.open) return !s_pop.drawing; // the open menu is over everything, a dialog's own too
    return s_modal && !s_modal_drawing;
}

bool hovered(Rc r) { return !blocked() && r.in(in.mx, in.my); }

bool clicked(int id, Rc r) {
    s_rects[id] = r;
    if (blocked()) return false;
    if (in.pressed && r.in(in.mx, in.my)) s_active = id;
    return in.released && s_active == id && r.in(in.mx, in.my);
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
    if (maxs > 0 && m.in(in.mx, in.my)) s_pop.scroll = std::clamp(s_pop.scroll - in.wheel * ih * 2, 0.0f, maxs);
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
    float t = (float)(v - lo) / (hi - lo);
    float x = r.x + r.w * t;
    fill({r.x - 6, cy - 6, r.w + 12, 12}, col::alpha(kInk, alpha), 6);
    fill({r.x - 4, cy - 4, r.w + 8, 8}, 0xFFFFFFFF, 4);
    fill({r.x - 4, cy - 4, x - r.x + 4, 8}, col::on, 4);
    circle(x, cy, 12, col::alpha(kInk, alpha));
    circle(x, cy, 10, enabled && (hovered(hit) || held(id)) ? 0xFFFFC75C : col::primary);
    return changed;
}
} // namespace ui
