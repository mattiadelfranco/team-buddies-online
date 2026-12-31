// effect_shapes.cpp - the shapes the port's effects are made of (effect_shapes.h). Nothing of the game's is written here, and
// only the ground's heights are read.
#include "effect_shapes.h"
#include "game/battle/map/ground.h"
#include "game/hd/ground/hd_world.h"
#include "game/battle/camera/view_camera.h"
#include <algorithm>
#include <cmath>

namespace effect_shapes {
namespace {

constexpr double ONE = 4096;                       // the game's matrices count in this
constexpr float NEARLY_UP = 0.01f;                 // a way that is never quite straight up, so that something is across it
const Rgb INK = {13, 13, 14};
const Rgb NOTHING = {0, 0, 0}, ALL = {255, 255, 255};

u8 to_byte(float number) { return (u8)std::clamp(number + 0.5f, 0.f, 255.f); }
Rgb times(Rgb colour, float k) { return {colour.r * k, colour.g * k, colour.b * k}; }
V3 any_side_of(V3 way) { return unit(cross(way, {0, 1, NEARLY_UP})); }
V3 round(const Watcher::Card& card, float angle) { return card.right * std::cos(angle) + card.up * std::sin(angle); }

} // namespace

// ---------------------------------------------------------------- numbers
float smooth(float from, float to, float x) { const float t = std::clamp((x - from) / (to - from), 0.f, 1.f); return t * t * (3 - 2 * t); }
float lin(float a, float b, float t) { return a + (b - a) * t; }
float ease(float t) { const float left = 1 - std::clamp(t, 0.f, 1.f); return 1 - left * left * left; }
Rgb bright(Rgb colour, float k) { return {std::min(255.f, colour.r * k), std::min(255.f, colour.g * k), std::min(255.f, colour.b * k)}; }
Rgb ramp(const Rgb (&colours)[4], float t) {
    if (t < .33f) return mix(colours[0], colours[1], smooth(0, .33f, t));
    if (t < .66f) return mix(colours[1], colours[2], smooth(.33f, .66f, t));
    return mix(colours[2], colours[3], smooth(.66f, 1, t));
}

// ---------------------------------------------------------------- who looks
Watcher::Watcher(const SceneCamera& camera) : eye{}, camera_(camera) {
    // The place that the camera sees at x * w = y * w = w = 0, in the game's units
    const double (&m)[3][4] = camera.m;
    const auto minor = [&](int row, int column) {
        const int a = (row + 1) % 3, b = (row + 2) % 3, c = (column + 1) % 3, d = (column + 2) % 3;
        return m[a][c] * m[b][d] - m[a][d] * m[b][c];
    };
    const double volume = m[0][0] * minor(0, 0) + m[0][1] * minor(0, 1) + m[0][2] * minor(0, 2);
    if (volume != 0) {
        double at[3] = {};
        for (int axis = 0; axis < 3; axis++) for (int row = 0; row < 3; row++) at[axis] -= minor(row, axis) / volume * m[row][3];
        eye = {(float)at[0], (float)-at[1], (float)at[2]};
    }
    const auto side = [&](int row) {               // what goes along the picture's width, or down it, up for down in the game's units
        const auto of = [&](int axis) { return (float)((m[row][axis] - m[2][axis] * camera.middle[row]) * ONE); };
        return V3{of(0), -of(1), of(2)};
    };
    along_picture_ = {unit(side(0)), unit(side(1)) * -1};
    width_ = len(side(0));
    height_ = len(side(1));
}

Watcher::Seen Watcher::seen(V3 at) const {
    const auto along = [&](int row) { const double (&m)[4] = camera_.m[row]; return m[0] * at.x - m[1] * at.y + m[2] * at.z + m[3]; };
    return {along(0), along(1), along(2)};
}

float Watcher::ahead(V3 at) const { return (float)(seen(at).ahead * ONE); }

float Watcher::lines(V3 at, float count) const {
    constexpr double NEAREST = 16;                 // no nearer than where the picture begins
    if (height_ <= 0) return 0;
    return (float)(count * gpu_display().h / 240.0 * std::max(NEAREST, seen(at).ahead * ONE) / height_);
}

float Watcher::across() const { return height_ > 0 ? (float)(width_ / height_) : 1; }

bool Watcher::misses(V3 at, float reach) const {
    constexpr double NEAREST = 16 / ONE, BORDER = 4;
    const DisplayInfo picture = gpu_display();
    const double half_width = picture.w / 2.0 + BORDER, half_height = picture.h / 2.0 + BORDER;
    const Card card = card_at(at);
    unsigned beyond = ~0u;                         // a bit for each side of the picture all corners are beyond
    for (const float right : {-reach, reach}) for (const float up : {-reach, reach}) {
        const Seen corner = seen(at + card.right * right + card.up * up);
        if (corner.ahead < NEAREST) return false;
        const double x = corner.x / corner.ahead - camera_.middle[0], y = corner.y / corner.ahead - camera_.middle[1];
        beyond &= (unsigned)(x < -half_width) | (unsigned)(x > half_width) << 1 | (unsigned)(y < -half_height) << 2 | (unsigned)(y > half_height) << 3;
    }
    return beyond != 0;
}

namespace {
Watcher::Card turned_card(const Watcher::Card& card, float turned) {
    return {card.right * std::cos(turned) + card.up * std::sin(turned), card.up * std::cos(turned) - card.right * std::sin(turned)};
}
}

Watcher::Card Watcher::card_at(V3 at, float turned) const {
    constexpr float A_LITTLE = 20;
    const V3 to_eye = unit(eye - at);
    V3 right = any_side_of(to_eye), up = cross(right, to_eye);
    const Seen here = seen(at), beside = seen(at + right * A_LITTLE), above = seen(at + up * A_LITTLE);
    if (here.ahead > 0 && beside.ahead > 0 && above.ahead > 0) {
        if (beside.x / beside.ahead < here.x / here.ahead) right = right * -1;
        if (above.y / above.ahead > here.y / here.ahead) up = up * -1;
    }
    return turned_card({right, up}, turned);
}

Watcher::Card Watcher::card_along_picture(float turned) const { return turned_card(along_picture_, turned); }

// ---------------------------------------------------------------- triangles
Soft layer(Rgb colour, float covers) { covers = std::clamp(covers, 0.f, 1.f); return {times(colour, covers), covers}; }
Soft over(Soft top, Soft low) {
    const float left = 1 - top.covers;
    return {{top.colour.r + low.colour.r * left, top.colour.g + low.colour.g * left, top.colour.b + low.colour.b * left}, top.covers + low.covers * left};
}

void Shapes::begin(scene::Blend blend, float share) {
    if (!all.empty() && all.back().corners.empty()) all.pop_back();
    all.push_back({{}, blend, share});
}

void Shapes::add(V3 a, Rgb of_a, V3 b, Rgb of_b, V3 c, Rgb of_c) {
    const auto corner = [](V3 at, Rgb colour) { return scene::Corner{{at.x, -at.y, at.z}, {to_byte(colour.r), to_byte(colour.g), to_byte(colour.b)}}; };
    std::vector<scene::Corner>& corners = all.back().corners;
    corners.push_back(corner(a, of_a));
    corners.push_back(corner(b, of_b));
    corners.push_back(corner(c, of_c));
}

// The card mixes a batch with one share for all of it. So it is drawn twice: what is there times what these let through, then
// their own colours added
void Shapes::add_soft(const std::vector<SoftCorner>& corners) {
    begin(scene::Blend::TIMES);
    const auto lets_through = [](const SoftCorner& corner) { return times(ALL, 1 - corner.look.covers); };
    for (size_t i = 0; i + 2 < corners.size(); i += 3)
        add(corners[i].at, lets_through(corners[i]), corners[i + 1].at, lets_through(corners[i + 1]), corners[i + 2].at, lets_through(corners[i + 2]));
    begin(scene::Blend::ADDED);
    for (size_t i = 0; i + 2 < corners.size(); i += 3)
        add(corners[i].at, corners[i].look.colour, corners[i + 1].at, corners[i + 1].look.colour, corners[i + 2].at, corners[i + 2].look.colour);
}

std::vector<SoftCorner> SoftNet::triangles() const {
    std::vector<SoftCorner> out;
    const size_t rows = corners.size() / columns;
    for (size_t row = 0; row + 1 < rows; row++) for (size_t column = 0; column + 1 < columns; column++) {
        const SoftCorner *here = &corners[row * columns + column], *next = here + columns;
        out.insert(out.end(), {here[0], next[0], next[1], here[0], next[1], here[1]});
    }
    return out;
}

// ---------------------------------------------------------------- veils
float widest(V3 middle, const std::vector<Ball>& balls) {
    float reach = 1;
    for (const Ball& ball : balls) reach = std::max(reach, len(ball.middle - middle) + ball.radius);
    return reach;
}

void add_veil(Shapes& shapes, V3 middle, float reach, const std::vector<Ball>& balls, int sides, const VeilLook& look) {
    static const float SHARES[] = {0, .34f, .62f, .84f, 1};   // of the way to the edge: rings of corners. One more lies on it, where nothing is left
    const size_t EDGE = std::size(SHARES);
    const V3 eye = shapes.watcher.eye;
    if (shapes.watcher.misses(middle, widest(middle, balls) * 1.1f)) return;
    const V3 to_eye = unit(eye - middle), right = any_side_of(to_eye), up = cross(right, to_eye);

    // The balls as discs on the card through `middle`, where the eye sees them
    struct Disc { float x, y, radius; };
    std::vector<Disc> discs;
    const float away = len(eye - middle);
    for (const Ball& ball : balls) {
        const V3 from = ball.middle - middle;
        const float seen = away / std::max(1.f, away - dot(from, to_eye));
        discs.push_back({dot(from, right) * seen, dot(from, up) * seen, ball.radius * seen});
    }
    const auto light_at = [&](float x, float y) {  // on the ball that is in front there
        float nearest = 0, light = .5f;
        for (const Disc& disc : discs) {
            const float dx = x - disc.x, dy = y - disc.y, square = disc.radius * disc.radius - dx * dx - dy * dy;
            if (square <= nearest * nearest) continue;
            nearest = std::sqrt(square);
            light = .5f + .5f * dot(right * (dx / disc.radius) + up * (dy / disc.radius) + to_eye * (nearest / disc.radius), LIGHT);
        }
        return light;
    };
    const auto corner = [&](float x, float y, bool is_last) {
        const Soft seen = look(std::hypot(x, y) / reach, light_at(x, y));
        return SoftCorner{middle + right * x + up * y, is_last ? Soft{NOTHING, 0} : seen};
    };
    const auto edge_along = [&](float cosine, float sine) {   // how far the farthest disc goes that way
        float edge = 0;
        for (const Disc& disc : discs) {
            const float ahead = disc.x * cosine + disc.y * sine, square = disc.radius * disc.radius - (disc.x * disc.x + disc.y * disc.y - ahead * ahead);
            if (square > 0) edge = std::max(edge, ahead + std::sqrt(square));
        }
        return edge;
    };
    const float soft_edge = shapes.watcher.lines(middle, 1.5f * LINE_OF_DRAWINGS);
    SoftNet net(EDGE + 1, (size_t)sides + 1);
    for (int side = 0; side <= sides; side++) {
        const float angle = (float)(side % sides) * TAU / (float)sides, x = std::cos(angle), y = std::sin(angle);
        const float edge = edge_along(x, y), inside = std::max(0.f, edge - soft_edge);
        for (size_t ring = 0; ring < EDGE; ring++) net.at(ring, (size_t)side) = corner(x * inside * SHARES[ring], y * inside * SHARES[ring], false);
        net.at(EDGE, (size_t)side) = corner(x * edge, y * edge, true);
    }
    shapes.add_soft(net.triangles());
}

Soft veiled(const Rgb (&colours)[4], Rgb rim, float covers, float share, float light) {
    const Rgb inside = ramp(colours, std::clamp(1.05f - share * .95f + light * .12f - .06f, 0.f, 1.f));
    return layer(mix(inside, rim, smooth(.62f, 1.02f, share) * .35f), std::min(1.f, covers * lin(1.10f, .52f, smooth(.15f, 1, share))));
}

// ---------------------------------------------------------------- discs
void add_light(Shapes& shapes, V3 at, const Watcher::Card& card, float radius, const std::vector<LightStep>& steps, Rgb colour, int sides) {
    const auto place = [&](size_t step, int side) { return at + round(card, (float)side * TAU / (float)sides) * (radius * steps[step].far_); };
    for (size_t step = 0; step + 1 < steps.size(); step++) for (int side = 0; side < sides; side++) {
        const Rgb inner = bright(colour, steps[step].lit), outer = bright(colour, steps[step + 1].lit);
        shapes.add(place(step, side), inner, place(step + 1, side), outer, place(step + 1, side + 1), outer);
        if (step) shapes.add(place(step, side), inner, place(step + 1, side + 1), outer, place(step, side + 1), inner);
    }
}

void add_soft_disc(Shapes& shapes, V3 at, const Watcher::Card& card, float radius, const std::vector<SoftStep>& steps, int sides) {
    SoftNet net(steps.size(), (size_t)sides + 1);
    for (size_t step = 0; step < steps.size(); step++) for (int side = 0; side <= sides; side++)
        net.at(step, (size_t)side) = {at + round(card, (float)(side % sides) * TAU / (float)sides) * (radius * steps[step].far_), steps[step].look};
    shapes.add_soft(net.triangles());
}

void add_haze(Shapes& shapes, V3 at, float radius, Rgb middle, Rgb rim, float covers) {
    static const float FAR_[] = {0, .38f, .66f, .87f, 1}, COVERS[] = {1, .92f, .56f, .17f, 0};
    if (shapes.watcher.misses(at, radius)) return;
    std::vector<SoftStep> steps;
    for (size_t i = 0; i < std::size(FAR_); i++) steps.push_back({FAR_[i], layer(mix(middle, rim, FAR_[i]), covers * COVERS[i])});
    add_soft_disc(shapes, at, shapes.watcher.card_at(at), radius, steps, 18);
}

// ---------------------------------------------------------------- on the ground
float ground_under(float x, float z) {
    const auto on_map = [](float along, s32 half) { return (s32)std::floor(std::clamp(along, (float)-half, (float)(half - 1))); };
    return -(float)view_ours::height_under({on_map(x, (s32)MAP_HX), 0, on_map(z, (s32)MAP_HZ)});
}

namespace {
// What is left of a triangle, its corners in their order, none of them inwards. A cut leaves it one more at the most, and it is
// cut twice, once at each end, along each of the four kinds of lines: 11 at the most, and a few more should a rounding add them
struct Polygon {
    static constexpr size_t MOST = 16;
    SoftCorner corners[MOST];
    size_t count = 0;
    void add(const SoftCorner& corner) { if (count < MOST) corners[count++] = corner; }
    bool is_some() const { return count > 2; }
};

SoftCorner between(const SoftCorner& a, const SoftCorner& b, float share) {
    return {a.at + (b.at - a.at) * share, {mix(a.look.colour, b.look.colour, share), lin(a.look.covers, b.look.covers, share)}};
}

// Cuts them all along the lines on which `count(place)`, in squares, is a whole number
template <class Count> void cut_along(std::vector<Polygon>& polygons, const Count& count) {
    static thread_local std::vector<Polygon> pieces;   // kept for its memory only
    pieces.clear();
    for (const Polygon& whole : polygons) {
        float least = count(whole.corners[0].at), most = least;
        for (size_t i = 1; i < whole.count; i++) {
            const float here = count(whole.corners[i].at);
            least = std::min(least, here);
            most = std::max(most, here);
        }
        Polygon rest = whole;
        for (float line = std::floor(least) + 1; line < most && rest.is_some(); line++) {
            Polygon before, after;
            for (size_t i = 0; i < rest.count; i++) {
                const SoftCorner &here = rest.corners[i], &next = rest.corners[(i + 1) % rest.count];
                const float from = count(here.at) - line, to = count(next.at) - line;
                if (from <= 0) before.add(here);
                if (from >= 0) after.add(here);
                if (from * to < 0) {
                    const SoftCorner on_line = between(here, next, from / (from - to));
                    before.add(on_line);
                    after.add(on_line);
                }
            }
            if (before.is_some()) pieces.push_back(before);
            rest = after;
        }
        if (rest.is_some()) pieces.push_back(rest);
    }
    polygons.swap(pieces);
}

float column_of(V3 at) { return (at.x + (float)MAP_HX) / terrain::SQUARE; }
float row_of(V3 at) { return (at.z + (float)MAP_HZ) / terrain::SQUARE; }

// All squares from the first to the last that they lie over are as high as each other. Beyond the map it is as high as at its edge
bool is_level_under(const std::vector<SoftCorner>& corners) {
    float first_column = (float)MAP_W, last_column = 0, first_row = (float)MAP_H, last_row = 0;
    for (const SoftCorner& corner : corners) {
        first_column = std::min(first_column, column_of(corner.at));
        last_column = std::max(last_column, column_of(corner.at));
        first_row = std::min(first_row, row_of(corner.at));
        last_row = std::max(last_row, row_of(corner.at));
    }
    const auto on_map = [](float along, u32 squares) { return std::clamp((s32)std::floor(along), 0, (s32)squares - 1); };
    const terrain::Cell first = {on_map(first_column, MAP_W), on_map(first_row, MAP_H)}, last = {on_map(last_column, MAP_W), on_map(last_row, MAP_H)};
    const s32 height = terrain::heights_of(first).first;
    for (s32 row = first.row; row <= last.row; row++) for (s32 column = first.column; column <= last.column; column++) {
        const terrain::Heights of = terrain::heights_of({column, row});
        if (of.first != height || of.far_x != height || of.far_z != height || of.last != height) return false;
    }
    return true;
}
} // namespace

std::vector<SoftCorner> cut_where_ground_bends(const std::vector<SoftCorner>& corners) {
    if (corners.empty() || is_level_under(corners)) return corners;
    static thread_local std::vector<Polygon> pieces;   // kept for its memory only
    pieces.clear();
    for (size_t i = 0; i + 2 < corners.size(); i += 3) pieces.push_back({{corners[i], corners[i + 1], corners[i + 2]}, 3});
    cut_along(pieces, column_of);
    cut_along(pieces, row_of);
    cut_along(pieces, [](V3 at) { return column_of(at) + row_of(at); });
    cut_along(pieces, [](V3 at) { return column_of(at) - row_of(at); });
    std::vector<SoftCorner> out;
    for (const Polygon& piece : pieces) for (size_t i = 1; i + 1 < piece.count; i++) out.insert(out.end(), {piece.corners[0], piece.corners[i], piece.corners[i + 1]});
    return out;
}

std::vector<SoftCorner> laid_on_ground(const std::vector<SoftCorner>& corners) {
    constexpr float ABOVE = 3;                     // the ground, so that it is not hidden by it
    std::vector<SoftCorner> laid = cut_where_ground_bends(corners);
    for (SoftCorner& corner : laid) corner.at.y = ground_under(corner.at.x, corner.at.z) + ABOVE;
    return laid;
}

namespace {
// Rings round `at` on the ground, from the innermost out, and how it looks on each
struct GroundRing { float radius; Soft look; };
void add_ground_rings(Shapes& shapes, V3 at, const std::vector<GroundRing>& rings) {
    constexpr int SIDES = 48;
    constexpr float WHERE_IT_BENDS = 1.5f;         // how far the ground may take them from a level ring, of the radius
    if (shapes.watcher.misses_for_long({at.x, ground_under(at.x, at.z), at.z}, rings.back().radius * WHERE_IT_BENDS)) return;
    SoftNet net(rings.size(), SIDES + 1);
    for (size_t ring = 0; ring < rings.size(); ring++) for (int side = 0; side <= SIDES; side++) {
        const float angle = (float)(side % SIDES) * TAU / SIDES, radius = rings[ring].radius;
        net.at(ring, (size_t)side) = {{at.x + radius * std::cos(angle), 0, at.z + radius * std::sin(angle)}, rings[ring].look};
    }
    shapes.add_soft(laid_on_ground(net.triangles()));
}
} // namespace

void add_ground_band(Shapes& shapes, V3 at, float inner, float outer, Soft look) { add_ground_rings(shapes, at, {{inner, look}, {outer, look}}); }

void add_ground_mark(Shapes& shapes, V3 at, const GroundMark& mark) {
    constexpr float NOT_SEEN = .004f;
    std::vector<float> rings;                      // their radii, where the look bends
    if (mark.disc_covers > NOT_SEEN) for (const float share : {0.f, .45f, .6f, .725f, .86f, 1.f}) rings.push_back(share * mark.disc);
    if (mark.ring_covers > NOT_SEEN) for (const float off : {-3.2f, -2.1f, -1.1f, 0.f, .5f, 1.f}) rings.push_back(std::max(0.f, mark.ring + off * mark.ring_width));
    if (rings.empty()) return;
    std::sort(rings.begin(), rings.end());
    const auto look = [&](float radius) {
        const float off = (radius - mark.ring) / mark.ring_width;
        const Soft disc = layer(mark.disc_colour, mark.disc > 0 ? mark.disc_covers * (1 - smooth(.45f, 1, radius / mark.disc)) : 0);
        return over(layer(mark.ring_colour, mark.ring_covers * (1 - (off > 0 ? smooth(0, 1, off) : smooth(0, 3.2f, -off)))), disc);
    };
    std::vector<GroundRing> looks;
    for (const float radius : rings) looks.push_back({radius, look(radius)});
    add_ground_rings(shapes, at, looks);
}

// ---------------------------------------------------------------- jets
Jet drop_jet(V3 at, V3 way, float radius, float length) {
    constexpr int STEPS = 12;
    Jet jet;
    jet.way = way * -1;
    const float touches = std::asin(radius / (length - radius));   // where the tail leaves the ball
    for (int i = 0; i < STEPS; i++) {
        const float angle = lin(-PI / 2, touches, (float)i / (STEPS - 1));
        jet.middles.push_back(at + jet.way * (radius * std::sin(angle)));
        jet.radii.push_back(std::max(radius * std::cos(angle), .01f * radius));
    }
    jet.middles.push_back(at + jet.way * (length - radius));
    jet.radii.push_back(.02f * radius);
    return jet;
}

void add_jets(Shapes& shapes, const std::vector<Jet>& jets, int sides, const JetLook& look) {
    enum Pass { DARK_LINE, LIGHT_LINE, BODY, PASSES };
    struct Spot { V3 at, normal; Rgb colour; };
    for (int pass = 0; pass < PASSES; pass++) for (const Jet& jet : jets) {
        const V3 across = unit(cross(jet.way, std::fabs(jet.way.y) < .9f ? V3{0, 1, 0} : V3{1, 0, 0})), other = cross(jet.way, across);
        const size_t rings = jet.middles.size();
        const float width = pass == DARK_LINE ? look.dark_width : look.light_width;
        const float grown = pass == BODY ? 0 : shapes.watcher.lines(jet.middles[rings / 2], width * LINE_OF_DRAWINGS);
        std::vector<Spot> ring, last;
        for (size_t i = 0; i < rings; i++) {
            const size_t before = i ? i - 1 : 0, after = std::min(rings - 1, i + 1);
            const float along = dot(jet.middles[after] - jet.middles[before], jet.way), out = jet.radii[after] - jet.radii[before];
            const float length = std::max(1e-6f, std::hypot(along, out));
            ring.clear();
            for (int side = 0; side < sides; side++) {
                const float angle = TAU * (float)side / (float)sides;
                const V3 way = across * std::cos(angle) + other * std::sin(angle);
                const V3 normal = way * (along / length) + jet.way * (-out / length), at = jet.middles[i] + way * jet.radii[i] + normal * grown;
                ring.push_back({at, normal, pass == BODY ? look.colour(at) : pass == LIGHT_LINE ? look.light : look.dark});
            }
            if (i) for (size_t side = 0; side < ring.size(); side++) {
                const size_t next = (side + 1) % ring.size();
                const Spot &a = last[side], &b = last[next], &c = ring[next], &d = ring[side];
                const bool faces_eye = dot(a.normal + b.normal + c.normal + d.normal, shapes.watcher.eye - d.at) > 0;
                if (faces_eye != (pass == BODY)) continue;   // of the lines the far side is enough
                shapes.add(a.at, a.colour, b.at, b.colour, c.at, c.colour);
                shapes.add(a.at, a.colour, c.at, c.colour, d.at, d.colour);
            }
            last.swap(ring);
        }
    }
}

// ---------------------------------------------------------------- pieces with a line round them
void add_lump(Shapes& shapes, const Lump& lump, Rgb colour) {
    const std::vector<V3>& corners = lump.corners;
    const size_t count = corners.size();
    const V3 eye = shapes.watcher.eye;
    V3 middle{};
    for (const V3& corner : corners) middle = middle + corner * (1 / (float)count);
    const float line = shapes.watcher.lines(middle, hd_ink()) * 1.25f;
    const auto is_outside = [&](V3 normal, size_t a, size_t b, size_t c) {   // all other corners are behind that face
        for (size_t other = 0; other < count; other++)
            if (other != a && other != b && other != c && dot(normal, corners[other] - corners[a]) > 1e-3f) return false;
        return true;
    };
    for (const bool is_line : {true, false})       // the line is the far side, grown
        for (size_t a = 0; a < count; a++) for (size_t b = a + 1; b < count; b++) for (size_t c = b + 1; c < count; c++) {
            V3 normal = unit(cross(corners[b] - corners[a], corners[c] - corners[a]));
            if (dot(normal, corners[a] - middle) < 0) normal = normal * -1;
            if (!is_outside(normal, a, b, c) || (dot(normal, eye - corners[a]) > 0) == is_line) continue;
            const float light = .5f + .5f * dot(normal, LIGHT);
            const Rgb dark = {colour.r * .52f, colour.g * .52f, colour.b * .55f}, face = mix(dark, bright(colour, 1.18f), smooth(.12f, .92f, light));
            const auto at = [&](size_t i) { return is_line ? corners[i] + unit(corners[i] - middle) * line : corners[i]; };
            const auto of = [&](size_t i) { return is_line ? INK : i < lump.burnt ? mix(face, {38, 34, 34}, .82f) : face; };
            shapes.add(at(a), of(a), at(b), of(b), at(c), of(c));
        }
}

// ---------------------------------------------------------------- solids
namespace {
// Its own axes in the world, which is seen in a mirror, up for down: so the third is not x cross y but its opposite
void add_solid(Shapes& shapes, hd::Power which, V3 at, float size, V3 x, V3 y, V3 z) {
    shapes.solids.push_back({{{{x.x * size, y.x * size, z.x * size, at.x}, {-x.y * size, -y.y * size, -z.y * size, -at.y}, {x.z * size, y.z * size, z.z * size, at.z}}}, which});
}
} // namespace

void add_power_up(Shapes& shapes, hd::Power which, V3 at, float size, V3 facing) {
    const V3 ahead = unit({facing.x, 0, facing.z});
    add_solid(shapes, which, at, size, {-ahead.z, 0, ahead.x}, {0, 1, 0}, ahead);
}
void add_solid_along(Shapes& shapes, hd::Power which, V3 at, float size, V3 up) {
    const V3 across = unit(cross(up, std::fabs(up.y) < .95f ? V3{0, 1, 0} : V3{1, 0, 0}));
    add_solid(shapes, which, at, size, across, up, cross(up, across));
}

} // namespace effect_shapes
