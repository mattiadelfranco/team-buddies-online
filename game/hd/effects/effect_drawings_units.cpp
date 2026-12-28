// effect_drawings_units.cpp - how the lights round a unit look: its shield, the rays behind a mighty one, the ring that runs along
// a body (effect_drawings.h)
#include "effect_drawings.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace effect_drawings {

using namespace effect_shapes;
using scene::Blend;

namespace {

// ---------------------------------------------------------------- a dome of glass
// A corner of it, and how much it faces who looks: 1 straight, 0 at its edge as it is seen, below 0 it is turned away
struct Glass { V3 at; float faces; };
using GlassPiece = std::vector<Glass>;

// What of a piece faces the watcher more, or less, than that
GlassPiece part_of(const GlassPiece& piece, float limit, bool more) {
    const auto inside = [&](const Glass& corner) { return more ? corner.faces - limit : limit - corner.faces; };
    GlassPiece part;
    for (size_t i = 0; i < piece.size(); i++) {
        const Glass &here = piece[i], &next = piece[(i + 1) % piece.size()];
        const float from = inside(here), to = inside(next);
        if (from >= 0) part.push_back(here);
        if ((from < 0) != (to < 0)) {
            const float share = from / (from - to);
            part.push_back({here.at + (next.at - here.at) * share, lin(here.faces, next.faces, share)});
        }
    }
    return part;
}

class Dome {
public:
    explicit Dome(const Shield& shield) : shield_(shield) {
        constexpr int LOW_STEPS = 8, HIGH_STEPS = 26;
        constexpr float LOW = .30f, WIDE = .88f, HIGH = 1.10f, LOW_ANGLE = .34f;
        // LOW, WIDE, HIGH: of its size, up to where it grows wider, how wide it is and how high over that
        const auto add = [&](float along, float up) { outline_.push_back({along * shield.size, up * shield.size}); };
        for (int i = 0; i <= LOW_STEPS; i++) {
            const float angle = -LOW_ANGLE * (1 - (float)i / LOW_STEPS);
            add(WIDE * std::cos(angle), LOW + LOW / std::sin(LOW_ANGLE) * std::sin(angle));
        }
        for (int i = 1; i <= HIGH_STEPS; i++) {
            const float angle = (float)i / HIGH_STEPS * PI / 2;
            add(WIDE * std::cos(angle), LOW + HIGH * std::sin(angle));
        }
    }
    void add_to(Shapes& shapes) {
        for (size_t level = 0; level + 1 < outline_.size(); level++)
            for (int side = 0; side < SIDES; side++) {
                const Glass a = corner(shapes, level, side), b = corner(shapes, level, side + 1);
                const Glass c = corner(shapes, level + 1, side + 1), d = corner(shapes, level + 1, side);
                sort({a, b, c});
                sort({a, c, d});
            }
        for (int step = 1; step <= STEPS; step++) {
            if (glass_[step].empty()) continue;
            shapes.begin(Blend::COVERS, (float)step / STEPS);
            for (const GlassPiece& piece : glass_[step]) add_piece(shapes, piece, [&](const Glass& at) { return colour_of(at); });
        }
        constexpr Rgb PALE = {158, 230, 255}, DEEP = {8, 56, 143};
        shapes.begin(Blend::COVERS, .95f);
        for (const GlassPiece& piece : pale_edge_) add_piece(shapes, piece, [&](const Glass&) { return PALE; });
        shapes.begin(Blend::PLAIN);
        for (const GlassPiece& piece : dark_edge_) add_piece(shapes, piece, [&](const Glass&) { return DEEP; });
    }
private:
    static constexpr int SIDES = 72, STEPS = 24;   // STEPS: so many shares of what is behind it are told apart
    struct Point { float along, up; };

    Glass corner(const Shapes& shapes, size_t level, int side) const {
        const float angle = TAU * (float)(side % SIDES) / SIDES, cosine = std::cos(angle), sine = std::sin(angle);
        const Point here = outline_[level], before = outline_[level ? level - 1 : 0];
        const Point after = outline_[std::min(level + 1, outline_.size() - 1)];
        const float rise = after.up - before.up, narrows = before.along - after.along + (level + 1 == outline_.size() ? 1.f : 0.f);
        const V3 at = shield_.at + V3{here.along * cosine, here.up, here.along * sine};
        return {at, dot(unit({rise * cosine, narrows, rise * sine}), unit(shapes.watcher.eye - at))};
    }
    // How near its edge, as it is seen, a corner is: 0 to 1
    static float near_edge(const Glass& corner) { return smooth(.50f, 1, std::sqrt(std::max(0.f, 1 - corner.faces * corner.faces))); }
    // It hides more at its edge and at its foot, and all over when it is hit
    float covers(const Glass& corner) const {
        const float at_edge = lin(.16f, .62f, near_edge(corner)) + (shield_.is_hit ? .35f : 0);
        const float at_foot = lin(.62f, .16f, smooth(.10f, .62f, (corner.at.y - shield_.at.y) / shield_.size));
        return std::clamp(std::max(at_edge, at_foot), 0.f, 1.f);
    }
    Rgb colour_of(const Glass& corner) const {
        const Rgb blue = mix({76, 189, 247}, {13, 107, 219}, near_edge(corner));
        return shield_.is_hit ? mix(blue, {191, 242, 255}, .6f) : blue;
    }
    // To the glass, or to the pale and the dark line at its edge
    void sort(const GlassPiece& piece) {
        static const float PALE_FROM = std::sqrt(1 - .95f * .95f), DARK_FROM = std::sqrt(1 - .986f * .986f);
        const GlassPiece seen = part_of(piece, 0, true);
        if (seen.size() < 3) return;
        if (const GlassPiece glass = part_of(seen, PALE_FROM, true); glass.size() >= 3) {
            float sum = 0;
            for (const Glass& corner : glass) sum += covers(corner);
            glass_[(size_t)std::lround(sum / (float)glass.size() * STEPS)].push_back(glass);
        }
        const GlassPiece edge = part_of(seen, PALE_FROM, false);
        if (edge.size() < 3) return;
        pale_edge_.push_back(part_of(edge, DARK_FROM, true));
        dark_edge_.push_back(part_of(edge, DARK_FROM, false));
    }
    template <class Colour> static void add_piece(Shapes& shapes, const GlassPiece& piece, const Colour& colour) {
        for (size_t i = 2; i < piece.size(); i++)
            shapes.add(piece[0].at, colour(piece[0]), piece[i - 1].at, colour(piece[i - 1]), piece[i].at, colour(piece[i]));
    }

