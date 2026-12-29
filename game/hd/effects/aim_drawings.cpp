// aim_drawings.cpp - see aim_drawings.h
#include "aim_drawings.h"
#include "effect_drawings.h"
#include <algorithm>
#include <cmath>

namespace aim_drawings {
namespace {

using namespace effect_shapes;
using hd::Hull, hd::P2, hd::Solid, hd::Tri;

struct Colours { Rgb line, dark, light, band; };   // a dark line round it, a light band inside that, and its two sides by the light
const Colours& colours_of(Side side) {             // as in the game: another side's red, one's own blue, nobody's yellow
    static const Colours RED = {hex(0x8c1206), hex(0xe62c16), hex(0xff5c34), hex(0xffc2a4)};
    static const Colours BLUE = {hex(0x0a4a94), hex(0x1f97e6), hex(0x62c6f6), hex(0xd8f6ff)};
    static const Colours YELLOW = {hex(0xa05c04), hex(0xf5b01c), hex(0xffd22e), hex(0xfff3ae)};
    return side == Side::OWN ? BLUE : side == Side::NOBODYS ? YELLOW : RED;
}
constexpr float LINE_WIDTH = 6.5f, BAND_WIDTH = 3.4f;   // in dots of the drawings: how far they go beyond the shape

float turned_by_now() {
    constexpr u32 ONCE_ROUND = 400;                // vblanks
    return effect_drawings::share_of_time(ONCE_ROUND) * TAU;
}

// ---------------------------------------------------------------- solids with one line round all of them
struct Placed { const Solid* solid; std::function<V3(V3)> in_world; };
struct Painted { V3 at; Rgb colour; };             // a corner of a triangle, three each

// First the line and the band of every one, which are the far sides of them grown, then their faces. size: of the world for 1 of their own
std::vector<Painted> outlined(const std::vector<Placed>& all, const Colours& colours, float size, const Watcher& watcher) {
    std::vector<Painted> corners;
    const auto add = [&](V3 a, V3 b, V3 c, Rgb colour) { corners.insert(corners.end(), {{a, colour}, {b, colour}, {c, colour}}); };
    const auto faces_eye = [&](const Placed& one, V3 face, V3 corner) {
        return dot(one.in_world(face) - one.in_world({0, 0, 0}), watcher.eye - corner) > 0;
    };
    for (const bool is_line : {true, false}) for (const Placed& one : all) for (const Hull& hull : one.solid->hulls) {
        const float grown = watcher.lines(one.in_world({0, 0, 0}), (is_line ? LINE_WIDTH : BAND_WIDTH) * LINE_OF_DRAWINGS) / size;
        const auto corner = [&](int which) { return one.in_world(hull.p[(size_t)which] + hull.out[(size_t)which] * grown); };
        for (size_t i = 0; i < hull.t.size(); i++) {
            const V3 first = corner(hull.t[i][0]);
            if (!faces_eye(one, hull.face[i], first)) add(first, corner(hull.t[i][1]), corner(hull.t[i][2]), is_line ? colours.line : colours.band);
        }
    }
    for (const Placed& one : all) {
        std::vector<std::pair<float, const Tri*>> far_first;
        for (const Tri& face : one.solid->t)
            if (!face.ink && faces_eye(one, face.face, one.in_world(face.p[0])))
                far_first.push_back({-len(watcher.eye - one.in_world((face.p[0] + face.p[1] + face.p[2]) * (1 / 3.f))), &face});
        std::sort(far_first.begin(), far_first.end());
        for (const auto& [away, face] : far_first) {
            const float light = .5f + .5f * dot(unit(one.in_world(face->face) - one.in_world({0, 0, 0})), LIGHT);
            const Rgb colour = bright(mix(colours.dark, colours.light, smooth(.45f, .95f, light)), lin(.72f, 1, smooth(.2f, .7f, light)));
            add(one.in_world(face->p[0]), one.in_world(face->p[1]), one.in_world(face->p[2]), colour);
        }
    }
    return corners;
}

// What was made at height 0 follows the ground
void lay_down(Shapes& ground, const std::vector<Painted>& corners) {
    constexpr float ALL_OF_IT = 1;
    std::vector<SoftCorner> laid;
    for (const Painted& corner : corners) laid.push_back({corner.at, {corner.colour, ALL_OF_IT}});
    laid = cut_where_ground_bends(laid);
    for (SoftCorner& corner : laid) corner.at.y += ground_under(corner.at.x, corner.at.z);
    ground.begin(scene::Blend::PLAIN);
    for (size_t i = 0; i + 2 < laid.size(); i += 3)
        ground.add(laid[i].at, laid[i].look.colour, laid[i + 1].at, laid[i + 1].look.colour, laid[i + 2].at, laid[i + 2].look.colour);
}

// ---------------------------------------------------------------- the ring's shape, 1 from its middle to its outer edge
constexpr float HALF_ARC = .52f, INNER = .8f;      // of a piece: an angle, and where it begins
constexpr float ARROW_TIP = .60f, ARROW_BACK = .92f, ARROW_SIDE = .19f;   // an arrow points at the middle
constexpr int PIECES = 4;

const Solid& piece_of_ring() {
    static const Solid piece = [] {
        constexpr int STEPS = 16;
        std::vector<P2> outline;
        const auto along = [&](float radius, float from, float to) {
            for (int i = 0; i <= STEPS; i++) {
                const float angle = PI / 2 + lin(from, to, (float)i / STEPS);
                outline.push_back({radius * std::cos(angle), radius * std::sin(angle)});
            }
        };
        along(1, -HALF_ARC, HALF_ARC);
        along(INNER, HALF_ARC, -HALF_ARC);
        return hd::slab(outline, .12f, .03f);
    }();
    return piece;
}
const Solid& arrow_of_ring() {
    static const Solid arrow = hd::slab({{0, ARROW_TIP}, {ARROW_SIDE, ARROW_BACK}, {-ARROW_SIDE, ARROW_BACK}}, .12f, .03f);
    return arrow;
}

// Four sides, a point below and a flat top, turned round the upright axis
Solid make_drop() {
    constexpr int SIDES = 4;
    constexpr float WIDE = .30f, POINT = -.40f, LOWER = .06f, UPPER = .20f;
    Hull hull;
    hull.p = {{0, POINT, 0}};
    for (const float height : {LOWER, UPPER}) for (int side = 0; side < SIDES; side++) {
        const float angle = (float)side * TAU / SIDES;
        hull.p.push_back({WIDE * std::sin(angle), height, WIDE * std::cos(angle)});
    }
    for (int side = 0; side < SIDES; side++) {
        const int here = 1 + side, next = 1 + (side + 1) % SIDES;
        hull.t.push_back({0, next, here});
        hull.t.push_back({here, next, next + SIDES});
        hull.t.push_back({here, next + SIDES, here + SIDES});
    }
    hull.t.push_back({5, 6, 7});
    hull.t.push_back({5, 7, 8});
    Solid drop;
    for (const auto& corners : hull.t) {
        const V3 a = hull.p[(size_t)corners[0]], b = hull.p[(size_t)corners[1]], c = hull.p[(size_t)corners[2]];
        V3 normal = unit(cross(b - a, c - a));
        if (dot(normal, a + b + c) < 0) normal = normal * -1;
        hull.face.push_back(normal);
        drop.t.push_back({{a, b, c}, {normal, normal, normal}, normal, 0, false});
    }
    for (const V3 corner : hull.p) hull.out.push_back(unit(corner));
    drop.hulls.push_back(hull);
    return drop;
}

} // namespace

// ---------------------------------------------------------------- the ring
void add_ring_on_ground(Shapes& ground, V3 at, const Ring& ring) {
    constexpr float ABOVE = 6, HALF_DEEP = .08f;   // over the ground: units, and of the ring's size
    std::vector<Placed> pieces;
    const float turned = ring.is_locked ? turned_by_now() : 0;
    for (int i = 0; i < 2 * PIECES; i++) {
        const float angle = (float)i * PI / PIECES + turned, cosine = std::cos(angle), sine = std::sin(angle), size = ring.size;
        pieces.push_back({i % 2 ? &arrow_of_ring() : &piece_of_ring(), [=](V3 p) {
            return V3{at.x + (cosine * p.x - sine * p.y) * size, ABOVE + (p.z + HALF_DEEP) * size, at.z + (sine * p.x + cosine * p.y) * size};
        }});
    }
    lay_down(ground, outlined(pieces, colours_of(ring.side), ring.size, ground.watcher));
}

std::vector<scene::PictureCorner> ring_on_picture(float x, float y, const Ring& ring, const Watcher& watcher) {
    enum Pass { LINE, BAND, FACE, PASSES };
    const Colours& colours = colours_of(ring.side);
    const float turned = ring.is_locked ? turned_by_now() : 0, across = watcher.across();
    std::vector<scene::PictureCorner> corners;
    const auto add = [&](float angle, float radius, int pass) {
        const float right = std::cos(angle) * radius, up = std::sin(angle) * radius;
        const Rgb colour = pass == LINE ? colours.line : pass == BAND ? colours.band : mix(colours.dark, colours.light, smooth(-.6f, .9f, up));
        corners.push_back({x + right * ring.size * across, y - up * ring.size, {(u8)(colour.r + .5f), (u8)(colour.g + .5f), (u8)(colour.b + .5f)}});
    };
    const float a_line = LINE_OF_DRAWINGS * (float)gpu_display().h / 240 / ring.size;
    for (int pass = LINE; pass < PASSES; pass++) {
        const float grown = pass == LINE ? LINE_WIDTH * a_line : pass == BAND ? BAND_WIDTH * a_line : 0;
        for (int piece = 0; piece < PIECES; piece++) {
            constexpr int STEPS = 12;
            const float middle = PI / 2 + turned + (float)piece * TAU / PIECES, half = HALF_ARC + grown, inner = INNER - grown, outer = 1 + grown;
            for (int step = 0; step < STEPS; step++) {
                const float from = middle - half + 2 * half * (float)step / STEPS, to = from + 2 * half / STEPS;
                add(from, inner, pass); add(from, outer, pass); add(to, outer, pass);
                add(from, inner, pass); add(to, outer, pass); add(to, inner, pass);
            }
            constexpr float TIP_GROWS = 1.96f, SIDE_GROWS = 1.58f;   // so that the line is as wide along the arrow's slanting sides
            const float way = middle + PI / PIECES, tip = ARROW_TIP - TIP_GROWS * grown, back = ARROW_BACK + grown, side = ARROW_SIDE + SIDE_GROWS * grown;
            const float to_corner = std::hypot(back, side), aside = std::atan2(side, back);
            add(way, tip, pass); add(way - aside, to_corner, pass); add(way + aside, to_corner, pass);
        }
    }
    return corners;
}

void add_pointer(Shapes& shapes, V3 top, const Ring& ring) {
    static const Solid drop = make_drop();
    constexpr u32 ONE_BOB = 50;                    // vblanks
    constexpr float HANGS = .52f, BOBS = .09f, AHEAD_OF_RING = .6f;   // of the ring's size; an angle
    const float angle = turned_by_now() + AHEAD_OF_RING, cosine = std::cos(angle), sine = std::sin(angle), size = ring.size;
    const float height = top.y + size * (HANGS + BOBS * std::sin(effect_drawings::share_of_time(ONE_BOB) * TAU));
    const Placed placed = {&drop, [=](V3 p) {
        return V3{top.x + (cosine * p.x - sine * p.z) * size, height + p.y * size, top.z + (sine * p.x + cosine * p.z) * size};
    }};
    const std::vector<Painted> corners = outlined({placed}, colours_of(ring.side), size, shapes.watcher);
    shapes.begin(scene::Blend::PLAIN);
    for (size_t i = 0; i + 2 < corners.size(); i += 3) shapes.add(corners[i].at, corners[i + 1].at, corners[i + 2].at, corners[i].colour);
}

// ---------------------------------------------------------------- marks on the picture
const mark_drawings::Strips& corners(Side side) {
    const u32 colour = side == Side::NOBODYS ? 0xF6C81C : side == Side::OTHERS ? 0xDC2A20 : side == Side::OWN ? 0x8CD4F6 : 0xE6ECEE;
    constexpr float POINTS = mark_drawings::POINTS, WIDE = .85f, HIGH = .8f, DOT = .35f / 32;   // the drawing's lines are a little inside
    const auto draw = [&](VecPic& picture, float x, float y) { hd_corners(picture, x, y, POINTS * WIDE, POINTS * HIGH, POINTS * DOT, colour); };
    return mark_drawings::drawing_of("corners " + std::to_string(colour), POINTS * 1.2f, draw);
}

const mark_drawings::Strips& life_bar(float full, int colour) {
    constexpr int STEPS = 32;                      // so many drawings are enough
    const int step = std::clamp((int)(full * STEPS), 0, STEPS);
    const auto draw = [&](VecPic& picture, float x, float y) { hd_unit_bar(picture, x, y, mark_drawings::POINTS, (float)step / STEPS, colour); };
    return mark_drawings::drawing_of("bar " + std::to_string(step) + " " + std::to_string(colour), mark_drawings::POINTS / 2.f, draw);
}

} // namespace aim_drawings
