// hd_sky.cpp - the HD look of the story map: what its islands float in. The game has a grid of shaded cells there, fixed on
// the screen; here a morning sky with round clouds in it, and a sea of clouds below the horizon. All of it is infinitely far:
// it turns with the game's camera and is placed by it alone (HdView, read when the sky's drawing begins).
#include "hd_paint.h"
#include "hd_world.h"
#include <algorithm>
#include <cmath>
#include <iterator>

using namespace hdp;
namespace {
const double TURN = 2 * std::acos(-1.0);
const int STEPS = 40; // of a circle

struct Dir { double x, y, z; }; // y up
struct Sky {
    const HdView& cam;
    double box[4], back[3][3]; // from the screen to a direction
    std::vector<HdBackVertex> out;

    bool see(const Dir& d, HdBackVertex& v, const Rgb& c) const {
        double p[3];
        for (int r = 0; r < 3; r++) p[r] = cam.m[r][0] * d.x - cam.m[r][1] * d.y + cam.m[r][2] * d.z;
        if (p[2] * 4096 < 0.05) return false; // the matrix is in 4096ths
        v = {(float)(p[0] / p[2]), (float)(p[1] / p[2]), 1, 0, 0, {(u8)c.r, (u8)c.g, (u8)c.b}, -1};
        return true;
    }
    void turn_back() { // the inverse of the camera's turn
        double m[3][3];
        for (int r = 0; r < 3; r++) for (int c = 0; c < 3; c++) m[r][c] = cam.m[r][c] * (c == 1 ? -1 : 1);
        const double det = m[0][0] * (m[1][1] * m[2][2] - m[1][2] * m[2][1]) - m[0][1] * (m[1][0] * m[2][2] - m[1][2] * m[2][0]) + m[0][2] * (m[1][0] * m[2][1] - m[1][1] * m[2][0]);
        for (int r = 0; r < 3; r++) for (int c = 0; c < 3; c++) {
            const int a = (c + 1) % 3, b = (c + 2) % 3, d = (r + 1) % 3, e = (r + 2) % 3;
            back[r][c] = (m[a][d] * m[b][e] - m[a][e] * m[b][d]) / (std::fabs(det) < 1e-12 ? 1 : det);
        }
    }
    double up_at(double x, double y) const { // how high the sky seen there is: 0 the horizon
        double d[3];
        for (int r = 0; r < 3; r++) d[r] = back[r][0] * x + back[r][1] * y + back[r][2];
        return d[1] / std::max(1e-9, std::hypot(d[0], d[2]));
    }
    // a round of radius `r` and centre (x, y) about the direction `at`; `down`: the upper half of it, and straight on down that far
    void round(double at, double up, double x, double y, double r, const Rgb& c, double down = 0) {
        const double s = std::sin(at), k = std::cos(at);
        auto dir = [&](double u, double v) { return Dir{s + k * (x + u), up + y + v, k - s * (x + u)}; };
        HdBackVertex mid, was, now;
        if (!see(dir(0, 0), mid, c) || mid.x < box[0] - (box[2] - box[0]) || mid.x > box[2] + (box[2] - box[0])) return;
        const int n = down > 0 ? STEPS / 2 : STEPS;
        for (int i = 0; i <= n; i++, was = now) {
            const double a = TURN * i / STEPS;
            if (!see(dir(r * std::cos(a), r * std::sin(a)), now, c)) return;
            if (i) for (const HdBackVertex& v : {mid, was, now}) out.push_back(v);
        }
        if (down <= 0) return;
        HdBackVertex q[4];
        if (see(dir(-r, 0), q[0], c) && see(dir(r, 0), q[1], c) && see(dir(-r, -down), q[2], c) && see(dir(r, -down), q[3], c)) for (int i : {0, 1, 2, 2, 1, 3}) out.push_back(q[i]);
    }
};

const struct { double up; Rgb c; } SHADES[] = {{-0.02, {255, 244, 220}}, {0.03, {226, 243, 240}}, {0.08, {150, 220, 248}}, {0.16, {84, 188, 244}}, {0.4, {44, 146, 226}}};
Rgb shade(double up) {
    if (up <= SHADES[0].up) return SHADES[0].c;
    for (size_t k = 1; k < std::size(SHADES); k++) if (up < SHADES[k].up) return mix(SHADES[k - 1].c, SHADES[k].c, (float)((up - SHADES[k - 1].up) / (SHADES[k].up - SHADES[k - 1].up)));
    return std::end(SHADES)[-1].c;
}
struct Puff { double x, y, r; };
const Puff CLOUDS[3][5] = { // of a width of 2, flat below
    {{-0.72, 0.20, 0.20}, {-0.36, 0.34, 0.34}, {0.10, 0.46, 0.46}, {0.52, 0.28, 0.28}, {0.82, 0.16, 0.16}},
    {{-0.80, 0.16, 0.16}, {-0.46, 0.30, 0.30}, {-0.04, 0.32, 0.32}, {0.36, 0.42, 0.42}, {0.78, 0.20, 0.20}},
    {{-0.74, 0.17, 0.17}, {-0.40, 0.24, 0.24}, {0.00, 0.36, 0.36}, {0.40, 0.24, 0.24}, {0.74, 0.17, 0.17}},
};
} // namespace

