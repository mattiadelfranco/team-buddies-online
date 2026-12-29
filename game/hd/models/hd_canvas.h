// hd_canvas.h - what the port's own flat pictures are painted with: plain colours and black lines in convex figures, in units of
// the disc's pictures, 64 to a side. The pictures themselves: pad_pictures.cpp and thing_drawings.cpp.
#pragma once
#include "game/hd/ground/hd_world.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <string>
#include <vector>

namespace painting {

// ---------------------------------------------------------------- colours, 0 to 255
struct Rgb { float r, g, b; };
constexpr Rgb INK = {13, 13, 14}, WHITE = {255, 255, 255};

constexpr Rgb hex(u32 colour) { return {(float)(colour >> 16 & 255), (float)(colour >> 8 & 255), (float)(colour & 255)}; }   // 0xRRGGBB
inline Rgb mix(Rgb a, Rgb b, float t) { return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t}; }
inline Rgb by(Rgb c, float k) { return {std::min(255.f, c.r * k), std::min(255.f, c.g * k), std::min(255.f, c.b * k)}; }

// What a thing wears of its team: a cloth, and the darker band round it
struct Worn { Rgb cloth, band; };
Worn worn_by_team(int colour);         // team_colours.h's number
// a thing of the scenery, by its model's name and its picture's: that team's, or a colour of its own that is no team's
Worn worn_by_thing(const std::string& name, const std::string& picture, int colour);
Worn worn_by_team_off();               // of a team that is not in the battle

// ---------------------------------------------------------------- figures
struct Point { float x, y; };
struct Dot { Point p; Rgb c; };
struct Drawing {
    std::vector<std::vector<Dot>> all;                 // convex figures, a colour at each corner, each over those before it
    std::map<std::array<int, 6>, HdPiece> pieces;      // cut to the triangles that show it (hd_picture_piece)
    bool is_plain = false;                             // of one colour all over
    bool is_double = false;                            // for a picture of 128 x 128, at half the size
};

// Its number among them all, by what it shows; `is_new`: it is still to be painted. -1: there are too many
struct Numbered { int number; bool is_new; };
Numbered drawing_named(const std::array<int, 9>& name);
Drawing& drawing(int number);          // it stays where it is: the renderer keeps the address of a piece until its batch is drawn (HdJob)

enum Kind { OF_PAD, OF_WIDE_PAD, OF_BOMB_PAD, OF_CRATE, OF_THING, OF_ONE_COLOUR };   // the first number of a name

