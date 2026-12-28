// effect_drawings_sprites.cpp - how the lights, sparks, flames and small things that face the camera look, and what goes round
// a unit (effect_drawings.h)
#include "effect_drawings.h"
#include "hd_world.h"
#include <algorithm>
#include <cmath>

namespace effect_drawings {

using namespace effect_shapes;
using hd::Power;
using scene::Blend;
using Card = Watcher::Card;

namespace {

const Rgb BLACK = {0, 0, 0}, WHITE_LIGHT = {255, 255, 255}, INK = {13, 13, 14};

Card card_of(const Shapes& shapes, const Sprite& sprite) { return shapes.watcher.card_at(sprite.at, sprite.turned); }
Rgb lit(const Sprite& sprite, float share) { return bright(sprite.colour, 2 * share); }   // at 1 as bright as the game's
Blend blend_of(const Sprite& sprite) { return sprite.mix == Sprite::TAKEN_AWAY ? Blend::TAKEN_AWAY : Blend::ADDED; }
V3 on_card(const Sprite& sprite, const Card& card, float x, float y) { return sprite.at + card.right * (sprite.size * x) + card.up * (sprite.size * y); }
V3 at_angle(V3 middle, const Card& card, float angle, float radius) { return middle + card.right * (radius * std::cos(angle)) + card.up * (radius * std::sin(angle)); }

// Blue light added to green ground looks green: such a light covers what is behind it, white in the middle
bool is_cold_light(const Sprite& sprite) { return sprite.mix == Sprite::ADDED && sprite.colour.b > 1.3f * sprite.colour.r && sprite.colour.b * 1.2f >= sprite.colour.g; }
Soft cold_light(const Sprite& sprite, float share) {
    const Rgb colour = lit(sprite, .5f);
    const float most = std::max({colour.r, colour.g, colour.b, 1.f});
    const Rgb hue = mix(bright(colour, 255 / most), {120, 190, 255}, .5f);
    return layer(mix(hue, WHITE_LIGHT, smooth(.6f, 1, share)), 1.3f * share * std::min(1.f, 2 * most / 255));
}
void add_cold_light(Shapes& shapes, const Sprite& sprite, const Card& card, float radius, const std::vector<LightStep>& steps, int sides) {
    std::vector<SoftStep> soft;
    for (const LightStep& step : steps) soft.push_back({step.far_, cold_light(sprite, step.lit)});
    add_soft_disc(shapes, sprite.at, card, radius, soft, sides);
}

} // namespace

// ---------------------------------------------------------------- lights
void add_glow(Shapes& shapes, const Sprite& sprite) {   // bright for half of its way
    static const std::vector<LightStep> STEPS = {{0, 1}, {.30f, .95f}, {.48f, .80f}, {.62f, .58f}, {.76f, .30f}, {.89f, .09f}, {1, 0}};
    constexpr int SIDES = 24;
    if (shapes.watcher.misses(sprite.at, sprite.size)) return;
    const Card card = card_of(shapes, sprite);
    if (is_cold_light(sprite)) { add_cold_light(shapes, sprite, card, sprite.size, STEPS, SIDES); return; }
    shapes.begin(blend_of(sprite));
    add_light(shapes, sprite.at, card, sprite.size, STEPS, lit(sprite, 1), SIDES);
}

void add_sparkle(Shapes& shapes, const Sprite& sprite) {   // a small star of four straight points in a faint light
    static const std::vector<LightStep> STEPS = {{0, .50f}, {.30f, .34f}, {.62f, .10f}, {1, 0}};
    constexpr int SIDES = 12, CORNERS = 8;
    constexpr float LIGHT_SIZE = .72f;
    if (shapes.watcher.misses(sprite.at, sprite.size)) return;
    const Card card = card_of(shapes, sprite);
    const auto corner = [&](int i) { return at_angle(sprite.at, card, (float)i * TAU / CORNERS, sprite.size * (i % 2 ? .20f : i % 4 == 0 ? .52f : .80f)); };
    if (is_cold_light(sprite)) {
        add_cold_light(shapes, sprite, card, sprite.size * LIGHT_SIZE, STEPS, SIDES);
        std::vector<SoftCorner> star;
        const auto look = [&](int i) { return cold_light(sprite, i % 2 ? .8f : .4f); };
        for (int i = 0; i < CORNERS; i++) star.insert(star.end(), {{sprite.at, cold_light(sprite, 1)}, {corner(i), look(i)}, {corner(i + 1), look(i + 1)}});
        shapes.add_soft(star);
        return;
    }
    shapes.begin(blend_of(sprite));
    add_light(shapes, sprite.at, card, sprite.size * LIGHT_SIZE, STEPS, lit(sprite, 1), SIDES);
    const auto look = [&](int i) { return lit(sprite, i % 2 ? .55f : .12f); };
    for (int i = 0; i < CORNERS; i++) shapes.add(sprite.at, lit(sprite, 1), corner(i), look(i), corner(i + 1), look(i + 1));
}

void add_scrap(Shapes& shapes, const Sprite& sprite) {
    constexpr int CORNERS = 10;
    if (shapes.watcher.misses(sprite.at, sprite.size)) return;
    const Card card = card_of(shapes, sprite);
    const auto corner = [&](int i) { return at_angle(sprite.at, card, PI / 2 + (float)i * TAU / CORNERS, sprite.size * (i % 2 ? .47f : .98f)); };
    const auto look = [&](int i) { return lit(sprite, i % 2 ? .92f : .72f); };
    shapes.begin(sprite.mix == Sprite::HIDES ? Blend::PLAIN : blend_of(sprite));
    for (int i = 0; i < CORNERS; i++) shapes.add(sprite.at, lit(sprite, 1), corner(i), look(i), corner(i + 1), look(i + 1));
}

void add_leaf(Shapes& shapes, const Sprite& sprite) {   // two halves folded along the middle, from the tip at the lower left
    static const float HALF[][2] = {{-.5f, 0}, {-.12f, .24f}, {.22f, .20f}, {.5f, 0}};   // along the leaf, and out from the fold
    constexpr float LENGTH = 34.f / 16, INK_LONGER = 1.14f, INK_WIDER = 1.30f;
    if (shapes.watcher.misses(sprite.at, sprite.size * 1.2f)) return;
    const Card card = card_of(shapes, sprite);
    const auto half = [&](float side, float longer, float wider, Rgb colour) {
        const auto corner = [&](int i) {
            const float along = HALF[i][0] * longer * LENGTH, out = HALF[i][1] * wider * side * LENGTH;
            return on_card(sprite, card, .03f + .64f * along + .77f * out, .06f + .77f * along - .64f * out);
        };
        shapes.add(corner(0), corner(1), corner(2), colour);
        shapes.add(corner(0), corner(2), corner(3), colour);
    };
    shapes.begin(Blend::PLAIN);
    for (const float side : {-1.f, 1.f}) half(side, INK_LONGER, INK_WIDER, INK);
    half(-1, 1, 1, {10, 164, 68});
    half(1, 1, 1, {74, 200, 92});
}

void add_drop(Shapes& shapes, const Sprite& sprite) {   // its point to the right of the picture
    constexpr int CORNERS = 20;
    static const LightStep RINGS[] = {{.55f, .70f}, {.92f, .42f}, {1, 0}};
    if (shapes.watcher.misses(sprite.at, sprite.size)) return;
    const Card card = card_of(shapes, sprite);
    const V3 middle = on_card(sprite, card, -.30f, 0);
    const auto corner = [&](int i, float share) {
        const float angle = (float)i * TAU / CORNERS, x = .86f * std::cos(angle) + .30f;
        const float y = .74f * std::sin(angle) * std::pow(std::fabs(std::sin(angle / 2)), 1.4f);
        return middle + card.right * (sprite.size * x * share) + card.up * (sprite.size * y * share);
    };
    shapes.begin(blend_of(sprite));
    for (int i = 0; i < CORNERS; i++) {
        const Rgb heart = lit(sprite, RINGS[0].lit);
        shapes.add(middle, lit(sprite, .85f), corner(i, RINGS[0].far_), heart, corner(i + 1, RINGS[0].far_), heart);
        for (size_t ring = 0; ring + 1 < std::size(RINGS); ring++) {
            const LightStep &in = RINGS[ring], &out = RINGS[ring + 1];
            const Rgb inner = lit(sprite, in.lit), outer = lit(sprite, out.lit);
            shapes.add(corner(i, in.far_), inner, corner(i, out.far_), outer, corner(i + 1, out.far_), outer);
            shapes.add(corner(i, in.far_), inner, corner(i + 1, out.far_), outer, corner(i + 1, in.far_), inner);
        }
    }
}

void add_spray(Shapes& shapes, const Sprite& sprite) {   // fine drops in a thin mist
    static const std::vector<LightStep> MIST = {{0, .26f}, {.45f, .24f}, {.75f, .13f}, {1, 0}}, DROP = {{0, .75f}, {1, .40f}};
    constexpr int DROPS = 14;
    if (shapes.watcher.misses(sprite.at, sprite.size)) return;
    const Card card = card_of(shapes, sprite);
    shapes.begin(blend_of(sprite));
    add_light(shapes, sprite.at, card, sprite.size * .95f, MIST, lit(sprite, 1), 16);
    Chance chance(sprite.seed);
    for (int i = 0; i < DROPS; i++) {
        const float angle = (float)i * TAU / DROPS + chance() * .4f, away = sprite.size * lin(.20f, .86f, (float)(i * 5 % DROPS) / (DROPS - 1));
        const float radius = sprite.size * lin(.035f, .085f, chance());
        add_light(shapes, at_angle(sprite.at, card, angle, away), card, radius, DROP, lit(sprite, 1), 8);
    }
}

void add_heart(Shapes& shapes, const Sprite& sprite) {   // lighter up and to the left
    constexpr int CORNERS = 36;
    static const float RINGS[] = {0, .55f, .93f, 1};
    const size_t LAST = std::size(RINGS) - 1;
    if (shapes.watcher.misses(sprite.at, sprite.size)) return;
    const Card card = card_of(shapes, sprite);
    const auto corner = [&](int i, size_t ring) {
        const float angle = (float)i * TAU / CORNERS, sine = std::sin(angle), scale = .057f;
        const float x = 16 * sine * sine * sine, y = 13 * std::cos(angle) - 5 * std::cos(2 * angle) - 2 * std::cos(3 * angle) - std::cos(4 * angle);
        return on_card(sprite, card, scale * x * RINGS[ring], scale * (y * RINGS[ring] + 1));
    };
    const Rgb full = lit(sprite, .5f);
    const auto look = [&](int i, size_t ring) {
        if (ring == LAST) return BLACK;
        const float light = .5f + .5f * std::cos((float)i * TAU / CORNERS + .8f) * RINGS[ring];
        return Rgb{full.r * lin(.80f, 1, light), full.g * lin(.12f, .38f, light * light), full.b * lin(.14f, .34f, light * light)};
    };
    shapes.begin(Blend::ADDED);
    for (int i = 0; i < CORNERS; i++) for (size_t ring = 0; ring < LAST; ring++) {
        shapes.add(corner(i, ring), look(i, ring), corner(i, ring + 1), look(i, ring + 1), corner(i + 1, ring + 1), look(i + 1, ring + 1));
        if (ring) shapes.add(corner(i, ring), look(i, ring), corner(i + 1, ring + 1), look(i + 1, ring + 1), corner(i + 1, ring), look(i + 1, ring));
    }
}

void add_pop(Shapes& shapes, const Sprite& sprite) {   // five arcs between five points, bright inside and gone at both borders
    constexpr int ARCS = 5, PIECES = 10;
    static const LightStep BANDS[] = {{-.13f, 0}, {-.055f, .8f}, {.055f, .8f}, {.13f, 0}};
    if (shapes.watcher.misses(sprite.at, sprite.size)) return;
    const Card card = card_of(shapes, sprite);
    const auto place = [&](int arc, int piece, size_t band) {
        const float t = (float)piece / PIECES, from_middle = 2 * t - 1, begins = PI / 2 + (float)arc * TAU / ARCS, ends = begins + TAU / ARCS;
        const float radius = 1 - .30f * (1 - from_middle * from_middle) + BANDS[band].far_ * (1 - .75f * std::fabs(from_middle));
        return on_card(sprite, card, lin(std::cos(begins), std::cos(ends), t) * radius, lin(std::sin(begins), std::sin(ends), t) * radius);
    };
    shapes.begin(blend_of(sprite));
    for (int arc = 0; arc < ARCS; arc++) for (int piece = 0; piece < PIECES; piece++) for (size_t band = 0; band + 1 < std::size(BANDS); band++) {
        const Rgb inner = lit(sprite, BANDS[band].lit), outer = lit(sprite, BANDS[band + 1].lit);
        shapes.add(place(arc, piece, band), inner, place(arc, piece, band + 1), outer, place(arc, piece + 1, band + 1), outer);
        shapes.add(place(arc, piece, band), inner, place(arc, piece + 1, band + 1), outer, place(arc, piece + 1, band), inner);
    }
}

void add_burst(Shapes& shapes, const Sprite& sprite) {
    static const LightStep RINGS[] = {{0, 1}, {.30f, .85f}, {.58f, .50f}, {.82f, .18f}, {1, 0}};
    constexpr int PIECES = 20;
    constexpr float WIDE = 62 * PI / 180;          // to each side of straight up
    if (shapes.watcher.misses(sprite.at, sprite.size)) return;
    const Card card = card_of(shapes, sprite);
    const float covers = .80f * std::min(1.f, lit(sprite, .5f).r / 128);
    const V3 foot = on_card(sprite, card, 0, -.78f);
    SoftNet net(std::size(RINGS), PIECES + 1);
    for (size_t ring = 0; ring < std::size(RINGS); ring++) for (int piece = 0; piece <= PIECES; piece++) {
        const float across = (float)piece / PIECES, angle = lin(-WIDE, WIDE, across);
        const float ragged = 1.62f - .22f * std::fabs(std::sin(angle * 4.1f + (float)sprite.seed)) - .28f * std::fabs(std::sin(angle));
        const float inside = 1 - smooth(.72f, 1, std::fabs(across - .5f) * 2), radius = RINGS[ring].far_ * sprite.size * ragged;
        net.at(ring, (size_t)piece) = {foot + card.right * (radius * std::sin(angle)) + card.up * (radius * std::cos(angle)),
                                       layer(mix({255, 238, 170}, {226, 178, 84}, RINGS[ring].far_), covers * RINGS[ring].lit * inside)};
    }
    shapes.add_soft(net.triangles());
}

// ---------------------------------------------------------------- things
void add_buddy_bit(Shapes& shapes, const Sprite& sprite) {   // a lump in the buddy's colour, or burnt
    if (shapes.watcher.misses(sprite.at, sprite.size)) return;
    const Card card = card_of(shapes, sprite);
    const V3 to_eye = unit(shapes.watcher.eye - sprite.at);
    Chance chance(sprite.seed);
    Lump lump;
    for (int i = 0; i < 8; i++) {                  // four corners in front and four behind, between those
        const bool is_front = i < 4;
        const float angle = ((float)(i % 4) + (is_front ? 0 : .5f) + (chance() - .5f) * .5f) * TAU / 4, radius = .66f + .24f * chance();
        lump.corners.push_back(on_card(sprite, card, radius * std::cos(angle), radius * .84f * std::sin(angle)) + to_eye * (sprite.size * (is_front ? .34f : -.30f)));
    }
    const Rgb colour = lit(sprite, 1);
    shapes.begin(Blend::PLAIN);
    add_lump(shapes, lump, {std::max(colour.r, 44.f), std::max(colour.g, 40.f), std::max(colour.b, 40.f)});   // a burnt one still shows its sides
}

namespace {
Rgb halo_of(Power what) {
    switch (what) {
    case hd::HEART: case hd::BASE_REPAIR: return hex(0xff9fb0);
    case hd::SHIELD: case hd::TELEPORTER: case hd::SUPER_VISION: return hex(0x9fe4ff);
    default: return hex(0xffe27a);
    }
}
}

void add_risen(Shapes& shapes, const Sprite& sprite, Power what) {   // the same solid as on the ground, smaller as the game's fades
    const Rgb half = lit(sprite, .5f);
    const float size = sprite.size * .92f * smooth(0, .55f, half.g / 128 + half.r / 128);
    if (size < 3) return;
    add_haze(shapes, sprite.at, size * 1.9f, hex(0xfff6d0), halo_of(what), .40f);
    shapes.begin(Blend::PLAIN);
    add_power_up(shapes, what, sprite.at, size, shapes.watcher.eye - sprite.at);
}

// ---- figures with a line around them: capsules and discs, all their lines first
namespace {
struct Stroke { float x0, y0, x1, y1, radius0, radius1; Rgb colour; bool has_line; };   // in halves of the picture, up is more
const Rgb BONE = hex(0xece8de), BONE_LOW = hex(0xb9b3a8), HOLE = hex(0x1c1a1e), FLEECE = hex(0xf4f2ee), FLEECE_LOW = hex(0xd8d6d2), BLOOD = hex(0xc83a3a), LAND = hex(0x54b83a);
const std::vector<Stroke> FIGURES[] = {            // in the order of Figure
    {{-.42f, .20f, -.80f, .66f, .07f, .07f, BONE_LOW, true}, {-.86f, .62f, -.86f, .62f, .10f, .10f, BONE, true}, {-.74f, .76f, -.74f, .76f, .10f, .10f, BONE, true},
     {.42f, .20f, .80f, .66f, .07f, .07f, BONE_LOW, true}, {.86f, .62f, .86f, .62f, .10f, .10f, BONE, true}, {.74f, .76f, .74f, .76f, .10f, .10f, BONE, true},
     {-.36f, -.46f, -.78f, -.78f, .07f, .07f, BONE_LOW, true}, {-.86f, -.74f, -.86f, -.74f, .10f, .10f, BONE, true}, {-.74f, -.86f, -.74f, -.86f, .10f, .10f, BONE, true},
     {.36f, -.46f, .78f, -.78f, .07f, .07f, BONE_LOW, true}, {.86f, -.74f, .86f, -.74f, .10f, .10f, BONE, true}, {.74f, -.86f, .74f, -.86f, .10f, .10f, BONE, true},
     {0, -.02f, 0, -.56f, .10f, .10f, BONE_LOW, true}, {-.34f, -.10f, .34f, -.10f, .085f, .085f, BONE, true}, {-.38f, -.32f, .38f, -.32f, .085f, .085f, BONE, true},
     {-.28f, -.54f, .28f, -.54f, .085f, .085f, BONE, true}, {-.10f, .50f, .10f, .50f, .40f, .40f, BONE, true}, {-.17f, .18f, .17f, .18f, .12f, .12f, BONE, true},
     {-.12f, .60f, .02f, .66f, .20f, .16f, WHITE_LIGHT, false}, {-.20f, .44f, -.20f, .48f, .12f, .12f, HOLE, false}, {.20f, .44f, .20f, .48f, .12f, .12f, HOLE, false},
     {0, .27f, 0, .29f, .045f, .045f, HOLE, false}, {-.10f, .10f, -.10f, .16f, .014f, .014f, HOLE, false}, {0, .10f, 0, .16f, .014f, .014f, HOLE, false},
     {.10f, .10f, .10f, .16f, .014f, .014f, HOLE, false}},
    {{-.44f, -.30f, -.44f, -.30f, .36f, .36f, FLEECE_LOW, true}, {.42f, -.32f, .42f, -.32f, .38f, .38f, FLEECE_LOW, true}, {0, -.42f, 0, -.42f, .36f, .36f, FLEECE_LOW, true},
     {-.36f, .24f, -.36f, .24f, .40f, .40f, FLEECE, true}, {.32f, .28f, .32f, .28f, .42f, .42f, FLEECE, true}, {0, .06f, 0, .06f, .44f, .44f, hex(0xfaf9f6), true},
     {-.42f, .34f, -.36f, .40f, .14f, .14f, WHITE_LIGHT, false}, {.28f, .42f, .34f, .46f, .16f, .16f, WHITE_LIGHT, false},
     {-.50f, -.42f, -.44f, -.40f, .10f, .10f, BLOOD, false}, {.10f, -.56f, .18f, -.54f, .10f, .10f, BLOOD, false}, {.52f, -.12f, .56f, -.08f, .08f, .08f, BLOOD, false}},
    {{-.80f, -.78f, -.20f, -.16f, .09f, .15f, hex(0xf0e6dc), true}, {-.86f, -.68f, -.86f, -.68f, .12f, .12f, hex(0xf0e6dc), true}, {-.12f, -.08f, .30f, .30f, .34f, .56f, hex(0xe98c9a), true},
     {-.02f, .02f, .32f, .32f, .24f, .42f, hex(0xc84a5e), false}, {.30f, .34f, .40f, .42f, .17f, .17f, hex(0xf6e4c8), false}, {.34f, .37f, .36f, .39f, .08f, .08f, hex(0xc8a878), false}},
    {{0, 0, 0, 0, .90f, .90f, hex(0x2a6cf0), true}, {-.20f, .26f, -.10f, .34f, .46f, .40f, hex(0x5a96ff), false}, {.10f, .50f, .34f, .30f, .20f, .26f, LAND, false},
     {.22f, .06f, .30f, -.34f, .24f, .14f, LAND, false}, {-.56f, .10f, -.50f, -.18f, .14f, .20f, LAND, false}, {-.30f, -.62f, -.18f, -.66f, .10f, .08f, LAND, false}}};
}

void add_figure(Shapes& shapes, const Sprite& sprite, Figure figure) {
    constexpr int CORNERS = 18, OF_AN_END = CORNERS / 2;
    if (shapes.watcher.misses(sprite.at, sprite.size * 1.1f)) return;
    const Card card = card_of(shapes, sprite);
    const float line = shapes.watcher.lines(sprite.at, hd_ink()) / sprite.size;
    shapes.begin(Blend::PLAIN);
    for (const bool is_line : {true, false}) for (const Stroke& stroke : FIGURES[figure]) {
        if (is_line && !stroke.has_line) continue;
        const float along = std::atan2(stroke.y1 - stroke.y0, stroke.x1 - stroke.x0), grown = is_line ? line : 0;
        const auto corner = [&](int i) {           // half a circle at its end, then half a one at its beginning
            const bool is_end = i % CORNERS < OF_AN_END;
            const float angle = along + (is_end ? -PI / 2 : PI / 2) + (float)(i % OF_AN_END) * PI / (OF_AN_END - 1), radius = (is_end ? stroke.radius1 : stroke.radius0) + grown;
            return on_card(sprite, card, (is_end ? stroke.x1 : stroke.x0) + radius * std::cos(angle), (is_end ? stroke.y1 : stroke.y0) + radius * std::sin(angle));
        };
        const V3 middle = on_card(sprite, card, (stroke.x0 + stroke.x1) / 2, (stroke.y0 + stroke.y1) / 2);
        for (int i = 0; i < CORNERS; i++) shapes.add(middle, corner(i), corner(i + 1), is_line ? INK : stroke.colour);
    }
}

// ---------------------------------------------------------------- fire
void add_muzzle_flash(Shapes& shapes, const Sprite& sprite) {   // a star of straight sides, and a smaller one before it
    constexpr int CORNERS = 12;
    constexpr float LINES_A_DOT = 0.8f / 4.4f;     // the drawing's ink was 4.4 dots wide
    const V3 to_eye = unit(shapes.watcher.eye - sprite.at);
    const Card card = card_of(shapes, sprite);
    const float turned = (float)(sprite.seed % 7) * .15f;
    using Point = hd::P2;
    const auto add_star = [&](V3 middle, float radius, Rgb fill, Rgb dark, Rgb light) {
        Point corners[CORNERS];
        for (int i = 0; i < CORNERS; i++) {
            const float angle = turned + (float)i * TAU / CORNERS, away = i % 2 ? radius * .46f : radius;
            corners[i] = {away * std::cos(angle), away * std::sin(angle)};
        }
        const auto square_to = [](const Point& a, const Point& b) {   // the side between them, outwards
            const float length = std::hypot(b[0] - a[0], b[1] - a[1]);
            return Point{(b[1] - a[1]) / length, (a[0] - b[0]) / length};
        };
        const auto add_grown = [&](float grown, Rgb colour) {   // each corner goes out so that the sides are that far from where they were
            V3 out[CORNERS];
            for (int i = 0; i < CORNERS; i++) {
                const Point &here = corners[i], before = square_to(corners[(i + CORNERS - 1) % CORNERS], here), after = square_to(here, corners[(i + 1) % CORNERS]);
                const float away = grown / std::max(.35f, 1 + before[0] * after[0] + before[1] * after[1]);
                out[i] = middle + card.right * (here[0] + (before[0] + after[0]) * away) + card.up * (here[1] + (before[1] + after[1]) * away);
            }
            for (int i = 0; i < CORNERS; i++) shapes.add(middle, out[i], out[(i + 1) % CORNERS], colour);
        };
        add_grown(shapes.watcher.lines(middle, 6 * LINES_A_DOT), dark);
        add_grown(shapes.watcher.lines(middle, 3 * LINES_A_DOT), light);
        add_grown(0, fill);
    };
    shapes.begin(Blend::PLAIN);
    add_star(sprite.at, .8f * sprite.size, hex(0xff8f1c), hex(0x8a1c06), hex(0xffc24e));
    add_star(sprite.at + to_eye * (.3f * sprite.size), .42f * sprite.size, hex(0xffe27a), hex(0xd2500c), hex(0xfff6c8));
}

void add_flame(Shapes& shapes, const Flame& flame) {   // a slender see-through drop
    static const struct { float up, wide; } ROWS[] = {{0, 0}, {.06f, .62f}, {.15f, .90f}, {.27f, 1}, {.41f, .86f}, {.56f, .60f}, {.71f, .36f}, {.86f, .16f}, {1, 0}};
    static const float ACROSS[] = {-1, -.72f, -.38f, 0, .38f, .72f, 1}, COVERS[] = {0, .46f, .92f, 1, .92f, .46f, 0};
    constexpr float SEEN_FROM_AFAR = 240;          // no smaller than that when it burns low
    const float clock = TAU * (flame.picture + (float)flame.seed / 16), size = std::max(flame.size, SEEN_FROM_AFAR) * (flame.is_before ? 1 : 1.22f);
    if (shapes.watcher.misses(flame.at, size)) return;
    const Card card = shapes.watcher.card_at(flame.at);
    const float tall = size * (.76f + .08f * std::sin(clock)), wide = size * .20f;
    const float covers = smooth(0, .12f, flame.lived) * (1 - smooth(.80f, 1, flame.lived)) * (flame.is_before ? .80f : 1);
    const V3 foot = flame.at - card.up * (.46f * flame.size);
    SoftNet net(std::size(ROWS), std::size(ACROSS));
    for (size_t row = 0; row < std::size(ROWS); row++) {
        const float up = ROWS[row].up, sway = size * .085f * up * std::sqrt(up) * std::sin(clock - up * 4.2f);
        const float body = ROWS[row].wide == 0 ? 0 : covers * smooth(0, .20f, up + .04f) * (1 - .25f * smooth(.45f, 1, up));
        const float yellow = 1 - (flame.is_before ? smooth(.20f, .75f, up) : smooth(.50f, .95f, up));
        for (size_t k = 0; k < std::size(ACROSS); k++) {
            const Rgb red = mix({255, 128, 14}, {240, 72, 8}, smooth(.30f, .9f, up));
            Soft look = layer(mix(red, {255, 220, 88}, COVERS[k] * COVERS[k] * yellow), body * COVERS[k]);
            look.covers *= flame.is_before ? .80f : .92f;   // the rest is light added
            net.at(row, k) = {foot + card.up * (tall * up) + card.right * (sway + wide * ROWS[row].wide * ACROSS[k]), look};
        }
    }
    shapes.add_soft(net.triangles());
}

// ---------------------------------------------------------------- round a unit
void add_stars_round(Shapes& shapes, const Dizzy& dizzy) {
    constexpr int STARS = 5;
    constexpr u32 ONCE_ROUND = 100;                // vblanks
    const V3 to_eye = shapes.watcher.eye - dizzy.at;
    const float yaw = std::atan2(to_eye.x, -to_eye.z), clock = share_of_time(ONCE_ROUND) * TAU;
    const auto angle_of = [&](int star) { return (float)star * TAU / STARS + clock; };
    const auto how_near = [&](int star) { return std::cos(angle_of(star)) * to_eye.x + std::sin(angle_of(star)) * to_eye.z; };
    int far_first[STARS] = {0, 1, 2, 3, 4};
    std::sort(std::begin(far_first), std::end(far_first), [&](int one, int other) { return how_near(one) < how_near(other); });
    shapes.begin(Blend::PLAIN);
    for (const int star : far_first) {
        const float angle = angle_of(star), turned = yaw + .35f * std::sin(angle);
        const V3 aside = {std::cos(angle) * dizzy.radius, dizzy.height + .10f * dizzy.size * std::sin(angle * 2), std::sin(angle) * dizzy.radius};
        add_power_up(shapes, hd::STAR, dizzy.at + aside, dizzy.size * dizzy.share, {std::sin(turned), 0, -std::cos(turned)});
    }
}

void add_ice_block(Shapes& shapes, V3 at, float size, float tall) {   // clear, with flat sides
    static const struct { float radius, up; } RINGS[] = {{1.55f, -.02f}, {1.72f, .5f}, {1.5f, 2.5f}, {.95f, 3.75f}};
    constexpr int SIDES = 8, WALLS = 3;            // rows of flat sides, one between two rings
    const V3 eye = shapes.watcher.eye, middle = at + V3{0, 1.9f * size * tall, 0};
    const auto corner = [&](int ring, int side) {
        const bool is_odd = side & 1;
        const float angle = -((float)(side % SIDES) + .5f) * TAU / SIDES, radius = RINGS[ring].radius * (is_odd ? 1.06f : .96f) * size;
        return at + V3{radius * std::cos(angle), RINGS[ring].up * size * tall, radius * std::sin(angle)};
    };
    const auto add_face = [&](const std::vector<V3>& corners) {   // false: it is turned away
        V3 normal = unit(cross(corners[1] - corners[0], corners[2] - corners[0]));
        if (dot(normal, corners[0] - middle) < 0) normal = normal * -1;
        if (dot(normal, eye - corners[0]) <= 0) return false;
        const float light = .5f + .5f * dot(normal, LIGHT);
        const Rgb colour = mix({26, 117, 204}, mix({115, 209, 250}, {237, 252, 255}, smooth(.55f, 1, light)), smooth(.1f, .6f, light));
        shapes.begin(Blend::COVERS, lin(.62f, .34f, smooth(.2f, .6f, light)) + .22f * smooth(.8f, 1, light));
        for (size_t i = 2; i < corners.size(); i++) shapes.add(corners[0], corners[i - 1], corners[i], colour);
        return true;
    };
    bool is_seen[WALLS + 1][SIDES];                // the last row: the top, which is one face
    for (int wall = 0; wall < WALLS; wall++) for (int side = 0; side < SIDES; side++)
        is_seen[wall][side] = add_face({corner(wall, side), corner(wall, side + 1), corner(wall + 1, side + 1), corner(wall + 1, side)});
    std::vector<V3> top;
    for (int side = 0; side < SIDES; side++) top.push_back(corner(WALLS, side));
    std::fill(std::begin(is_seen[WALLS]), std::end(is_seen[WALLS]), add_face(top));

    // the edges of the faces that are seen: a dark line, then a thinner pale one
    shapes.begin(Blend::PLAIN);
    struct Line { float half_width, beyond; Rgb colour; };
    for (const Line& line : {Line{.058f, .04f, hex(0x1a6cae)}, Line{.034f, .02f, hex(0xeafaff)}}) {
        const auto add_edge = [&](V3 a, V3 b) {
            const V3 side = unit(cross(b - a, eye - a)) * (line.half_width * size), beyond = unit(b - a) * (line.beyond * size);
            shapes.add(a + side - beyond, b + side + beyond, b - side + beyond, line.colour);
            shapes.add(a + side - beyond, b - side + beyond, a - side - beyond, line.colour);
        };
        for (int side = 0; side < SIDES; side++) for (int ring = 0; ring <= WALLS; ring++) {
            if (ring < WALLS && (is_seen[ring][side] || is_seen[ring][(side + SIDES - 1) % SIDES])) add_edge(corner(ring, side), corner(ring + 1, side));
            if (is_seen[ring][side] || (ring && is_seen[ring - 1][side])) add_edge(corner(ring, side), corner(ring, side + 1));
        }
    }
}

} // namespace effect_drawings
