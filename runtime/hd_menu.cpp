// hd_menu.cpp - the game's menus. The front end draws a screen with two routines, one for a
// numbered picture and one for a line of text; what they were asked for in a frame (HdMenu, in the game's 640 x 256
// places) is drawn here again over the whole window: the painted ground behind, cards and plates like the battle HUD's,
// the port's own drawings, and the words of the game's pictures in the port's letters. The places, the choices and the
// input stay the game's. Lengths are in units: 1080 are the window's height, a menu is 1440 of them wide.
#include "hd_world.h"
#include "hud_hd.h"
#include "tbmap.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <functional>
#include <iterator>
#include <map>

namespace {

const u32 INK = 0x0D0D0E, WHITE = 0xFFFFFF, GOLD = 0xF2B90F, YELLOW = 0xFFD84A;
const float CARD_DOWN = 12; // TEAM SELECT: the names over the cards need this much more room
const float SX = 1440 / 640.f, SY = 1080 / 256.f; // units a pixel of the game's

enum { HOME = 0, TEAM_SELECT = 1, BATTLE_SELECT = 2, GAME_SELECT = 5, TEAM_EDIT = 6, OPTIONS = 9, CONTROL = 11 };

// the words of the game's pictures: English, Italian, Spanish (nullptr: as in English); '\n': a new line
struct Word { int n; const char* t[3]; };
const Word k_words[] = {
#include "hd_menu_words.inc"
};
const char* const k_tasks[32][3] = {
#include "hd_tasks.inc"
};

// the levels' names on the player's disc, in the three languages (cd_level_titles), and the ones on BATTLE SELECT's cards
// (pictures 15 on; -1: that map is no level, its name is in the list)
std::vector<std::string> s_levels[3], s_cards[3];
const int LEVEL_NAMES = 1000, CARD_NAMES = 15;
const int CARD_LEVEL[] = {0, 6, 11, 8, 17, 21, 25, 31, -1, -1, -1, -1, -1, -1, -1, -1, -1, 1, 7, 19};

const char* word(int n, int lang) {
    const size_t l = lang > 0 && lang < 3 ? (size_t)lang : 0;
    if (n >= LEVEL_NAMES && n < LEVEL_NAMES + 32) return (size_t)(n - LEVEL_NAMES) < s_levels[l].size() ? s_levels[l][n - LEVEL_NAMES].c_str() : nullptr;
    if (n >= CARD_NAMES && n < CARD_NAMES + (int)std::size(CARD_LEVEL) && CARD_LEVEL[n - CARD_NAMES] >= 0) {
        const size_t k = (size_t)CARD_LEVEL[n - CARD_NAMES];
        return k < s_cards[l].size() ? s_cards[l][k].c_str() : nullptr;
    }
    for (const Word& w : k_words)
        if (w.n == n) return lang > 0 && lang < 3 && w.t[lang] ? w.t[lang] : w.t[0];
    return nullptr;
}

} // namespace

const char* hd_menu_word(int n, int lang) { return word(n, lang); }

// read once, on the game's thread, before a screen that names them is painted (hd_front.cpp paints on its own)
void hd_menu_levels() {
    static bool done;
    if (done) return;
    done = true;
    for (int l = 0; l < 3; l++) {
        s_levels[l] = cd_level_titles(l);
        for (const std::string& s : s_levels[l]) s_cards[l].push_back(hd_two_lines(s));
    }
}

// a long name in two lines, where it splits best
std::string hd_two_lines(std::string s) {
    size_t cut = std::string::npos;
    for (size_t i = 0; i < s.size(); i++)
        if (s[i] == ' ' && (cut == std::string::npos || std::max(i, s.size() - i) < std::max(cut, s.size() - cut))) cut = i;
    if (cut != std::string::npos && s.size() > 9) s[cut] = '\n';
    return s;
}

