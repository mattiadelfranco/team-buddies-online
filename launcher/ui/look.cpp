// look.cpp - see look.h.
#include "look.h"
#include "ui_backend.h"
#include "shared/tbmap.h"
#include "shared/team_colours.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <iterator>
#include <map>

namespace col {
u32 primary, on_primary, primary_side, primary_container, on_primary_container, secondary_container, on_secondary_container, tertiary, on_tertiary,
    tertiary_container, on_tertiary_container, surface = 0xFF0B2470, surface_low, surface_container, surface_high, surface_highest, on_surface,
    on_surface_variant, outline, outline_variant, error, error_container, on_error_container, success, link, on;
}

namespace look {
namespace {
// A seat's buddy: its picture in launcher/art, and its colour's number in the table that the game reads too (team_colours.h)
struct SeatsBuddy { const char* picture; int colour; };
const SeatsBuddy kBuddies[] = {{"buddy_yellow", 8}, {"buddy_blue", 0}, {"buddy_red", 7}, {"buddy_green", 2}, {"buddy_purple", 6}, {"buddy_orange", 4},
                               {"buddy_brown", 1}, {"buddy_pink", 5}, {"buddy_turquoise", 10}, {"buddy_magenta", 11}, {"buddy_burgundy", 12}, {"buddy_dark_green", 13}};
static_assert(std::size(kBuddies) == tbmap::MOST_TEAMS, "every team of the largest battle has a colour of its own");
const team_colours::TeamColour& colour_of_seat(int seat) { return team_colours::of(kBuddies[seat].colour); }
constexpr u32 SOLID = 0xFF000000;
} // namespace

u32 seat_ink(int seat) { return SOLID | colour_of_seat(seat).ink; }

namespace {
const u32 kCream = 0xFFFFF9E8, kCreamSide = 0xFFCBB27A;
struct Paint { u32 base, light, line, shade; bool dark_ink; }; // the site's (js/land.js)
const Paint kPaint[G_COUNT] = {
    {0xFF0F6B35, 0xFF3FAE58, 0xFF07381B, 0x5C04381A, false}, {0xFF74B332, 0xFFA9DD55, 0xFF2F6B1B, 0x4C1E5412, true},
    {0xFF1A3FB0, 0xFF7FA6FF, 0xFF0A1F66, 0x590A1F66, false}, {0xFF2C9BE0, 0xFFA5E4FF, 0xFF0F4B86, 0x5C083C82, true},
    {0xFFCD9049, 0xFFF3CB8D, 0xFF6E3F16, 0x4C683A10, true},  {0xFF4A5A78, 0xFF93A6C8, 0xFF1E2840, 0x59141E36, false}};
Ground s_ground = G_HEDGE;

void shared() { // the same on everything
    using namespace col;
    primary = 0xFFFFAB14;
    on_primary = 0xFF12330A;
    primary_side = 0xFFB86A04;
    on = 0xFFA9DD55;
    outline = ui::kInk;
}
} // namespace

void set_ground(Ground g) { s_ground = g; use_ground(); }

void use_board() {
    using namespace col;
    shared();
    surface = surface_container = kCream;
    surface_low = 0xFFF6ECCD;
    surface_high = 0xFFF3E6BF;
    surface_highest = 0xFFFFFFFF;
    on_surface = 0xFF1C1406;
    on_surface_variant = 0xFF5E4D2B;
    outline_variant = 0xFFE0CF9F;
    primary_container = 0xFFFFE29B;
    on_primary_container = 0xFF3A2600;
    secondary_container = 0xFFFFFFFF;
    on_secondary_container = 0xFF1C1406;
    tertiary = link = 0xFF1746B8;
    on_tertiary = 0xFFFFFFFF;
    tertiary_container = 0xFFD5E2FF;
    on_tertiary_container = 0xFF0B2470;
    error = 0xFFB3261E;
    error_container = 0xFFFFD9D2;
    on_error_container = 0xFF7A130B;
    success = 0xFF3B7212;
}

static void on_dark(u32 back) {
    using namespace col;
    use_board();
    surface = back;
    on_surface = 0xFFFFFFFF;
    on_surface_variant = 0xFFDCE6F5;
    outline_variant = 0x40FFFFFF;
    link = 0xFFFFFFFF;
    tertiary = 0xFFA9C8FF;
    on_tertiary = 0xFF0B2470;
    error = 0xFFFFC2B5;
    success = 0xFFC4F542;
}
void use_night() { on_dark(0xFF0B2470); }
void use_ground() {
    const Paint& p = kPaint[s_ground];
    if (!p.dark_ink) { on_dark(p.base); return; }
    use_board();
    col::surface = p.base;
    const u32 ink = s_ground == G_SEA ? 0xFF04183F : s_ground == G_DIRT ? 0xFF2E1604 : 0xFF12330A;
    col::on_surface = col::on_surface_variant = col::link = col::tertiary = ink;
    col::outline_variant = col::alpha(ink, 0.35f);
    col::error = 0xFF7A0E06;
    col::success = ink;
}

// ---------------------------------------------------------------- the ground
// A shape's outline: straight sides, corners rounded with an arc of a circle, and along the inside of it an edge of
// several tones. Drawn once into a picture of the window's own pixels, again when it changes.
namespace {
struct Pt { float x, y; };
std::vector<Pt> rounded(const std::vector<Pt>& p, float r) {
    std::vector<Pt> out;
    const size_t n = p.size();
    for (size_t i = 0; i < n; i++) {
        const Pt a = p[(i + n - 1) % n], b = p[i], c = p[(i + 1) % n];
        const float ux = a.x - b.x, uy = a.y - b.y, vx = c.x - b.x, vy = c.y - b.y, U = std::hypot(ux, uy), V = std::hypot(vx, vy);
        const float cosv = std::clamp((ux * vx + uy * vy) / (U * V), -1.0f, 1.0f), turn = 3.14159265f - std::acos(cosv);
        if (turn < 0.01f) continue;
        const float t = std::min({r * std::tan(turn / 2), U / 2, V / 2}), R = t / std::tan(turn / 2);
        const Pt s = {b.x + ux / U * t, b.y + uy / U * t}, e = {b.x + vx / V * t, b.y + vy / V * t};
        // the arc's centre: from b along the bisector
        float bx = ux / U + vx / V, by = uy / U + vy / V;
        const float bl = std::hypot(bx, by), d = std::hypot(R, t);
        bx = b.x + bx / bl * d;
        by = b.y + by / bl * d;
        const float a0 = std::atan2(s.y - by, s.x - bx);
        float da = std::atan2(e.y - by, e.x - bx) - a0;
        if (da > 3.14159265f) da -= 6.2831853f;
        if (da < -3.14159265f) da += 6.2831853f;
        for (int k = 0; k <= 10; k++) out.push_back({bx + R * std::cos(a0 + da * k / 10), by + R * std::sin(a0 + da * k / 10)});
    }
    return out;
}

ui::Picture s_land;
struct LandKey { int ground = -1; float w = 0, h = 0, scale = 0, a = 0, b = 0, c = 0; bool operator==(const LandKey& o) const {
    return ground == o.ground && w == o.w && h == o.h && scale == o.scale && a == o.a && b == o.b && c == o.c; } } s_land_key;

// c over d
void over(u32& d, u32 c, float a) {
    if (a <= 0) return;
    a = std::min(a, 1.0f) * (float)(c >> 24) / 255;
    u32 o = 0xFF000000u;
    for (int s = 0; s < 24; s += 8) o |= (u32)std::lround((float)((d >> s) & 255) * (1 - a) + (float)((c >> s) & 255) * a) << s;
    d = o;
}

// how far x is from the blueprint's lines, 40 apart
float to_grid(float x) { return std::fabs(x - 8 - std::round((x - 8) / 40) * 40); }
void grid(u32& d, float gx, float gy, u32 c, float width) {
    over(d, c, std::clamp((width / 2 + 0.35f - std::min(gx, gy)) / 0.7f, 0.0f, 1.0f));
}

void paint_land(const std::vector<Pt>& corners, const Paint& p, bool plan) {
    const float sc = ui::pixel_scale();
    const int w = (int)std::lround(ui::W * sc), h = (int)std::lround(ui::H * sc);
    const std::vector<Pt> v = rounded(corners, 12);
    const float deep = 17; // how far in the edge goes, in DIPs
    // the distance to the outline, only near it
    std::vector<float> dist((size_t)w * h, deep * 2);
    for (size_t i = 0; i < v.size(); i++) {
        const Pt a = v[i], b = v[(i + 1) % v.size()];
        const float dx = b.x - a.x, dy = b.y - a.y, l2 = dx * dx + dy * dy;
        const int x0 = std::max(0, (int)((std::min(a.x, b.x) - deep) * sc)), x1 = std::min(w, (int)((std::max(a.x, b.x) + deep) * sc) + 1);
        const int y0 = std::max(0, (int)((std::min(a.y, b.y) - deep) * sc)), y1 = std::min(h, (int)((std::max(a.y, b.y) + deep) * sc) + 1);
        for (int y = y0; y < y1; y++)
            for (int x = x0; x < x1; x++) {
                const float px = ((float)x + 0.5f) / sc - a.x, py = ((float)y + 0.5f) / sc - a.y;
                const float t = l2 > 0 ? std::clamp((px * dx + py * dy) / l2, 0.0f, 1.0f) : 0;
                float& d = dist[(size_t)y * w + x];
                d = std::min(d, std::hypot(px - t * dx, py - t * dy));
            }
    }
    s_land.w = w;
    s_land.h = h;
    s_land.serial++;
    s_land.rgba.assign((size_t)w * h, 0);
    std::vector<float> cross, gx(w);
    for (int x = 0; x < w; x++) gx[x] = to_grid(((float)x + 0.5f) / sc);
    for (int y = 0; y < h; y++) {
        const float py = ((float)y + 0.5f) / sc, gy = to_grid(py);
        cross.clear();
        for (size_t i = 0; i < v.size(); i++) {
            const Pt a = v[i], b = v[(i + 1) % v.size()];
            if ((a.y <= py) != (b.y <= py)) cross.push_back(a.x + (py - a.y) / (b.y - a.y) * (b.x - a.x));
        }
        std::sort(cross.begin(), cross.end());
        size_t k = 0;
        for (int x = 0; x < w; x++) {
            const float px = ((float)x + 0.5f) / sc;
            while (k < cross.size() && cross[k] <= px) k++;
            const bool inside = k & 1;
            const float d = dist[(size_t)y * w + x], in = std::clamp((inside ? d : -d) * sc + 0.5f, 0.0f, 1.0f);
            u32 c = 0xFF0B2470; // the menu's blue, with the site's faint blueprint
            if (in < 1) grid(c, gx[x], gy, 0x303F6AE0, 1.2f);
            if (in > 0) {
                u32 g = p.base;
                if (plan) grid(g, gx[x], gy, 0xFF2F57CC, 1.4f);
                if (d < deep) {
                    const auto band = [&](float to) { return std::clamp((to - d) * sc + 0.5f, 0.0f, 1.0f); };
                    for (float to : {16.0f, 12.5f, 9.5f}) over(g, p.shade, band(to) * 0.55f);
                    over(g, p.light, band(5.5f));
                    over(g, p.line, band(2.2f));
                    over(c, g, in);
                } else c = g;
            }
            s_land.rgba[(size_t)y * w + x] = (c & 0xFF00FF00u) | (c & 255) << 16 | (c >> 16 & 255);
        }
    }
}

void land_with(const LandKey& k, const std::vector<Pt>& corners) {
    if (!(k == s_land_key)) {
        paint_land(corners, kPaint[s_ground], s_ground == G_PLAN);
        s_land_key = k;
    }
    ui::image(s_land, {0, 0, ui::W, ui::H});
}
} // namespace

void land(Rc tab, float menu_w, float bar_h) {
    const float W = ui::W, H = ui::H, out = 40; // out: past the window, where there is no edge to see
    const float low = bar_h > 0 ? H - bar_h : H + out;
    const LandKey k = {s_ground, W, H, ui::pixel_scale(), tab.y, tab.h, tab.x};
    std::vector<Pt> p = {{menu_w, -out}};
    if (tab.w > 0) { // out to the menu's item and back, cut at 45 degrees
        const float c = std::min(12.0f, tab.h / 2 - 4);
        p.insert(p.end(), {{menu_w, tab.y - c}, {menu_w - c, tab.y}, {tab.x + c, tab.y}, {tab.x, tab.y + c}, {tab.x, tab.b() - c}, {tab.x + c, tab.b()},
                           {menu_w - c, tab.b()}});
        p.push_back({menu_w, tab.b() + c});
        if (tab.b() + c >= low - 14) { // the lowest item: down to the ground's lower side
            p.resize(p.size() - 4);
            p.insert(p.end(), {{tab.x, low - c}, {tab.x + c, low}});
        }
    }
    // the lower side steps up and down, as the site's borders do
    if (tab.b() + 26 < low) p.insert(p.end(), {{menu_w, low - 16}, {menu_w + 16, low}});
    p.insert(p.end(), {{W - 300, low}, {W - 288, low + 10}, {W - 24, low + 10}, {W - 12, low}, {W + out, low}, {W + out, -out}});
    land_with(k, p);
}

// ---------------------------------------------------------------- boards, plates, fields
void plate(Rc r, u32 face, u32 side, float radius, float down, float depth) {
    const float d = depth * down;
    const Rc top = {r.x, r.y + d, r.w, r.h - depth};
    ui::fill({r.x, r.y + d, r.w, r.h - d}, ui::kInk, radius);
    ui::fill({r.x + 2, top.y + 2, r.w - 4, r.h - d - 4}, side, radius - 2);
    ui::fill({r.x + 2, top.y + 2, r.w - 4, top.h - 4}, face, radius - 2);
}
void board(Rc r, float radius) {
    plate(r, kCream, kCreamSide, radius, 0, 5);
    use_board();
}
void field(Rc r, bool focus, float radius) {
    ui::fill(r, focus ? col::tertiary : ui::kInk, radius);
    const float w = focus ? 3.0f : 2.0f;
    ui::fill(r.inset(w, w), 0xFFFFFFFF, radius - w);
}

void bar(Rc r, float from, float to) {
    const Rc b = {r.x, r.y + (r.h - 12) / 2, r.w, 12}, in = b.inset(2, 2);
    ui::fill(b, ui::kInk, 6);
    ui::fill(in, 0xFFFFFFFF, 4);
    if (to > from) ui::fill({in.x + in.w * from, in.y, std::max(8.0f, in.w * (to - from)), in.h}, col::on, 4);
}
void scrim(float a) { ui::fill({0, 0, ui::W, ui::H}, col::alpha(0xFF050F33, 0.62f * a)); }
void seat(Rc r, int team, bool on) {
    if (!on) {
        ui::fill(r, col::surface_low, 11);
        ui::stroke(r, col::outline_variant, 11, 2);
        return;
    }
    ui::fill(r, ui::kInk, 11);
    ui::fill(r.inset(2, 2), SOLID | colour_of_seat(team).cloth, 9);
    ui::fill({r.x + 10, r.y + 2, r.w - 12, r.h - 4}, 0xFFFFFFFF, 9);
}

// ---------------------------------------------------------------- pictures
// Kept at three times the size they show at or more; each size drawn is made once, averaging, in the window's own pixels.
void buddy(int s, Rc r, u32 empty) {
    if (s >= 0) art(kBuddies[s].picture, r);
    else art("buddy_none", r, 0.5f, empty ? empty : col::on_surface);
}
static const ui::Picture& whole_art(const char* name) { // empty: it can't be read
    static std::map<std::string, ui::Picture> whole;
    ui::Picture& p = whole[name];
    size_t n = 0;
    const unsigned char* b = p.w ? nullptr : ui::detail::art_file(name, n);
    tbmap::Image img;
    if (b && tbmap::png_read(b, n, img)) {
        p.w = img.w;
        p.h = img.h;
        p.rgba = std::move(img.rgba);
    }
    return p;
}
static void draw_sized(const ui::Picture& p, const std::string& name, Rc r, float alpha, u32 tint) {
    static std::map<std::string, ui::Picture> sized;
    if (!p.w) return;
    const float sc = ui::pixel_scale(), k = std::min(r.w / (float)p.w, r.h / (float)p.h) * sc;
    const int w = std::max(1, (int)std::lround((float)p.w * k)), h = std::max(1, (int)std::lround((float)p.h * k));
    ui::Picture& s = sized[name + " " + std::to_string(w) + " " + std::to_string((int)(alpha * 100)) + " " + std::to_string(tint)];
    if (!s.w) {
        s.w = w;
        s.h = h;
        s.rgba.resize((size_t)w * h);
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++) {
                const float x0 = (float)x * (float)p.w / (float)w, x1 = (float)(x + 1) * (float)p.w / (float)w;
                const float y0 = (float)y * (float)p.h / (float)h, y1 = (float)(y + 1) * (float)p.h / (float)h;
                float sum[4] = {}, area = 0;
                for (int v = (int)y0; v < p.h && (float)v < y1; v++)
                    for (int u = (int)x0; u < p.w && (float)u < x1; u++) {
                        const float a = (std::min(x1, (float)u + 1) - std::max(x0, (float)u)) * (std::min(y1, (float)v + 1) - std::max(y0, (float)v));
                        const u32 c = p.rgba[(size_t)v * p.w + u];
                        const float ca = a * (float)(c >> 24);
                        for (int i = 0; i < 3; i++) sum[i] += ca * (float)(c >> (8 * i) & 255);
                        sum[3] += ca;
                        area += a;
                    }
                u32 o = 0;
                if (sum[3] > 0) for (int i = 0; i < 3; i++) o |= (u32)std::clamp(std::lround(sum[i] / sum[3]), 0L, 255L) << (8 * i);
                if (tint) o = (tint & 0xFF00) | (tint & 255) << 16 | (tint >> 16 & 255);
                s.rgba[(size_t)y * w + x] = o | (u32)std::clamp(std::lround(sum[3] / area * alpha), 0L, 255L) << 24;
            }
    }
    const float px = std::round((r.x + r.w / 2) * sc - (float)w / 2), py = std::round((r.y + r.h) * sc) - (float)h;
    ui::image(s, {px / sc, py / sc, (float)w / sc, (float)h / sc});
}
void art(const char* name, Rc r, float alpha, u32 tint) { draw_sized(whole_art(name), name, r, alpha, tint); }

// flags.png has a place for every two letters, the first down and the second across (launcher/art/make/flags.js)
void flag(const std::string& country, Rc r) {
    static std::map<std::string, ui::Picture> flags;
    const auto letter = [](char c) { return c >= 'A' && c <= 'Z'; };
    if (country.size() != 2 || !letter(country[0]) || !letter(country[1])) return;
    ui::Picture& p = flags[country];
    const ui::Picture& all = whole_art("flags");
    if (!p.w && all.w) {
        p.w = all.w / 26;
        p.h = all.h / 26;
        for (int y = 0; y < p.h; y++) {
            const auto from = all.rgba.begin() + (std::ptrdiff_t)((country[0] - 'A') * p.h + y) * all.w + (country[1] - 'A') * p.w;
            p.rgba.insert(p.rgba.end(), from, from + p.w);
        }
    }
    draw_sized(p, "flag " + country, r, 1, 0);
}
} // namespace look