    const Shield& shield_;
    std::vector<Point> outline_;                   // from its foot to its top
    std::array<std::vector<GlassPiece>, STEPS + 1> glass_;
    std::vector<GlassPiece> pale_edge_, dark_edge_;
};

} // namespace

void add_shield(Shapes& shapes, const Shield& shield) { Dome(shield).add_to(shapes); }

void add_shield_foot(Shapes& ground, const Shield& shield) {
    struct Band { float from, to; Rgb colour; float covers; };
    static const Band BANDS[] = {{.30f, .83f, hex(0x2f9df0), .22f}, {.83f, .90f, hex(0xa6e6ff), 1}, {.90f, .94f, hex(0x083a8c), 1}};
    for (const Band& band : BANDS)
        add_ground_band(ground, shield.at, band.from * shield.size, band.to * shield.size, layer(band.colour, band.covers));
}

// The game's picture is a square one: the port's is a round light with a ray up and one down
void add_rays(Shapes& shapes, V3 at, float size, Rgb colour) {
    static const std::vector<LightStep> STEPS = {{0, 31}, {.19f, 30}, {.25f, 28}, {.31f, 24}, {.375f, 18},
                                                 {.44f, 12}, {.53f, 6}, {.63f, 2}, {.72f, 0}};
    constexpr float FULL = 16;                     // of the lights above: as bright as the game's
    constexpr int QUARTER = 8, SIDES = 4 * QUARTER;
    static const float FROM_RAY[QUARTER] = {0, 4, 9, 15, 23, 36, 53, 72};   // degrees: closer together where it is pointed
    if (shapes.watcher.misses(at, size)) return;
    const Watcher::Card card = shapes.watcher.card_at(at);
    V3 way[SIDES];
    for (int side = 0; side < SIDES; side++) {
        const int quarter = side / QUARTER, step = side % QUARTER;
        const bool goes_back = quarter % 2;        // towards a ray, not away from it
        const float from_ray = !goes_back ? FROM_RAY[step] : step ? FROM_RAY[QUARTER - step] : 90;
        const float angle = ((float)quarter * 90 + (goes_back ? 90 - from_ray : from_ray)) * PI / 180;
        const float off_ray = from_ray / 9, off_side = (90 - from_ray) / 9;
        const float reach = size * (1 + .36f * std::exp(-off_ray * off_ray) + .06f * std::exp(-off_side * off_side));
        way[side] = (card.right * std::sin(angle) + card.up * std::cos(angle)) * reach;
    }
    shapes.begin(Blend::ADDED);
    for (size_t step = 0; step + 1 < STEPS.size(); step++) {
        const LightStep &in = STEPS[step], &out = STEPS[step + 1];
        const Rgb light_in = bright(colour, in.lit / FULL), light_out = bright(colour, out.lit / FULL);
        for (int side = 0; side < SIDES; side++) {
            const V3 a = way[side], b = way[(side + 1) % SIDES];
            shapes.add(at + a * in.far_, light_in, at + a * out.far_, light_out, at + b * out.far_, light_out);
            if (step) shapes.add(at + a * in.far_, light_in, at + b * out.far_, light_out, at + b * in.far_, light_in);
        }
    }
}

void add_ring_of_light(Shapes& shapes, const LightRing& ring) {
    static const LightStep STEPS[] = {{.70f, 0}, {.80f, .22f}, {.92f, .50f}, {.97f, .42f}, {1.02f, 0}};
    constexpr int SIDES = 40;
    const auto way = [&](int side) {
        const float angle = (float)(side % SIDES) * TAU / SIDES;
        return ring.one_way * std::cos(angle) + ring.other_way * std::sin(angle);
    };
    shapes.begin(Blend::ADDED);
    for (int side = 0; side < SIDES; side++) for (size_t step = 0; step + 1 < std::size(STEPS); step++) {
        const LightStep &in = STEPS[step], &out = STEPS[step + 1];
        const V3 a = way(side), b = way(side + 1);
        const Rgb light_in = bright(ring.colour, 2 * in.lit), light_out = bright(ring.colour, 2 * out.lit);
        shapes.add(ring.at + a * in.far_, light_in, ring.at + a * out.far_, light_out, ring.at + b * out.far_, light_out);
        shapes.add(ring.at + a * in.far_, light_in, ring.at + b * out.far_, light_out, ring.at + b * in.far_, light_in);
    }
}

} // namespace effect_drawings
