// pad_pictures.cpp - the port's pictures of the pads that crates are put on, for a square of the ground each (hd_canvas.h)
#include "hd_canvas.h"
#include "game/hd/ground/hd_tiles.h"
#include "shared/ground/pad_tiles.h"
#include "shared/team_colours.h"

using namespace painting;
using ground::PadPart;

namespace {

void paint_pad(Canvas g, Rgb border, Rgb square, float lamp, float round) { // a quarter: its middle is at 64, 64
    const Rgb deep = mix(by(square, 0.16f), INK, 0.3f), line = Canvas::line_of(square);
    g.iced(0.5f, 0.5f, 127, 127, round, border, 1);
    g.soft(30.5f, 30.5f, 67, 67, 9, line);
    g.iced(31, 31, 33, 33, 8, square, 0.5f);
    // the hole: the lip on the side away from the light is lit
    g.band(40, 40, 15, 15, 4.5f, 0, 1.6f, [&](int, float f) { return mix(square, Canvas::light_of(square), 0.8f * std::clamp(-f, 0.f, 1.f)); });
    g.soft(41.2f, 41.2f, 12.6f, 12.6f, 3.5f, line);
    g.soft(42.6f, 42.6f, 9.8f, 9.8f, 2.4f, deep);
    if (lamp > 0) { const float r = std::min(lamp, 4.f); g.disc(47.5f, 47.5f, r, {24, 96, 6}); g.disc(47.5f, 47.5f, r * 0.72f, {122, 214, 100}); }
    g.arrow(48, 17, 3.1415927f, border); g.arrow(17, 48, 1.5707963f, border); g.arrow(19, 19, 2.3561945f, border);
}
// A ninth of a pad of 3 x 3 crates: the others are these turned over
void paint_wide_pad(Canvas g, PadPart part, Rgb border, Rgb square, float lamp, float round) {
    const Rgb deep = mix(by(square, 0.16f), INK, 0.3f), line = Canvas::line_of(square);
    const float side = 98 / 3.f;
    g.iced(0.5f, 0.5f, 191, 191, round, border, 1);
    g.soft(46.5f, 46.5f, 99, 99, 9, line);
    for (int j = 0; j < 3; j++) for (int i = 0; i < 3; i++) {
        const float x = 47 + side * (float)i, y = 47 + side * (float)j, m = side / 2;
        g.iced(x, y, side, side, 8, square, 0.5f);
        g.band(x + m - 7.5f, y + m - 7.5f, 15, 15, 4.5f, 0, 1.6f, [&](int, float f) { return mix(square, Canvas::light_of(square), 0.8f * std::clamp(-f, 0.f, 1.f)); });
        g.soft(x + m - 6.3f, y + m - 6.3f, 12.6f, 12.6f, 3.5f, line);
        g.soft(x + m - 4.9f, y + m - 4.9f, 9.8f, 9.8f, 2.4f, deep);
        if (lamp > 0) { const float r = std::min(lamp, 4.f); g.disc(x + m, y + m, r, {24, 96, 6}); g.disc(x + m, y + m, r * 0.72f, {122, 214, 100}); }
    }
    for (int i = 0; i < 3; i++) { const float x = 47 + side * ((float)i + 0.5f); g.arrow(x, 27, 3.1415927f, border); g.arrow(27, x, 1.5707963f, border); }
    g.arrow(28, 28, 2.3561945f, border);
    const float dx = part != PadPart::CORNER ? 64.f : 0.f, dy = part == PadPart::MIDDLE ? 64.f : 0.f;
    for (auto& figure : g.to.all) for (Dot& d : figure) { d.p.x -= dx; d.p.y -= dy; }
}
void paint_bomb_pad(Canvas g) { // each of its squares the same: a grey ball with its knob on yellow and black stripes
    const Rgb black = {40, 40, 44}, yellow = {238, 196, 34}, grey = {150, 152, 158};
    g.iced(0.5f, 0.5f, 63, 63, 5, black, 0.5f);
    for (float a = -58; a < 64; a += 30) { // the stripes, x - y from a to a + 14, within the border
        Canvas::Pts q = {{a, 0}, {a + 14, 0}, {a + 78, 64}, {a + 64, 64}};
        for (size_t side = 0; side < 4; side++) {
            Canvas::Pts o;
            auto in = [&](size_t i) { const float v = q[i][side & 1]; return side < 2 ? v - 4.5f : 59.5f - v; };
            for (size_t i = 0; i < q.size(); i++) {
                const size_t j = (i + 1) % q.size();
                const float u = in(i), w = in(j), k = u / (u - w);
                if (u >= 0) o.push_back(q[i]);
                if ((u > 0 && w < 0) || (u < 0 && w > 0)) o.push_back({q[i][0] + (q[j][0] - q[i][0]) * k, q[i][1] + (q[j][1] - q[i][1]) * k});
            }
            q.swap(o);
        }
        if (q.size() >= 3) g.fig(q, yellow);
    }
    auto ball = [&](float x, float y, float r) { // brightest towards the light
        const float n = std::max(0.01f, std::hypot(g.lx, g.ly)), line = std::max(1.2f, r * 0.07f);
        const float R[5] = {r, r - line, r * 0.58f, r * 0.26f, 0}, OFF[5] = {0, 0, r * 0.19f, r * 0.33f, r * 0.38f}; // rings around a point that moves to the light
        const Rgb ink = Canvas::line_of(grey), hue[5] = {ink, by(grey, 0.62f), grey, mix(grey, {236, 238, 242}, 0.55f), {236, 238, 242}};
        for (int k = 0; k < 4; k++) for (int i = 0; i < 40; i++) {
            auto at = [&](int ring, int step) { const float a = 6.2831853f * (float)(step % 40) / 40; return Dot{{x + g.lx / n * OFF[ring] + R[ring] * std::cos(a), y + g.ly / n * OFF[ring] + R[ring] * std::sin(a)}, k ? hue[ring] : ink}; };
            std::vector<Dot> f = {at(k, i), at(k, i + 1), at(k + 1, i + 1)};
            if (k < 3) f.push_back(at(k + 1, i));
            g.to.all.push_back(f);
        }
    };
    ball(30, 31, 21.5f);
    ball(46.5f, 14.5f, 7);
}

// ---------------------------------------------------------------- which one a square shows
Rgb rgb_of(u16 c) { return {(float)((c & 31) * 255 / 31), (float)((c >> 5 & 31) * 255 / 31), (float)((c >> 10 & 31) * 255 / 31)}; }
Rgb shown(const HdTile& tile, size_t across, size_t down) { return rgb_of(tile.colours[tile.dots[down][across]]); }

// Of no team, and the only one that makes bombs: a grey ball on a border that is as good as black
bool makes_bombs(Rgb border, Rgb ball) {
    return std::max({border.r, border.g, border.b}) < 16 && ball.r > 100 && ball.r == ball.g && ball.g == ball.b;
}

// The team whose colour the border has a dark shade of
struct PadTeam { Rgb plain; Worn worn; bool is_blue; };
PadTeam team_of_border(Rgb border) {
    constexpr int BLUE = 0;
    const auto alike = [&](Rgb c) {
        const float length = std::hypot(c.r, c.g, c.b) * std::hypot(border.r, border.g, border.b);
        return length > 0 ? (c.r * border.r + c.g * border.g + c.b * border.b) / length : 0;
    };
    PadTeam most = {{115, 115, 132}, worn_by_team_off(), false};
    float best = alike(most.plain);
    for (const int colour : team_colours::OF_TEAMS) {
        const Rgb plain = hex(team_colours::of(colour).plain);
        if (alike(plain) <= best) continue;
        best = alike(plain);
        most = {plain, worn_by_team(colour), colour == BLUE};
    }
    return most;
}

// How much of the light in its holes is seen: the disc has a picture for each size of it
int lamp_of(const HdTile& tile) {
    int lit = 0;
    for (size_t across = 40; across < 56; across++) {
        const Rgb c = shown(tile, across, 48);
        lit += c.g > c.r + 40 && c.g > c.b + 40;
    }
    return lit;
}

std::array<int, 9> name_of(Kind kind, int which, float lx, float ly, Rgb square, Rgb border) {
    const auto tenths = [](float way) { return (int)std::lround(way * 10); };
    return {kind, which, tenths(lx) * 100 + tenths(ly), (int)square.r, (int)square.g, (int)square.b, (int)border.r, (int)border.g, (int)border.b};
}

} // namespace