namespace {

std::vector<std::string> lines_of(const std::string& s) {
    std::vector<std::string> v;
    size_t a = 0;
    for (size_t b; (b = s.find('\n', a)) != std::string::npos; a = b + 1) v.push_back(s.substr(a, b - a));
    v.push_back(s.substr(a));
    return v;
}

struct Sheet { // drawing in units, the menu's left edge at 0
    VecPic& p;
    float u, ox;
    float side = 0; // where the window's left edge is: the screen's name and the buttons keep to it in a wide window
    float X(float x) const { return ox + x * u; }
    // a line of text round (x, y), as large as `size` and no wider than `room`
    void text(const std::string& s, float x, float y, float size, float room, u32 colour = WHITE, float rim = 0.19f) {
        const float w = vec_text_width(s, size);
        if (w > room && w > 0) size *= room / w;
        vec_text(p, s, X(x - vec_text_width(s, size) / 2), (y + 0.355f * size) * u, size * u, size * u * rim, colour, INK);
    }
    void words(const std::string& s, float x, float y, float size, float room, u32 colour = WHITE) {
        const auto v = lines_of(s);
        float z = size;
        for (const auto& l : v) z = std::min(z, size * room / std::max(1.f, vec_text_width(l, size)));
        for (size_t i = 0; i < v.size(); i++) text(v[i], x, y + ((float)i - (v.size() - 1) * 0.5f) * z * 0.98f, z, room, colour);
    }
    void plate(float x, float y, float w, float h, float r, HdPlate k, float alpha = 1) { hd_plate(p, X(x), y * u, w * u, h * u, r * u, u, k, alpha); }
    void path(const char* d, float x, float y, float k, u32 fill, u32 line = INK, float width = 5) { vec_path(p, d, {X(x), y * u, k * u}, fill, line, width); }
};

// what stays the same from one change to the next is drawn once
struct Stamp { VecPic pic; };
std::map<std::string, Stamp> s_stamps;
float s_stamp_u = 0;

// a drawing in the box x, y, w, h (units) with room for its lines round it
void stamp(Sheet& s, const std::string& key, float x, float y, float w, float h, const std::function<void(Sheet&)>& draw) {
    const float room = 24;
    if (s_stamps.size() > 160) s_stamps.clear();
    Stamp& t = s_stamps[key];
    if (!t.pic.w) {
        t.pic.size((int)std::ceil((w + 2 * room) * s.u), (int)std::ceil((h + 2 * room) * s.u));
        Sheet b{t.pic, s.u, room * s.u};
        draw(b);
    }
    vec_paste(s.p, t.pic, (int)std::lround(s.X(x - room)), (int)std::lround((y - room) * s.u));
}
const float TOP = 24; // a stamp's drawing starts at (0, TOP)

void grey(VecPic& p) { // a card that is not the chosen one
    for (u32& q : p.px) {
        const int r = q & 255, g = q >> 8 & 255, b = q >> 16 & 255, l = (r * 3 + g * 6 + b) / 10;
        auto f = [&](int c) { return (u32)std::clamp((l * 3 + c) * 17 / 100, 0, 255); };
        q = (q & 0xFF000000) | f(b) << 16 | f(g) << 8 | f(r);
    }
}

// ---------------------------------------------------------------- pieces

void tree(Sheet& s, float x, float y, float k) { // 100 x 170
    s.path("M40 100H60L64 168H36Z", x, y, k, 0x7A3A24);
    s.path("M30 4H70L96 34V84L66 116H34L4 84V34Z", x, y, k, 0x0A9A3C);
    vec_path(s.p, "M70 6.5L93 35V83L66 113.5Z", {s.X(x), y * s.u, k * s.u}, 0x08702E);
}

// a crate of the stack, seen from a corner: (gx, gy) on the floor, gz up; `z` the side of one
void stack(Sheet& s, float cx, float cy, float z, int nx, int ny, int nz) {
    const float ax = 0.87f * z, ay = 0.42f * z;
    const float ox = cx - (nx - ny) * ax / 2, oy = cy + nz * z / 2 - (nx + ny) * ay / 2;
    for (int gz = 0; gz < nz; gz++)
        for (int gy = 0; gy < ny; gy++)
            for (int gx = 0; gx < nx; gx++) {
                const float x = ox + (gx - gy) * ax, y = oy + (gx + gy) * ay - gz * z, k = z / 100;
                s.path("M0 -100L87 -58L0 -16L-87 -58Z", x, y, k, 0xDC3A2C, INK, 7);
                s.path("M0 -16L87 -58V42L0 84Z", x, y, k, 0xA8221C, INK, 7);
                s.path("M0 -16L-87 -58V42L0 84Z", x, y, k, 0xCE2C22, INK, 7);
                s.path("M0 -78L46 -57L0 -36L-46 -57Z", x, y, k, 0xFFD03A, INK, 5);
                s.path("M20 2L67 -21V33L20 56Z", x, y, k, 0xC29414, INK, 5);
                s.path("M-20 2L-67 -21V33L-20 56Z", x, y, k, 0xEEBA1E, INK, 5);
            }
}

const char* const PAD_BODY = "M22 8H78C94 8 99 34 100 58C101 78 86 80 78 64L71 52H29L22 64C14 80 -1 78 0 58C1 34 6 8 22 8Z";
void pad(Sheet& s, float x, float y, float k, bool large) { // 100 x 78
    if (large) s.path("M14 2V-5C14 -9 32 -9 32 -5V2Z M68 2V-5C68 -9 86 -9 86 -5V2Z", x, y, k, 0x5A5E68, INK, 2.6f);
    s.path("M12 10V4C12 0 34 0 34 4V10Z M66 10V4C66 0 88 0 88 4V10Z", x, y, k, 0x7C808C, INK, 2.6f);
    s.path(PAD_BODY, x, y, k, 0xC9CED6, INK, 2.6f);
    s.path("M17 18H25V24H31V32H25V38H17V32H11V24H17Z", x, y, k, 0x3A3D42, INK, 1.2f);
    const struct { float x, y; u32 c; } b[] = {{79, 19, 0x3AA82C}, {88, 28, 0xE0281E}, {79, 37, 0x2F86D0}, {70, 28, 0xF07AA0}};
    for (const auto& q : b) vec_circle(s.p, s.X(x + q.x * k), (y + q.y * k) * s.u, 4.6f * k * s.u, q.c, INK, 1.2f * k * s.u);
    if (large)
        for (float cx : {35.5f, 61.5f}) {
            vec_circle(s.p, s.X(x + cx * k), (y + 44 * k) * s.u, 5.6f * k * s.u, 0x5A5E68, INK, 1.4f * k * s.u);
            vec_circle(s.p, s.X(x + cx * k), (y + 44 * k) * s.u, 3 * k * s.u, 0x8A8E98);
        }
    s.path("M42.5 22H48.5V26H42.5Z M51 22H57V26H51Z", x, y, k, 0x3A3D42, INK, 0.8f);
}

// the pictures' box: a scene in a rounded card with an ink line, the word at its foot
void card(Sheet& s, float w, float h, const std::function<void(Sheet&)>& scene, const std::string& t, float size, bool dim) {
    const float r = std::min(26.f, h * 0.16f), y = TOP;
    VecPic q;
    q.size(s.p.w, s.p.h);
    Sheet c{q, s.u, s.ox};
    scene(c);
    // the scene cut to the card
    VecPic mask;
    mask.size(s.p.w, s.p.h);
    vec_rect(mask, s.X(0), y * s.u, w * s.u, h * s.u, r * s.u, WHITE);
    for (size_t i = 0; i < q.px.size(); i++) {
        const u32 a = mask.px[i] >> 24;
        if (a == 255) continue;
        u32 o = 0;
        for (int b = 0; b < 32; b += 8) o |= ((q.px[i] >> b & 255) * a / 255) << b;
        q.px[i] = o;
    }
    if (dim) grey(q);
    vec_paste(s.p, q, 0, 0);
    char d[400];
    snprintf(d, sizeof d, "M%g %gH%gA%g %g 0 0 1 %g %gV%gA%g %g 0 0 1 %g %gH%gA%g %g 0 0 1 0 %gV%gA%g %g 0 0 1 %g %gZ", r, y, w - r, r, r, w, y + r, y + h - r, r, r,
             w - r, y + h, r, r, r, y + h - r, y + r, r, r, r, y);
    s.path(d, 0, 0, 1, VEC_NONE, INK, 6);
    if (!t.empty()) s.words(t, w / 2, y + h - size * 0.72f - (float)(lines_of(t).size() - 1) * size * 0.49f, size, w - 40, dim ? 0xC8CCD0 : WHITE);
}

void fill(Sheet& s, float w, float h, u32 sky, u32 ground, u32 edge, float at) {
    vec_rect(s.p, s.X(0), TOP * s.u, w * s.u, h * s.u, 0, sky);
    vec_rect(s.p, s.X(0), (TOP + h * at) * s.u, w * s.u, h * (1 - at) * s.u, 0, ground);
    vec_rect(s.p, s.X(0), (TOP + h * at) * s.u, w * s.u, 6 * s.u, 0, edge);
}

// the pictures of three of HOME's buttons, rendered by tools/home_art.cpp; without the file, the plain drawing below
const tbmap::Image* home_picture(int n) {
    static const char* const NAME[4] = {"menu-single.png", nullptr, "menu-options.png", "menu-control.png"};
    static tbmap::Image img[4];
    static bool read[4];
    if (n > 3 || !NAME[n]) return nullptr;
    if (!read[n]) {
        read[n] = true;
        std::ifstream f(hd_file(NAME[n]), std::ios::binary);
        const std::vector<u8> png((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
        if (png.empty() || !tbmap::png_read(png.data(), png.size(), img[n], 4096)) { img[n] = {}; plog("menu: no %s\n", NAME[n]); }
    }
    return img[n].w > 0 ? &img[n] : nullptr;
}
// it covers the card, its middle in the card's; every pixel the mean of those that fall on it
void picture(Sheet& s, const tbmap::Image& m, float w, float h) {
    const float x0 = s.X(0), y0 = TOP * s.u, W = w * s.u, H = h * s.u, k = std::min((float)m.w / W, (float)m.h / H);
    const float ox = ((float)m.w - W * k) / 2, oy = ((float)m.h - H * k) / 2;
    auto spread = [](float a, float b, int n, std::vector<std::pair<int, float>>& o) {
        o.clear();
        if (b - a < 1) { const float c = (a + b) / 2 - .5f, f = c - std::floor(c); const int i = (int)std::floor(c); o = {{std::clamp(i, 0, n - 1), 1 - f}, {std::clamp(i + 1, 0, n - 1), f}}; return; }
        for (int i = std::max((int)std::floor(a), 0); i < n && (float)i < b; i++) o.push_back({i, (std::min(b, (float)i + 1) - std::max(a, (float)i)) / (b - a)});
    };
    std::vector<std::vector<std::pair<int, float>>> cols;
    const int xa = std::max((int)std::floor(x0), 0), xb = std::min((int)std::ceil(x0 + W), s.p.w), ya = std::max((int)std::floor(y0), 0), yb = std::min((int)std::ceil(y0 + H), s.p.h);
    for (int x = xa; x < xb; x++) spread(ox + ((float)x - x0) * k, ox + ((float)x + 1 - x0) * k, m.w, cols.emplace_back());
    std::vector<std::pair<int, float>> rows;
    for (int y = ya; y < yb; y++) {
        spread(oy + ((float)y - y0) * k, oy + ((float)y + 1 - y0) * k, m.h, rows);
        for (int x = xa; x < xb; x++) {
            float c[3] = {}, all = 0;
            for (const auto& a : rows) for (const auto& b : cols[(size_t)(x - xa)]) {
                const u32 q = m.rgba[(size_t)a.first * (size_t)m.w + (size_t)b.first]; const float t = a.second * b.second;
                all += t; for (int i = 0; i < 3; i++) c[i] += t * (float)(q >> (i * 8) & 255);
            }
            u32 o = 0xFF000000u;
            for (int i = 0; i < 3 && all > 0; i++) o |= (u32)std::lround(c[i] / all) << (i * 8);
            s.p.px[(size_t)y * (size_t)s.p.w + (size_t)x] = o;
        }
    }
}

void home_scene(Sheet& s, int n, float w, float h) { // 0 single, 1 multi, 2 options, 3 control, 4 medals
    if (const tbmap::Image* m = home_picture(n)) { picture(s, *m, w, h); return; }
    const float y = TOP, m = w / 2;
    if (n < 2) {
        fill(s, w, h, 0x4BBBE0, 0x3D8F2C, 0x8FD45C, 0.5f);
        tree(s, m - 196, y + 22, 1.05f);
        tree(s, m + 98, y + 14, 1.1f);
        if (n == 0) {
            stack(s, m, y + h * 0.5f, 62, 1, 1, 2);
            hd_buddy(s.p, s.X(m - 170), (y + 50) * s.u, 1.0f * s.u, 7);
            hd_buddy(s.p, s.X(m + 34), (y + 50) * s.u, 1.0f * s.u, 0);
        } else
            for (int i = 0; i < 4; i++) hd_buddy(s.p, s.X(m - 204 + i * 94), (y + 56 + (i & 1) * 10) * s.u, 0.9f * s.u, (const int[]){7, 0, 2, 8}[i]);
    } else if (n == 2) {
        fill(s, w, h, 0x5BB4E6, 0x2F5C9C, 0xA8DCF6, 0.52f);
        hd_buddy(s.p, s.X(m - 190), (y + 44) * s.u, 1.05f * s.u, 7);
        s.path("M43 2H57L60 14L70 18L81 11L91 21L84 32L88 42L100 45V59L88 62L84 72L91 83L81 93L70 86L60 90L57 102H43L40 90L30 86L19 93L9 83L16 72L12 62L0 59V45L12 42L16 32L9 21L19 11L30 18L40 14Z "
               "M50 36A16 16 0 1 0 50 68A16 16 0 1 0 50 36Z", m - 8, y + 54, 1.5f, 0xB9BFC7, INK, 5);
    } else if (n == 3) {
        fill(s, w, h, 0xE8887A, 0x7E2C26, 0xFFC0B0, 0.52f);
        hd_buddy(s.p, s.X(m - 74), (y + 22) * s.u, 1.05f * s.u, 7);
        pad(s, m - 100, y + 104, 2.0f, false);
    } else {
        fill(s, w, h, 0x8A6AD0, 0x46308A, 0xCDB8F6, 0.52f);
        s.path("M22 0H50L62 40H40Z M78 0H50L38 40H60Z", m - 75, y + 30, 1.5f, 0xDC2A20, INK, 5);
        s.path("M14 66A36 36 0 1 1 86 66A36 36 0 1 1 14 66Z", m - 75, y + 30, 1.5f, 0xF6C81C, INK, 5);
        s.path("M50 42L57 58H74L60 68L66 86L50 75L34 86L40 68L26 58H43Z", m - 75, y + 30, 1.5f, 0xFFF09A, INK, 4);
    }
}

void team_scene(Sheet& s, int team, float w, float h) { // on a curtain of its colour
    static const u32 dark[9] = {0x173E7C, 0x46260A, 0x2C4C18, 0x33363C, 0x7C3806, 0x7C2A4A, 0x421260, 0x6E1614, 0x7A5E0A};
    static const u32 lit[9] = {0x2A64B4, 0x7C4A1A, 0x4C7E2A, 0x565A64, 0xC05E0C, 0xC85680, 0x6C2A96, 0xAC2C1C, 0xBC9A14};
    vec_rect(s.p, s.X(0), TOP * s.u, w * s.u, h * s.u, 0, dark[team]);
    for (int i = 0; i < 5; i++) vec_rect(s.p, s.X(w * (i + 0.18f) / 5), TOP * s.u, w * 0.64f / 5 * s.u, h * s.u, 0, lit[team]);
    const float k = h / 215;
    hd_buddy(s.p, s.X(w / 2 - 70 * k), (TOP + 24 * k) * s.u, k * s.u, team);
}

void map_scene(Sheet& s, int n, float w, float h) { // the painted ground, other patches for each map
    static const u32 c[5][3] = {{0x7DAB3E, 0x3D8F2C, 0x1D5C22}, {0xE8C878, 0xC8963C, 0x7A5200}, {0xDCEBF4, 0x9CC4DC, 0x44708C}, {0x9AA0A8, 0x6C727C, 0x33363C}, {0xC08C54, 0x8A5A2C, 0x4A2C10}};
    const u32* q = c[n * 7 % 5];
    vec_rect(s.p, s.X(0), TOP * s.u, w * s.u, h * s.u, 0, q[0]);
    const float a = (float)(n * 37 % 60), b = (float)(n * 53 % 70);
    for (const auto& r : {std::pair<float, float>{-40 + a, -30}, {w * 0.62f - b, h * 0.42f}})
        for (int i = 0; i < 2; i++) vec_rect(s.p, s.X(r.first + i * 4), (TOP + r.second + i * 4) * s.u, (w * 0.46f - i * 8) * s.u, (h * 0.62f - i * 8) * s.u, (36 - i * 4) * s.u, i ? q[1] : q[2]);
    stack(s, w * 0.5f, TOP + h * 0.36f, 34, 2, 1, 1);
}

void type_icon(Sheet& s, int n, float x, float y, float size) {
    static const HdIcon k[4] = {HD_BAZOOKA, HD_CRATE, HD_KEY, HD_CARRY};
    if (n == 1) { // the ball with a burning cord
        s.path("M10 60A38 38 0 1 1 86 60A38 38 0 1 1 10 60Z", x, y, size / 100, 0x2A2C32, INK, 5);
        s.path("M56 22L64 8L80 4L92 14", x, y, size / 100, VEC_NONE, 0xB0702A, 7);
        s.path("M92 0L96 9L100 14L93 18L90 26L85 18L78 14L87 9Z", x, y, size / 100, GOLD, INK, 3);
    } else if (n == 3) {
        s.path("M20 4H30V98H20Z", x, y, size / 100, 0xB9BFC7, INK, 5);
        s.path("M30 8H92L76 31L92 54H30Z", x, y, size / 100, 0xDC2A20, INK, 5);
    } else hd_icon(s.p, k[n], s.X(x), y * s.u, size * s.u, 8);
}

void button(Sheet& s, const HdMenuPic& q, float x, float y) { // round (x, y)
    if (q.key.empty() && q.px) {
        const float w = q.n == 252 || q.n == 253 ? 96.f : 64.f;
        vec_image(s.p, q.px, q.pw, q.ph, s.X(x - w / 2), (y - 32) * s.u, w * s.u, 64 * s.u);
        return;
    }
    if (!q.key.empty()) {
        const float w = std::max(52.f, vec_text_width(q.key, 28) + 30);
        vec_rect(s.p, s.X(x - w / 2 - 4), (y - 30) * s.u, (w + 8) * s.u, 60 * s.u, 13 * s.u, INK);
        vec_rect(s.p, s.X(x - w / 2), (y - 26) * s.u, w * s.u, 52 * s.u, 9 * s.u, 0xAEB6C2);
        vec_rect(s.p, s.X(x - w / 2), (y - 26) * s.u, w * s.u, 42 * s.u, 9 * s.u, WHITE);
        vec_text(s.p, q.key, s.X(x - vec_text_width(q.key, 28) / 2), (y + 5) * s.u, 28 * s.u, 0, INK, INK);
        return;
    }
    if (q.n >= 280 && q.n <= 283) { // L1, R1, L2, R2
        vec_rect(s.p, s.X(x - 34), (y - 22) * s.u, 68 * s.u, 44 * s.u, 14 * s.u, INK);
        vec_rect(s.p, s.X(x - 29), (y - 17) * s.u, 58 * s.u, 34 * s.u, 10 * s.u, 0xC9CED6);
        s.text(std::string(q.n & 1 ? "R" : "L") + (q.n < 282 ? "1" : "2"), x, y, 32, 50, INK, 0);
        return;
    }
    if (q.n == 252 || q.n == 253) {
        vec_rect(s.p, s.X(x - 34), (y - 17) * s.u, 68 * s.u, 34 * s.u, 17 * s.u, INK);
        s.path(q.n == 252 ? "M-8 -10L12 0L-8 10Z" : "M-14 -7H14V7H-14Z", x, y, 1, WHITE, VEC_NONE, 0);
        return;
    }
    vec_circle(s.p, s.X(x), y * s.u, 28 * s.u, 0x2A2C32, INK, 5 * s.u);
    if (q.n == 249) s.path("M0 -15L15 11H-15Z", x, y, 1, VEC_NONE, 0x4FD06A, 5);
    else if (q.n == 250) s.path("M-12 -12H12V12H-12Z", x, y, 1, VEC_NONE, 0xF58ABA, 5);
    else if (q.n == 251) vec_circle(s.p, s.X(x), y * s.u, 13 * s.u, VEC_NONE, 0xFF5A4A, 5 * s.u);
    else s.path("M-11 -11L11 11M11 -11L-11 11", x, y, 1, VEC_NONE, 0x7CB8F6, 6);
}

// from each label's place on the CONTROL screen (whatever it says: the words change with the control type) to its button
void pad_lines(Sheet& s) {
    static const float k_lines[][8] = { // the turns and the button
        {486, 371, 510, 395, 565, 395, 565, 395}, {486, 439, 495, 430, 565, 430, 565, 430}, // L2, L1
        {486, 574, 540, 520, 566, 520, 566, 520}, {486, 690, 686, 690, 702, 674, 702, 508}, // the cross of arrows, SELECT
        {982, 371, 958, 395, 850, 395, 850, 395}, {982, 439, 973, 430, 850, 430, 850, 430}, // R2, R1
        {982, 506, 961, 485, 838, 485, 838, 485}, {982, 574, 928, 520, 874, 520, 874, 520}, // triangle, circle
        {982, 641, 849, 641, 833, 625, 833, 560}, {982, 709, 814, 709, 798, 693, 798, 525}, // cross, square
        {982, 776, 750, 776, 734, 760, 734, 508}};                                          // START
    for (const auto& l : k_lines) {
        char d[120];
        snprintf(d, sizeof d, "M%g %gL%g %gL%g %gL%g %g", l[0], l[1], l[2], l[3], l[4], l[5], l[6], l[7]);
        s.path(d, 0, 0, 1, VEC_NONE, INK, 10);
        s.path(d, 0, 0, 1, VEC_NONE, YELLOW, 4);
        vec_circle(s.p, s.X(l[6]), l[7] * s.u, 7 * s.u, YELLOW, INK, 3 * s.u);
    }
}

// ---------------------------------------------------------------- the ground and each screen's plates

void loading_scene(Sheet& s) { // buddies at a pile of crates
    tree(s, 250, 470, 2.0f);
    tree(s, 1000, 450, 2.1f);
    stack(s, 720, 600, 104, 2, 2, 2);
    hd_buddy(s.p, s.X(420), 440 * s.u, 1.75f * s.u, 7);
    hd_buddy(s.p, s.X(790), 460 * s.u, 1.75f * s.u, 0);
}

// the nine lessons, in the game's order: crates and shooting, what crates make, more crates, driving, aiming, fighting hand to
// hand, bases and flags, the binoculars, a team's orders
void lesson_scene(Sheet& s, int n, float w, float h) {
    static const u32 back[9][2] = {{0x5CB8F0, 0x86D2FA}, {0xF7A428, 0xFFC25A}, {0xE85C4C, 0xF88674}, {0x5CB84A, 0x86D272}, {0xF0C030, 0xFFDC68}, {0xF08838, 0xFFAC64}, {0xEE7C9C, 0xFCA4BC}, {0xA06CE0, 0xC096F6}, {0x34B4A4, 0x66D4C4}};
    vec_rect(s.p, s.X(0), TOP * s.u, w * s.u, h * s.u, 0, back[n][0]);
    vec_circle(s.p, s.X(w / 2), (TOP + h * 0.46f) * s.u, h * 0.47f * s.u, back[n][1]);
    const float cx = w / 2, cy = TOP + h / 2;
    auto star = [&](float x, float y, float k, u32 c) { s.path("M0 -30L9 -10H31L14 4L20 26L0 13L-20 26L-14 4L-31 -10H-9Z", x, y, k, c, INK, 9); };
    auto toy = [&](int id, float x, float y, float size) { hd_item(s.p, id, nullptr, 0, s.X(x - size / 2), (y - size / 2) * s.u, size * s.u); };
    auto buddy = [&](float x, float top, float k, int team) { hd_buddy(s.p, s.X(x - 70 * k), top * s.u, k * s.u, team); };
    switch (n) {
    case 0:
        stack(s, cx - 30, cy + 2, 34, 1, 1, 2);
        s.path("M-26 -9H6A20 9 0 0 1 6 9H-26Z", cx + 34, cy - 16, 1, 0xFFD03A); s.path("M-26 -9H6A20 9 0 0 1 6 9H-26Z", cx + 34, cy + 22, 1, 0xFFD03A);
        break;
    case 1:
        stack(s, cx - 38, cy + 2, 30, 1, 1, 1);
        s.path("M-13 -7H1V-17L17 0L1 17V7H-13Z", cx, cy + 4, 0.9f, WHITE);
        toy(3, cx + 40, cy + 2, 50);
        break;
    case 2: stack(s, cx, cy + 3, 29, 2, 2, 2); break;
    case 3: toy(3, cx, cy, 104); break;
    case 4:
        s.path("M0 34C-48 2 -36 -30 -14 -30C-6 -30 0 -24 0 -18C0 -24 6 -30 14 -30C36 -30 48 2 0 34Z", cx, cy + 2, 0.9f, 0xE8362A);
        vec_circle(s.p, s.X(cx), cy * s.u, 45 * s.u, VEC_NONE, INK, 15 * s.u); vec_circle(s.p, s.X(cx), cy * s.u, 45 * s.u, VEC_NONE, WHITE, 7 * s.u);
        s.path("M-4 -57H4V-26H-4Z M-4 26H4V57H-4Z M-57 -4H-26V4H-57Z M26 -4H57V4H26Z", cx, cy, 1, WHITE, INK, 4);
        break;
    case 5:
        buddy(cx - 38, cy - 38, 0.42f, 4); buddy(cx + 38, cy - 38, 0.42f, 2);
        star(cx, cy - 8, 0.8f, 0xFFE24A);
        break;
    case 6:
        s.path("M-4 -52H4V48H-4Z", cx - 30, cy, 1, 0xE8EAEE); s.path("M0 -22C16 -32 28 -12 56 -22V20C28 30 16 10 0 20Z", cx - 26, cy - 26, 1, 0x46B03A);
        buddy(cx + 34, cy - 26, 0.42f, 0);
        break;
    case 7:
        s.path("M-34 -20H-12L-4 -8H4L12 -20H34L48 16A20 20 0 0 1 8 22V10H-8V22A20 20 0 0 1 -48 16Z", cx, cy + 2, 1.05f, 0x4A4E58);
        for (float e : {-1.f, 1.f}) { vec_circle(s.p, s.X(cx + e * 29.5f), (cy + 21) * s.u, 14 * s.u, 0x8FE0FF, INK, 4 * s.u); vec_circle(s.p, s.X(cx + e * 29.5f - 5), (cy + 16) * s.u, 4 * s.u, WHITE); }
        for (float e : {-1.f, 1.f}) for (float f : {-1.f, 1.f}) for (int k = 0; k < 2; k++) {
            char d[80]; snprintf(d, sizeof d, "M%g %gH%gV%g", e * 60, f * 26, e * 60, f * 48);
            snprintf(d, sizeof d, "M%g %gV%gH%g", e * 60, f * 28, f * 50, e * 40);
            s.path(d, cx, cy, 1, VEC_NONE, k ? WHITE : INK, k ? 5.f : 11.f);
        }
        break;
    default: for (const auto& q : {std::array<float, 2>{0, -52}, {-42, -34}, {42, -34}, {0, -14}}) buddy(cx + q[0], cy + q[1], 0.36f, 2);
    }
}

// what a mission's numbers count, in the game's order: the memory card, the own ones lost, bases, enemies, bystanders, things destroyed
void count_scene(Sheet& s, int n, float w, float h) {
    static const u32 back[6][2] = {{0x5CB8F0, 0x86D2FA}, {0x5CB84A, 0x86D272}, {0xF7A428, 0xFFC25A}, {0xA06CE0, 0xC096F6}, {0x34B4A4, 0x66D4C4}, {0xEE7C9C, 0xFCA4BC}};
    vec_rect(s.p, s.X(0), TOP * s.u, w * s.u, h * s.u, 0, back[n][0]);
    vec_circle(s.p, s.X(w / 2), (TOP + h * 0.46f) * s.u, h * 0.47f * s.u, back[n][1]);
    const float cx = w / 2, cy = TOP + h / 2, left = cx - 14; // a number stands at the right, below
    switch (n) {
    case 0:
        s.path("M-30 -44H22L34 -32V44H-30Z", cx, cy, 1, 0xB9BFC7); s.path("M-20 2H24V34H-20Z", cx, cy, 1, 0xF4F6F8, INK, 4);
        s.path("M-12 -18L2 -32L16 -18Z", cx, cy, 1, 0x6C727C, INK, 4);
        break;
    case 1:
        for (const auto& q : {std::array<float, 2>{-22, -18}, {20, -22}, {-4, 20}}) {
            s.path("M0 -4C-14 -8 -20 -26 -4 -27C0 -27 0 -27 4 -27C20 -26 14 -8 0 -4Z M4 0C8 -14 26 -20 27 -4C27 0 27 0 27 4C26 20 8 14 4 0Z M0 4C14 8 20 26 4 27C0 27 0 27 -4 27C-20 26 -14 8 0 4Z M-4 0C-8 14 -26 20 -27 4C-27 0 -27 0 -27 -4C-26 -20 -8 -14 -4 0Z", left + q[0], cy + q[1], 0.92f, 0xE8362A, INK, 4);
            vec_circle(s.p, s.X(left + q[0]), (cy + q[1]) * s.u, 7 * s.u, 0x2A2C32);
        }
        break;
    case 2:
        s.path("M-34 -2H34V40H-34Z", left, cy, 1, 0x3E8CE0); s.path("M-44 2L0 -40L44 2Z", left, cy, 1, 0x2F6CC0);
        s.path("M-10 14H10V40H-10Z", left, cy, 1, 0x1E3A6C, INK, 4);
        s.path("M-4 -40L8 -22L-6 -10L8 6L0 14", left + 16, cy, 1, VEC_NONE, INK, 5);
        break;
    case 3:
        s.path("M-44 34H44V46H-44Z", left, cy, 1, 0x8A5A2C); s.path("M-30 36V-10A30 32 0 0 1 30 -10V36Z", left, cy, 1, 0xB9BFC7);
        s.text("RIP", left, cy + 2, 32, 50, 0x3A3D42, 0);
        break;
    case 4:
        s.path("M-44 34H44V46H-44Z", left, cy, 1, 0x5C9A34); s.path("M-9 -46H9V36H-9Z", left, cy, 1, 0xB56A2E); s.path("M-34 -26H34V-8H-34Z", left, cy, 1, 0xCE8444);
        break;
    default:
        s.path("M-44 34H44V46H-44Z", left, cy, 1, 0x5C9A34); s.path("M-24 36L-17 -6L-8 4L0 -14L9 2L18 -8L24 36Z", left, cy, 1, 0x9A5A2A);
        s.path("M0 8C-12 0 -14 -14 0 -26C14 -14 12 0 0 8Z", left - 32, cy - 12, 0.9f, 0x46B03A, INK, 5); s.path("M0 8C-12 0 -14 -14 0 -26C14 -14 12 0 0 8Z", left + 30, cy - 16, 0.9f, 0x46B03A, INK, 5);
        s.path("M0 8C-12 0 -14 -14 0 -26C14 -14 12 0 0 8Z", left, cy - 24, 0.9f, 0x6CCB4E, INK, 5);
    }
}

} // namespace

// on black: the story's first screens, a mission's words, the loading pictures, the memory card's questions
bool hd_menu_dark(const HdMenu& m) {
    return m.state == HOME || m.state == GAME_SELECT || m.state == TEAM_EDIT || m.state == HD_LOADING || m.state == HD_CARD || (m.state == HD_BRIEFING && m.win[1] < 80);
}

namespace {
void ground(VecPic& p, int w, int h, const HdMenu& m, float u, float ox) {
    static VecPic s;
    static int state = -99, task = -1;
    static float win = -1; // the window's top: GET READY's is lower
    if (s.w != w || s.h != h || state != m.state || win != m.win[1] || task != m.task) {
        state = m.state;
        win = m.win[1];
        task = m.task;
        s.size(w, h);
        if (hd_menu_dark(m)) { // a window hardly lighter
            Sheet c{s, u, ox};
            auto window = [&](float x, float y, float bw, float bh) {
                vec_rect(s, ox + x * u, y * u, bw * u, bh * u, 26 * u, 0x34383D);
                vec_rect(s, ox + (x + 3) * u, (y + 3) * u, (bw - 6) * u, (bh - 6) * u, 23 * u, 0x121417);
            };
            vec_rect(s, 0, 0, (float)w, (float)h, 0, 0x000000);
            if (m.state == HD_BRIEFING) window(m.win[0] * SX - 20, m.win[1] * SY - 22, m.win[2] * SX + 40, m.win[3] * SY + 44);
            else if (m.state == HD_LOADING && m.task < 0) loading_scene(c);
            p = s;
            return;
        }
        vec_rect(s, 0, 0, (float)w, (float)h, 0, 0x7DAB3E);
        const float right = w / u;
        const struct { float x, y, w, h; } patch[] = {{-60, -60, 560, 420}, {right - 500, 620, 620, 560}, {right - 680, -80, 420, 250}, {-80, 800, 470, 380}};
        for (const auto& q : patch) hd_plate(s, q.x * u, q.y * u, q.w * u, q.h * u, 70 * u, u, PLATE_GRASS);
        Sheet c{s, u, ox};
        auto box = [&](float x, float y, float bw, float bh) { c.plate(x * SX, y * SY, bw * SX, bh * SY, 26, PLATE_NIGHT, 0.93f); };
        if (m.state == BATTLE_SELECT) {
            box(384, 44, 232, 180);
            for (int i = 1; i < 6; i++) vec_rect(s, c.X(400 * SX), (44 + i * 29.6f) * SY * u, 200 * SX * u, 3 * u, 0, 0x2F7A45);
        }        else if (m.state == OPTIONS) box(166, 12, 460, 200);
        else if (m.state == CONTROL) box(105, 57, 527, 172);
        else if (m.state < 0) box(16, 24, 608, 208);
        else if (m.state == HD_BRIEFING) c.plate(m.win[0] * SX - 20, m.win[1] * SY - 22, m.win[2] * SX + 40, m.win[3] * SY + 44, 26, PLATE_NIGHT, 0.95f);
    }
    p = s;
}

const char* const ARROW_LEFT = "M-24 0L18 -32V32Z";
const char* const ARROW_RIGHT = "M24 0L-18 -32V32Z";

void arrow(Sheet& s, bool right, float x, float y, bool chosen) {
    const char* d = right ? ARROW_RIGHT : ARROW_LEFT;
    if (!chosen) { s.path(d, x, y, 1, GOLD, INK, 7); return; }
    s.path(d, x, y, 1, VEC_NONE, INK, 22);
    s.path(d, x, y, 1, 0xFFEC8A, 0xE0281E, 12);
}

const float PROMPT_X = 116, PROMPT_ROOM = 184; // the buttons and their words at the left: a column clear of every panel
bool prompt(float middle, float y) { return middle < 100 && y >= 50; }

void picture(Sheet& s, const HdMenuPic& q, const HdMenu& m) {
    const float x = q.x * SX, w = q.w * SX;
    float y = q.y * SY, h = q.h * SY, mx = x + w / 2, my = y + h / 2;
    if (q.n >= 254 && q.n < 258 && m.state != HD_PARK) { // an arrow is level with its row's words: the nearest, the buttons' at the left are none
        float near = 7;
        for (const HdMenuText& t : m.texts) {
            const float at = t.y + t.h / 2, d = std::fabs(at - q.y - q.h / 2);
            if (d < near && !prompt(t.x + t.w / 2, t.y)) { near = d; my = at * SY; }
        }
        if (m.state == OPTIONS) mx = std::max(mx, 166 * SX + 44); // the longest word's stays on the panel
    }
    if (((q.n >= 246 && q.n < 254) || q.n == 278 || q.n == 279) && m.state != HD_PARK && prompt(q.x + q.w / 2, q.y)) mx = s.side + PROMPT_X;
    if (m.state == TEAM_SELECT && q.n >= 47 && q.n < 56) y += CARD_DOWN, h -= CARD_DOWN;
    const char* t = q.name.empty() ? word(q.n, m.lang) : q.name.c_str();
    const std::string key = q.name + std::to_string(q.n) + "/" + std::to_string(m.lang) + "/" + std::to_string((int)w) + "x" + std::to_string((int)h);
    if (q.n >= 0 && q.n < 10) {
        const bool dim = q.n >= 5;
        t = word(q.n % 5, m.lang);
        if (dim) s.plate(x - 13, y - 13, w + 26, h + 26, 38, PLATE_NIGHT);
        stamp(s, key, x, y, w, h, [&](Sheet& b) { card(b, w, h, [&](Sheet& c) { home_scene(c, q.n % 5, w, h); }, t ? t : "", t && lines_of(t).size() > 1 ? 48 : 64, dim); });
    } else if (q.n >= 10 && q.n < 14) { // the battle's kind: always in the largest one's box, 128 x 32
        const float bw = 148 * SX, bh = 32 * SY, cx = m.state == BATTLE_SELECT ? 248 * SX : mx; // over the map's card
        stamp(s, key, cx - bw / 2, y, bw, bh, [&](Sheet& b) {
            b.plate(0, TOP, bw, bh - 8, 24, PLATE_NIGHT);
            type_icon(b, q.n - 10, 18, TOP + 28, 70);
            if (t) b.words(t, (bw + 74) / 2, TOP + bh / 2 - 4, 46, bw - 112);
        });
    } else if (q.n == 14) { if (t) s.text(t, mx, my, 92, w, YELLOW); }
    else if (q.n >= 15 && q.n < 35) {
        if (!t) { if (q.px) vec_image(s.p, q.px, q.pw, q.ph, s.X(x), y * s.u, w * s.u, h * s.u); return; }
        stamp(s, key, x, y, w, h, [&](Sheet& b) { card(b, w, h, [&](Sheet& c) { map_scene(c, q.n - 15, w, h); }, t, 50, false); });
    } else if (q.n >= 35 && q.n < 39) s.text(std::string(1, (char)('1' + q.n - 35)), x + 14 * SX, my, 92, w, YELLOW);
    else if (q.n == 43) stamp(s, key, x, y, w, h, [&](Sheet& b) { pad(b, w * 0.14f, TOP + h * 0.13f, w * 0.72f / 100, true); });
    else if (q.n >= 47 && q.n < 56) stamp(s, key, x, y, w, h, [&](Sheet& b) { card(b, w, h, [&](Sheet& c) { team_scene(c, q.n - 47, w, h); }, "", 0, false); });
    else if (q.n >= 266 && q.n < 275) stamp(s, key, x, y, w, h, [&](Sheet& b) { card(b, w, h, [&](Sheet& c) { team_scene(c, q.n - 266, w, h); }, "", 0, false); });
    else if (q.n == 56) { // what each weight of crates makes: 1, 2, 2 up, 4, 4 up, 8
        static const int k[6][3] = {{1, 1, 1}, {2, 1, 1}, {1, 1, 2}, {2, 2, 1}, {2, 1, 2}, {2, 2, 2}};
        stamp(s, key, x, y, w, h, [&](Sheet& b) { for (int i = 0; i < 6; i++) stack(b, w / 2, TOP + (i + 0.5f) * h / 6, 34, k[i][0], k[i][1], k[i][2]); });
    } else if (q.n >= 57 && q.n < 238) {
        const float side = std::min({w, h, 100.f});
        if (q.toy >= 0 && hd_item(s.p, q.toy, q.sprite, q.crc, s.X(mx - side / 2), (my - side / 2) * s.u, side * s.u)) return;
        if (q.px) vec_image(s.p, q.px, q.pw, q.ph, s.X(mx - side / 2), (my - side / 2) * s.u, side * s.u, side * s.u);
    } else if (q.n >= 238 && q.n < 246) { // the screen's name
        if (t) stamp(s, key, s.side + 32, 56, 236, 112, [&](Sheet& b) { b.plate(0, TOP, 236, lines_of(t).size() > 1 ? 112.f : 92.f, 26, PLATE_RED); b.words(t, 118, TOP + (lines_of(t).size() > 1 ? 56 : 46), lines_of(t).size() > 1 ? 48 : 56, 204); });
    } else if (q.n >= 320 && q.n < 360) { // a lesson of the training, from 330 on one that is not chosen; what is counted, from 350 on the chosen one
        const float cw = 152, ch = 126;
        const bool dim = q.n >= 330 && q.n < 340, chosen = q.n < 330 || q.n >= 350;
        if (chosen) s.plate(mx - cw / 2 - 15, my - ch / 2 - 15, cw + 30, ch + 30, 36, PLATE_GOLD);
        stamp(s, "tile" + std::to_string(q.n < 350 ? q.n : q.n - 10), mx - cw / 2, my - ch / 2, cw, ch, [&](Sheet& b) {
            card(b, cw, ch, [&](Sheet& c) { if (q.n < 340) lesson_scene(c, q.n % 10, cw, ch); else count_scene(c, q.n % 10, cw, ch); }, "", 0, false);
            if (dim) for (u32& o : b.p.px) { const u32 a = o >> 24; o = a << 24 | ((o >> 16 & 255) * 60 / 100 + 34 * a / 1000) << 16 | ((o >> 8 & 255) * 56 / 100) << 8 | (o & 255) * 56 / 100; }
        });
    } else if (q.n >= 300 && q.n < 308) { // a medal
        const float side = std::min(w, h);
        hd_medal(s.p, q.n - 300, s.X(mx - side / 2), (my - side / 2) * s.u, side * s.u);
    } else if ((q.n >= 246 && q.n < 254) || q.n == 280 || q.n == 281) button(s, q, mx, my);
    else if (q.n >= 254 && q.n < 258) arrow(s, q.n & 1, mx, my, q.n >= 256);
    else if (q.n == 275 || q.n == 276)
        s.path("M0 -30L9 -10H31L14 4L20 26L0 13L-20 26L-14 4L-31 -10H-9Z", mx, my, 1, q.n == 276 ? 0xF7DC00 : 0x33503A, INK, 6);
    else if (q.n == 278 || q.n == 279) s.path(q.n == 278 ? "M0 -22L30 16H-30Z" : "M0 22L30 -16H-30Z", mx, my, 1, GOLD, INK, 7);
    else if (q.n >= 258 && q.n < 266) {} // the gold frame's pieces: HdMenu::sel
    else if (q.px) vec_image(s.p, q.px, q.pw, q.ph, s.X(x), y * s.u, w * s.u, h * s.u);
}

// TEAM EDIT's name: a box that stays where it is whatever is written, the last letter marked, and beside it the arrows of
// the keys that change that letter
void team_name(Sheet& s, const HdMenuText& t) {
    const float mx = t.x * SX, my = (t.y + t.h / 2) * SY, w = 510, room = w - 70, size = 54;
    s.plate(mx - w / 2, my - 44, w, 88, 26, PLATE_NIGHT);
    s.text(t.s, mx, my, size, room);
    const bool chosen = t.typed & HD_NAME_CHOSEN;
    arrow(s, false, mx - w / 2 - 50, my, chosen);
    arrow(s, true, mx + w / 2 + 50, my, chosen);
    if (!(t.typed & HD_NAME_MARK)) return;
    const float all = vec_text_width(t.s, size), k = std::min(1.f, room / std::max(1.f, all));
    const float last = std::max(20.f, vec_text_width(t.s.substr(t.s.empty() ? 0 : t.s.size() - 1), size) * k), x = mx + (t.s.empty() ? last : all * k) / 2 - last;
    vec_rect(s.p, s.X(x - 3), (my + 26) * s.u, (last + 6) * s.u, 12 * s.u, 4 * s.u, INK);
    vec_rect(s.p, s.X(x), (my + 29) * s.u, last * s.u, 6 * s.u, 2 * s.u, YELLOW);
}

// GAME SELECT: the saved game with its team's picture and NEW GAME, or below what can be done with the one chosen (in the
// game's smaller letters), each on a plate of its own
const float SAVE_WIDE = 690, SAVE_ROW = 16; // a game's plate; the height of its letters, in the game's pixels
float save_wide(const HdMenuText& t) { return t.h < SAVE_ROW ? 420 : SAVE_WIDE; }
void save_plates(Sheet& s, const HdMenu& m) {
    for (const HdMenuText& t : m.texts) {
        if (prompt(t.x + t.w / 2, t.y)) continue;
        const float my = (t.y + t.h / 2) * SY, w = save_wide(t), x = 720 - w / 2;
        float h = t.h < SAVE_ROW ? 62 : 110, rim = t.h < SAVE_ROW ? 7 : 13;
        for (const HdMenuPic& q : m.pics)
            if (q.n >= 266 && q.n < 275 && q.y < t.y && t.y < q.y + q.h) h = q.h * SY + 44;
        if (t.selected) s.plate(x - rim, my - h / 2 - rim, w + 2 * rim, h + 2 * rim, 26 + rim, PLATE_GOLD);
        s.plate(x, my - h / 2, w, h, 26, PLATE_NIGHT);
    }
}

// a line of the screen's text: in the game's place, but as large and as wide as this drawing has room for
void line(Sheet& s, const HdMenuText& t, int state, float win_x) {
    if (t.typed) { team_name(s, t); return; }
    const float left = t.x * SX, right = (t.x + t.w) * SX, middle = t.x + t.w / 2;
    float mx = middle * SX, my = (t.y + t.h / 2) * SY, size = std::clamp(t.h * SY * 1.35f, 34.f, 64.f), room = std::max(t.w * SX * 1.1f, 60.f);
    int align = t.align;
    float edge = align < 0 ? left : right;
    if (state != HD_PARK && state != HD_BRIEFING && prompt(middle, t.y)) mx = s.side + PROMPT_X, room = PROMPT_ROOM, size = 38, align = 0;
    else if (state == CONTROL && t.y > 78 && t.y < 190) { // the pad's labels, all of one size
        align = middle < 320 ? 1 : -1;
        edge = align > 0 ? 476 : 992;
        room = align > 0 ? 220 : 410;
        size = 36;
    } else if (state == CONTROL) size = std::min(size, 50.f), room = 500;
    else if (state == OPTIONS) size = std::min(size, 54.f), room = middle > 440 ? 390 : 470;
    else if ((state == TEAM_SELECT || state == BATTLE_SELECT) && t.y > 215 && std::fabs(middle - 320) < 4) { // online: what to do now
        size = 42, room = 900, mx = 720, align = 0;
        const float w = std::min(room, vec_text_width(t.s, size)) + 56;
        s.plate(mx - w / 2, my - 31, w, 62, 22, PLATE_NIGHT);
    } else if (state == TEAM_SELECT) size = 38, room = 330, my -= 9;
    else if (state == HD_BRIEFING) size = HD_BRIEFING_SIZE, room = t.scroll ? HD_BRIEFING_WIDE + 10 : 2 * (win_x * SX - 32 - mx);
    else if (state == HD_PARK && t.y > 225) room = std::min(room, 290.f); // the row of buttons
    else if (state == GAME_SELECT) size = t.h < SAVE_ROW ? 46.f : 60.f, room = align ? SAVE_WIDE / 2 + 720 - 40 - left : save_wide(t) - 60;
    else if (state == TEAM_EDIT) { // what is wrong with the name
        size = 54, room = 440;
        const float w = std::max(396.f, std::min(room, vec_text_width(t.s, size)) + 70);
        s.plate(mx - w / 2, my - 44, w, 88, 26, PLATE_NIGHT);
    } else if (state == BATTLE_SELECT) {
        const bool heading = t.colour != WHITE, toys = middle > 400;
        size = heading ? 36.f : 46.f;
        room = toys ? 350.f : 320.f;
        if (!heading) s.plate(mx - room / 2 - 14, my - 33, room + 28, 66, 22, PLATE_NIGHT);
    }
    const float tw = std::min(room, vec_text_width(t.s, size));
    if (align) mx = align < 0 ? edge + tw / 2 : edge - tw / 2;
    s.text(t.s, mx, my, size, room, t.selected ? YELLOW : t.colour);
}

// the memory card's question on a plate, its lines as the game breaks them, and under it the answers, each on its own;
// the lot in the middle of the window
void card_question(Sheet& s, const HdMenu& m) {
    const float line = 1.2f, pad = 44, gap = 44, step = 96; // the game's lines, in ours; the answers' distance
    float size = 48, most = 0, y0 = 1e9f, y1 = 0;
    int answers = 0;
    for (const HdMenuText& t : m.texts) {
        if (t.choice) { answers++; continue; }
        most = std::max(most, vec_text_width(t.s, size));
        y0 = std::min(y0, t.y);
        y1 = std::max(y1, t.y + t.h);
    }
    const float words = std::max(0.f, y1 - y0) * SY * line, below = answers ? gap + (float)answers * step : 0;
    size *= std::min(1.f, 1200 / std::max(1.f, most));
    const float k = std::min(1.f, 1000 / (words + 2 * pad + below)), w = std::max(700.f, std::min(most, 1200.f) + 2 * pad); // one too long is drawn smaller
    const float top = 540 - (words + 2 * pad + below) * k / 2;
    float y = top + (words + 2 * pad + gap + step / 2) * k;
    if (words > 0) s.plate(720 - w / 2, top, w, (words + 2 * pad) * k, 26, PLATE_NIGHT);
    for (const HdMenuText& t : m.texts) {
        if (!t.choice) { s.text(t.s, 720, top + (pad + (t.y + t.h / 2 - y0) * SY * line) * k, size * k, 1200, t.colour); continue; }
        const float h = 74 * k;
        if (t.selected) s.plate(720 - 210 - 9, y - h / 2 - 9, 420 + 18, h + 18, 35, PLATE_GOLD);
        s.plate(720 - 210, y - h / 2, 420, h, 26, PLATE_NIGHT);
        s.text(t.s, 720, y, 50 * k, 370, t.selected ? YELLOW : t.colour);
        y += step * k;
    }
}

// a mission's tasks on a plate, each in as many lines as it takes; the extra ones smaller and set in, as in the game's picture
void tasks(Sheet& s, const char* all, float top, float bottom) {
    struct Row { std::string s; bool extra, first; };
    const float wide = 1060;
    std::vector<Row> rows;
    float size = 62, high = 0;
    auto step = [&](const Row& r) { return size * (r.extra ? 0.8f : 1) * 1.12f; };
    auto gap = [&](size_t i) { return i && rows[i].first ? size * 0.5f : 0; };
    for (;; size *= 0.95f) {
        rows.clear();
        for (std::string t : lines_of(all)) {
            const bool extra = t[0] == '-';
            if (extra) t.erase(0, 1);
            const float room = wide - (extra ? 60 : 0), z = size * (extra ? 0.8f : 1);
            std::string l;
            bool first = true;
            for (size_t a = 0, b; a < t.size(); a = b + 1) {
                b = std::min(t.find(' ', a), t.size());
                const std::string w = t.substr(a, b - a);
                if (!l.empty() && vec_text_width(l + " " + w, z) > room) { rows.push_back({l, extra, first}); first = false; l.clear(); }
                l += (l.empty() ? "" : " ") + w;
            }
            rows.push_back({l, extra, first});
        }
        high = 0;
        for (size_t i = 0; i < rows.size(); i++) high += gap(i) + step(rows[i]);
        if (high <= bottom - top - 80 || size < 20) break;
    }
    float most = 0; // the longest line: the lot is in the middle by it
    for (const Row& r : rows) most = std::max(most, (r.extra ? 60 : 0) + vec_text_width(r.s, r.extra ? size * 0.8f : size));
    const float left = 720 - (most - size * 0.6f) / 2, tall = std::max(high + 100, 240.f);
    s.plate(720 - 640, (top + bottom - tall) / 2, 1280, tall, 34, PLATE_NIGHT, 0.95f);
    float y = (top + bottom - high) / 2;
    for (size_t i = 0; i < rows.size(); i++) {
        const Row& r = rows[i];
        const float z = size * (r.extra ? 0.8f : 1), x = left + (r.extra ? 60 : 0), my = y + gap(i) + step(r) / 2;
        if (r.first) {
            const float k = z * 0.3f, bx = s.X(x - z * 0.62f), by = my * s.u;
            vec_circle(s.p, bx, by, (k + 9) * s.u, INK);
            vec_circle(s.p, bx, by, (k + 5) * s.u, GOLD);
            vec_circle(s.p, bx, by, k * s.u, r.extra ? 0x1C8C9A : 0xD8202A);
        }
        s.text(r.s, x + 14 + vec_text_width(r.s, z) / 2, my, z, wide, r.extra ? 0xD5E6C8 : WHITE);
        y += gap(i) + step(r);
    }
}

} // namespace

float hd_button(VecPic& p, float u, const HdMenuPic& q, float x, float y) {
    if (q.h > 0) { Sheet s{p, u, 0}; button(s, q, x / u, y / u); }
    return (!q.key.empty() ? std::max(52.f, vec_text_width(q.key, 28) + 30) + 8 : q.px ? (q.n == 252 || q.n == 253 ? 96.f : 64.f) : 68.f) * u;
}

void hd_menu(VecPic& p, int w, int h, const HdMenu& m) {
    const float u = std::min(h / 1080.f, w / 1440.f), ox = (w - 1440 * u) / 2;
    if (u != s_stamp_u) { s_stamps.clear(); s_stamp_u = u; }
    if (m.state == HD_PARK) p.size(w, h); // the game's scene shows through
    else ground(p, w, h, m, u, ox);
    Sheet s{p, u, ox, m.state >= 0 && m.state < HD_BRIEFING ? -ox / u : 0};
    if (m.state == HD_CARD) { card_question(s, m); return; }
    const float down = m.state == TEAM_SELECT ? CARD_DOWN : 0;
    // the arrows' red outline goes under the arrow, whichever the game draws first
    if (m.sel[2] > 0) s.plate(m.sel[0] * SX - 16, m.sel[1] * SY - 14 + down, m.sel[2] * SX + 32, m.sel[3] * SY + 28 - down, 40, PLATE_GOLD);
    if (m.state == GAME_SELECT) save_plates(s, m);
    const bool ask = m.ask[2] > 0;
    const size_t pics = ask ? m.ask_pics : m.pics.size(), texts = ask ? m.ask_texts : m.texts.size();
    if (m.state != HD_LOADING) for (size_t i = 0; i < pics; i++) if (m.pics[i].n < 256 || m.pics[i].n > 257) picture(s, m.pics[i], m);
    for (size_t i = 0; i < pics; i++) if (m.pics[i].n == 256 || m.pics[i].n == 257) picture(s, m.pics[i], m);
    for (const HdMenuBar& b : m.bars) {
        const float x = b.x * SX, y = b.y * SY + b.h * SY / 2 - 20, bw = b.w * SX;
        vec_rect(p, s.X(x - 5), (y - 5) * u, (bw + 10) * u, 50 * u, 14 * u, INK);
        vec_rect(p, s.X(x), y * u, bw * u, 40 * u, 10 * u, 0x2C3A30);
        if (b.value > 0.02f) {
            vec_rect(p, s.X(x), y * u, bw * std::min(b.value, 1.f) * u, 40 * u, 10 * u, GOLD);
            vec_rect(p, s.X(x + 8), (y + 6) * u, std::max(0.f, bw * std::min(b.value, 1.f) - 16) * u, 6 * u, 3 * u, 0xFFEC8A);
        }
    }
    if (m.state == CONTROL) pad_lines(s);
    const char* title = word(m.title, m.lang);
    if (m.state == HD_BRIEFING) {
        const float x = m.win[0] * SX, y = m.win[1] * SY, ww = m.win[2] * SX, wh = m.win[3] * SY;
        if (title) {
            std::string one = title;
            std::replace(one.begin(), one.end(), '\n', ' ');
            s.text(one, x + ww / 2, std::max(66.f, y / 2 + 8), 116, ww - 40, YELLOW);
        }
        // the words on a sheet of the window's size: what scrolls out is cut
        static VecPic cut;
        const int top = (int)std::lround(y * u);
        cut.size(w, (int)std::ceil(wh * u));
        Sheet c{cut, u, ox};
        for (HdMenuText t : m.texts)
            if (t.scroll && t.y + t.h > m.win[1] - 4 && t.y < m.win[1] + m.win[3] + 4) {
                // a line is drawn once and laid down where it has scrolled to
                const float lx = t.x * SX + 16, ly = (t.y - m.win[1]) * SY, lw = t.w * SX, lh = t.h * SY;
                t.y = TOP / SY;
                t.x = 0;
                stamp(c, "line/" + t.s + (t.selected ? "*" : "") + std::to_string(t.align) + "/" + std::to_string((int)lw) + "/" + std::to_string(t.colour), lx, ly, lw, lh,
                      [&](Sheet& b) { line(b, t, m.state, m.win[0]); });
            }
        vec_paste(p, cut, 0, top);
    } else if (m.state == HD_LOADING && m.task >= 0) {
        if (title) s.words(vec_text_width(title, 128) > 1240 ? hd_two_lines(title) : title, 720, 150, 128, 1240, YELLOW);
        tasks(s, k_tasks[m.task][m.lang > 0 && m.lang < 3 ? m.lang : 0], 300, 900);
        if (!m.pics.empty()) { // ready: the button that goes on
            const char* t = word(1101, m.lang);
            const float tw = vec_text_width(t, 58), bw = hd_button(p, 1, m.pics[0], 0, 0), x = 720 - (bw + 18 + tw) / 2;
            s.plate(x - 34, 938, bw + 18 + tw + 68, 100, 30, PLATE_GOLD);
            button(s, m.pics[0], x + bw / 2, 988);
            s.text(t, x + bw + 18 + tw / 2, 988, 58, tw + 1);
        }
    } else if (m.state == HD_LOADING) {
        if (title) s.words(title, 720, 150, 170, 1200, YELLOW);
        if (!m.name.empty()) s.words(m.name, 720, 330, 84, 1200);
    }
    for (size_t i = 0; i < texts; i++) if (!m.texts[i].scroll) line(s, m.texts[i], m.state, m.win[0]);
    if (!ask) return;
    s.plate(m.ask[0] * SX, m.ask[1] * SY, m.ask[2] * SX, m.ask[3] * SY, 26, PLATE_NIGHT);
    for (size_t i = pics; i < m.pics.size(); i++) {
        const HdMenuPic& q = m.pics[i];
        button(s, q, (q.x + q.w / 2) * SX, (q.y + q.h / 2) * SY);
    }
    for (size_t i = texts; i < m.texts.size(); i++) {
        const HdMenuText& t = m.texts[i];
        s.text(t.s, (t.x + t.w / 2) * SX, (t.y + t.h / 2) * SY, i == texts ? 60 : 42, i < texts + 2 ? m.ask[2] * SX - 60 : 280, t.colour);
    }
}