// Borders are as on the ground, for what lies on it
struct Canvas {
    Drawing& to;
    float lx, ly; // towards the light
    using Pts = std::vector<std::array<float, 2>>;
    template <class F> void fill(const Pts& q, F c) { std::vector<Dot> p; for (auto& k : q) p.push_back({{k[0], k[1]}, c(k[0], k[1])}); to.all.push_back(p); }
    void fig(const Pts& q, Rgb c) { fill(q, [c](float, float) { return c; }); }
    static Pts box(float x, float y, float w, float h) { return {{x, y}, {x + w, y}, {x + w, y + h}, {x, y + h}}; }
    void rect(float x, float y, float w, float h, Rgb c) { fig(box(x, y, w, h), c); }
    static Pts round(float x, float y, float w, float h, float r) {
        Pts q;
        r = std::max(r, 0.001f);
        for (int k = 0; k < 4; k++) for (int i = 0; i <= 7; i++) {
            const float a = 1.5707963f * ((float)k + i / 7.f);
            q.push_back({(k == 0 || k == 3 ? x + w - r : x + r) + r * std::cos(a), (k < 2 ? y + h - r : y + r) + r * std::sin(a)});
        }
        return q;
    }
    void soft(float x, float y, float w, float h, float r, Rgb c) { fig(round(x, y, w, h, r), c); }
    void disc(float x, float y, float r, Rgb c) { soft(x - r, y - r, 2 * r, 2 * r, r, c); }
    void frame(float x, float y, float w, float h, float l, Rgb c) { // a line on its sides, half in and half out
        rect(x - l / 2, y - l / 2, w + l, l, c); rect(x - l / 2, y + h - l / 2, w + l, l, c); rect(x - l / 2, y - l / 2, l, h + l, c); rect(x + w - l / 2, y - l / 2, l, h + l, c);
    }
    // The ground's border (icing() in hd_ground.cpp, 64 to a square): a line in the colour's own deep shade, a thread of light
    // where the side faces the light, a soft change to the plain colour. `k`: its width, 1 as on the ground.
    static Rgb line_of(Rgb c) { return by(c, 0.42f); }
    static Rgb light_of(Rgb c) { return mix(by(c, 1.15f), WHITE, 0.5f); }
    template <class F> void band(float x, float y, float w, float h, float r, float d0, float d1, F c) { // within a round box's side, from d0 to d1; c(which end, how much it faces the light)
        const Pts a = round(x + d0, y + d0, w - 2 * d0, h - 2 * d0, r - d0), b = round(x + d1, y + d1, w - 2 * d1, h - 2 * d1, r - d1);
        const int n = (int)a.size();
        auto face = [&](int i) { const float t = 1.5707963f * ((float)(i / 8) + (i % 8) / 7.f); return std::cos(t) * lx + std::sin(t) * ly; };
        for (int i = 0; i < n; i++) {
            const int j = (i + 1) % n;
            const float f = face(i), e = face(j);
            to.all.push_back({{{a[i][0], a[i][1]}, c(0, f)}, {{a[j][0], a[j][1]}, c(0, e)}, {{b[j][0], b[j][1]}, c(1, e)}, {{b[i][0], b[i][1]}, c(1, f)}});
        }
    }
    void iced(float x, float y, float w, float h, float r, Rgb c, float k) {
        const float at[5] = {3.7f * k, 4.9f * k, 7.3f * k, 9.4f * k, 23.8f * k};
        soft(x, y, w, h, r, line_of(c));
        const float d = at[4];
        soft(x + d, y + d, w - 2 * d, h - 2 * d, std::max(r - d, 0.5f), c);
        auto stop = [=](int i, float f) {
            const float g = std::clamp(f, 0.f, 1.f);
            return i == 0 ? line_of(c) : i < 3 ? mix(by(c, 0.9f), light_of(c), g) : i == 3 ? mix(by(c, 0.93f), mix(c, light_of(c), 0.3f), g) : c;
        };
        for (int i = 0; i < 4; i++) band(x, y, w, h, r, at[i], at[i + 1], [=](int end, float f) { return stop(i + end, f); });
    }
    void arrow(float x, float y, float turn, Rgb border) { // up before it is turned, its corners a little round
        const float P[7][2] = {{0, -78}, {72, -4}, {31, -4}, {31, 70}, {-31, 70}, {-31, -4}, {-72, -4}}, co = std::cos(turn), si = std::sin(turn);
        auto at = [&](float px, float py) { return std::array<float, 2>{x + (px * co - py * si) / 8, y + (px * si + py * co) / 8}; };
        auto grown = [&](float l, Rgb c) {
            for (int i = 0; i < 7; i++) {
                const auto a = at(P[i][0], P[i][1]), b = at(P[(i + 1) % 7][0], P[(i + 1) % 7][1]);
                const float n = std::hypot(b[0] - a[0], b[1] - a[1]), nx = (b[1] - a[1]) / n * l, ny = -(b[0] - a[0]) / n * l;
                fig({{a[0] + nx, a[1] + ny}, {b[0] + nx, b[1] + ny}, {b[0] - nx, b[1] - ny}, {a[0] - nx, a[1] - ny}}, c);
                disc(a[0], a[1], l, c);
            }
            fig({at(P[0][0], P[0][1]), at(P[1][0], P[1][1]), at(P[6][0], P[6][1])}, c);
            fig({at(P[2][0], P[2][1] - 1), at(P[3][0], P[3][1]), at(P[4][0], P[4][1]), at(P[5][0], P[5][1] - 1)}, c);
        };
        grown(2.7f, line_of(border)); grown(1.2f, {240, 238, 230});
    }
};

} // namespace painting