int hd_pad_picture_of(const HdTile& tile, float lx, float ly) {
    constexpr size_t BORDER_OF_WIDE = 4;               // which of its colours that is: the middle of one shows none of it
    constexpr float ROUND = 22, ROUND_ON_VIRTUAL = 3, LAMP_OF_WIDE = 4;
    const ground::PadTile wide = ground::pad_tile(ground::hash_of(tile.dots));   // of 3 x 3 crates
    const bool is_wide = wide.part != PadPart::NONE;
    const Rgb edge = is_wide ? rgb_of(tile.colours[BORDER_OF_WIDE]) : shown(tile, 1, 1);
    if (!is_wide && makes_bombs(edge, shown(tile, 32, 16))) {
        const Numbered its = drawing_named(name_of(OF_BOMB_PAD, 0, lx, ly, {}, {}));
        if (its.is_new) paint_bomb_pad({drawing(its.number), lx, ly});
        return its.number;
    }

    const PadTeam team = team_of_border(edge);
    const bool is_virtual = hd_ground_virtual();       // those maps' pads keep the game's colours and corners
    // its team's colour all over, as in the game
    const Rgb square = is_virtual ? mix(team.plain, WHITE, 0.22f) : team.is_blue ? Rgb{30, 110, 206} : by(team.worn.cloth, 0.96f);
    const Rgb border = is_virtual ? edge : by(square, 0.70f);
    const float round = is_virtual ? ROUND_ON_VIRTUAL : ROUND;
    const float length = std::max(0.01f, std::hypot(lx, ly));
    lx /= length;
    ly /= length;
    if (is_wide) {
        const Numbered its = drawing_named(name_of(OF_WIDE_PAD, (int)wide.part * 2 + wide.lit, lx, ly, square, border));
        if (its.is_new) paint_wide_pad({drawing(its.number), lx, ly}, wide.part, border, square, wide.lit ? LAMP_OF_WIDE : 0, round);
        return its.number;
    }
    const int lamp = lamp_of(tile);
    const Numbered its = drawing_named(name_of(OF_PAD, lamp, lx, ly, square, border));
    if (its.is_new) paint_pad({drawing(its.number), lx, ly}, border, square, (float)lamp / 2, round);
    return its.number;
}