void hd_sky_draw(const HdView& cam, float ox, float oy, const GpuDrawState& st) {
    static std::vector<HdBackVertex> kept;
    Sky sky{cam, {st.clip_x1 - ox, st.clip_y1 - oy, st.clip_x2 + 1 - ox, st.clip_y2 + 1 - oy}, {}, std::move(kept)};
    sky.out.clear();
    sky.turn_back();
    // the light
    const int ACROSS = 8, DOWN = 24;
    for (int j = 0; j < DOWN; j++) for (int i = 0; i < ACROSS; i++) {
        HdBackVertex q[4];
        for (int k = 0; k < 4; k++) {
            const double x = sky.box[0] + (sky.box[2] - sky.box[0]) * (i + (k & 1)) / ACROSS, y = sky.box[1] + (sky.box[3] - sky.box[1]) * (j + (k >> 1)) / DOWN;
            const Rgb c = shade(sky.up_at(x, y));
            q[k] = {(float)x, (float)y, 1, 0, 0, {(u8)c.r, (u8)c.g, (u8)c.b}, -1};
        }
        for (int k : {0, 1, 2, 2, 1, 3}) sky.out.push_back(q[k]);
    }
    // the clouds in it: a line, the shade below, the light body
    for (int n = 0; n < 14; n++) {
        const double at = TURN * (n + 0.35 * (dice(n, 3) % 100) / 100) / 14, up = 0.03 + 0.05 * (dice(n, 7) % 100) / 100, size = 0.075 + 0.05 * (dice(n, 11) % 100) / 100;
        const auto& cloud = CLOUDS[n % 3];
        const struct { double grow, down; Rgb c; } LAYERS[] = {{0.045, 0, {112, 178, 224}}, {0, 0, {214, 234, 250}}, {-0.05, -0.07, {255, 255, 255}}};
        for (const auto& l : LAYERS) for (const Puff& p : cloud) sky.round(at, up, p.x * size, (p.y - l.down * 0.6) * size, std::max(0.02, p.r + l.grow) * size, l.c);
    }
    // the sea of clouds: rows of round tops, each before the one above it
    static const struct { double down, size; Rgb line, body, light; } ROWS[] = {
        {0.015, 0.050, {238, 190, 196}, {255, 226, 220}, {255, 238, 230}}, {0.060, 0.064, {232, 178, 196}, {255, 216, 222}, {255, 230, 232}},
        {0.120, 0.084, {216, 170, 206}, {252, 214, 232}, {255, 230, 242}}, {0.200, 0.110, {188, 168, 218}, {238, 218, 246}, {250, 236, 253}},
        {0.310, 0.145, {158, 172, 226}, {224, 226, 252}, {241, 242, 255}}, {0.460, 0.190, {134, 178, 230}, {214, 234, 253}, {236, 246, 255}},
        {0.670, 0.250, {120, 184, 232}, {208, 238, 254}, {234, 248, 255}}, {0.970, 0.330, {112, 186, 232}, {204, 240, 254}, {232, 250, 255}},
        {1.420, 0.450, {112, 186, 232}, {204, 240, 254}, {232, 250, 255}},
    };
    for (size_t j = 0; j < std::size(ROWS); j++) {
        const auto& row = ROWS[j];
        const int n = (int)std::lround(TURN / (row.size * 1.5));
        for (int part = 0; part < 3; part++) for (int i = 0; i < n; i++) {
            const double at = TURN * (i + (j & 1) * 0.5) / n, r = row.size * (0.86 + 0.34 * (dice(i, (int)j) % 100) / 100), w = row.size * 0.07;
            sky.round(at, -row.down - row.size, 0, 0, part == 0 ? r : part == 1 ? r - w : r - 3.2 * w, part == 0 ? row.line : part == 1 ? row.body : row.light, row.size * 2.4);
        }
    }
    g_renderer->hd_back(sky.out.data(), (int)sky.out.size(), ox, oy, st);
    kept = std::move(sky.out);
}
