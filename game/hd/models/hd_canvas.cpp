// hd_canvas.cpp - keeps the port's flat pictures, and gives the renderers what they show of one (hd_canvas.h, hd_world.h)
#include "hd_canvas.h"
#include "shared/team_colours.h"
#include <deque>

namespace painting {
namespace {

std::map<std::array<int, 9>, int> s_numbers;
std::deque<Drawing> s_drawings;

// The step from a team's plain colour to a painted one
Worn worn_for_plain(Rgb plain) {
    const Rgb cloth = {plain.r * 0.76f + 34, plain.g * 0.76f + 26, plain.b * 0.62f + 26};
    return {cloth, {cloth.r * 0.64f, cloth.g * 0.52f, cloth.b * 0.72f}};
}

std::vector<Dot> cut(std::vector<Dot> p, const Point* t) { // to a triangle, whichever way it turns
    const float turn = (t[1].x - t[0].x) * (t[2].y - t[0].y) - (t[1].y - t[0].y) * (t[2].x - t[0].x) < 0 ? -1.f : 1.f;
    for (int k = 0; k < 3 && p.size() >= 3; k++) {
        const Point a = t[k], b = t[(k + 1) % 3];
        auto side = [&](Point q) { return turn * ((b.x - a.x) * (q.y - a.y) - (b.y - a.y) * (q.x - a.x)); };
        std::vector<Dot> o;
        for (size_t i = 0; i < p.size(); i++) {
            const Dot s = p[i], e = p[(i + 1) % p.size()];
            const float ds = side(s.p), de = side(e.p);
            if (ds >= 0) o.push_back(s);
            if ((ds > 0 && de < 0) || (ds < 0 && de > 0)) { const float k = ds / (ds - de); o.push_back({{s.p.x + (e.p.x - s.p.x) * k, s.p.y + (e.p.y - s.p.y) * k}, mix(s.c, e.c, k)}); }
        }
        p.swap(o);
    }
    return p;
}
} // namespace

Worn worn_by_team(int colour) {
    constexpr int BLUE = 0, RED = 7;
    constexpr Rgb NOBODYS_GOLD = {247, 222, 132};
    constexpr float BAND = 0.64f;                      // of the gold's own light
    const team_colours::TeamColour& its = team_colours::of(colour);
    if (colour == BLUE || colour == RED || team_colours::is_of_port(colour)) return {hex(its.cloth), hex(its.band)};
    if (!team_colours::is_a_teams(colour)) return {NOBODYS_GOLD, by(NOBODYS_GOLD, BAND)};
    return worn_for_plain(hex(its.plain));
}

Worn worn_by_thing(const std::string& name, const std::string& picture, int colour) {
    constexpr float BAND = 0.64f;              // of the light of a colour of its own
    const auto in = [](u32 its_own) { return Worn{hex(its_own), by(hex(its_own), BAND)}; };
    if (name == "BEACON") {                    // it blinks
        const bool is_red = picture == "BEACON_R";
        return in(colour ? is_red ? 0xFF0000 : 0x00FF00 : is_red ? 0xAD0000 : 0x00AD00);
    }
    if (name == "PARK_BENCH_ORANGE") return in(0xFF5200);
    if (name == "PARK_BENCH_YELLOW") return in(0xFFE600);
    return worn_by_team(colour);
}

Worn worn_by_team_off() { return worn_for_plain({115, 115, 132}); }

Numbered drawing_named(const std::array<int, 9>& name) {
    constexpr size_t MOST = 32768 - HD_PICTURE;        // GpuDrawState::hd_tile names them, in 16 bits
    const auto known = s_numbers.find(name);
    if (known != s_numbers.end()) return {known->second, false};
    if (s_drawings.size() >= MOST) return {-1, false};
    s_drawings.emplace_back();
    const int number = (int)s_drawings.size() - 1;
    s_numbers[name] = number;
    return {number, true};
}
Drawing& drawing(int number) { return s_drawings[(size_t)number]; }

} // namespace painting

using namespace painting;

bool hd_picture_plain(int n) { return drawing(n).is_plain; }

// Of 64 texels the first and the last are at the drawing's ends. A double picture has others right beside those: the middle of a
// texel keeps away from them, so that no line of the next picture is seen
float hd_picture_place(int n, float texel) {
    constexpr float SIDE = 64, UNIT = SIDE / 63, MIDDLE = .5f;
    return drawing(n).is_double ? (texel + MIDDLE) / 2 : texel * UNIT;
}

std::vector<std::vector<HdPoint>> hd_picture_shapes(int n) {
    std::vector<std::vector<HdPoint>> shapes;
    const auto whole = [](float colour) { return (u8)std::clamp(colour, 0.f, 255.f); };
    for (const std::vector<Dot>& figure : drawing(n).all) {
        shapes.emplace_back();
        for (const Dot& corner : figure) shapes.back().push_back({corner.p.x, corner.p.y, whole(corner.c.r), whole(corner.c.g), whole(corner.c.b)});
    }
    return shapes;
}

// the shapes within three points of the picture (texels, from its own corner)
const HdPiece& hd_picture_piece(int n, const int (&uv)[3][2]) {
    static const HdPiece none;
    if (n < 0 || (size_t)n >= s_drawings.size()) return none;
    Drawing& p = drawing(n);
    HdPiece& o = p.pieces[{uv[0][0], uv[0][1], uv[1][0], uv[1][1], uv[2][0], uv[2][1]}];
    if (o.made) return o;
    o.made = true;
    static u32 pieces = 0;
    o.which = 4 * HD_PICTURE + pieces++; // behind the ground's, four for each square
    const float bx = (float)(uv[1][0] - uv[0][0]), by = (float)(uv[1][1] - uv[0][1]), cx = (float)(uv[2][0] - uv[0][0]), cy = (float)(uv[2][1] - uv[0][1]), det = bx * cy - by * cx;
    Point t[3];
    for (int k = 0; k < 3; k++) t[k] = {uv[k][0] * 64 / 63.f, uv[k][1] * 64 / 63.f};
    for (const auto& q : p.all) {
        const std::vector<Dot> c = cut(q, t);
        if (c.size() < 3) continue;
        auto put = [&](const Dot& v) {
            const float dx = v.p.x * 63 / 64.f - (float)uv[0][0], dy = v.p.y * 63 / 64.f - (float)uv[0][1];
            o.pts.push_back({(dx * cy - dy * cx) / det, (bx * dy - by * dx) / det, (u8)std::clamp(v.c.r, 0.f, 255.f), (u8)std::clamp(v.c.g, 0.f, 255.f), (u8)std::clamp(v.c.b, 0.f, 255.f)});
        };
        o.shapes.push_back({(u16)o.pts.size(), (u16)c.size()});
        for (const Dot& corner : c) put(corner);
    }
    return o;
}
