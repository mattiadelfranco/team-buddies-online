// effect_drawings_clouds.cpp - how smoke, explosions, waves, beams, jets of fire and flying pieces look (effect_drawings.h)
#include "effect_drawings.h"
#include "game/hd/ground/hd_world.h"
#include <algorithm>
#include <cmath>

extern u64 g_dbg_frames;                           // next_frame.cpp: vblanks

namespace effect_drawings {

using namespace effect_shapes;
using scene::Blend;

float share_of_time(u32 vblanks) { return (float)(g_dbg_frames % vblanks) / (float)vblanks; }

namespace {

const Rgb WHITE_LIGHT = {255, 255, 255};
// Four colours each, from the darkest to the lightest
const Rgb FIRE[4] = {hex(0xe8541a), hex(0xff8a24), hex(0xffc23c), hex(0xfff2b4)}, PALE[4] = {hex(0xb9aa98), hex(0xd2c6b4), hex(0xe6dccb), hex(0xfff6e4)},
          CLOUDY[4] = {hex(0x8f8a86), hex(0xc3bdb6), hex(0xe6e0d6), hex(0xfffaf0)}, SOOTY[4] = {hex(0x0e0d0d), hex(0x1c1a19), hex(0x2e2b29), hex(0x46423f)},
          HOT[4] = {hex(0xffa51c), hex(0xffc22e), hex(0xffdc5c), hex(0xfff3b0)};
const Rgb FIRE_RIM = hex(0xd8480c);

constexpr float EXPLOSION_IS_SEEN = .72f;          // of the size the game gives it

float falls(float t, float power) { return std::pow(std::max(0.f, 1 - t), power); }   // 1 to 0
V3 across_seen(const Watcher& watcher, V3 at, V3 way) { return unit(cross(way, watcher.eye - at)); }   // to the side of a line there, as it is seen

} // namespace

// ---------------------------------------------------------------- smoke
void add_smoke(Shapes& shapes, V3 at, const Smoke& smoke) {
    constexpr int BALLS = 5, SIDES = 32;
    const float covers = smoke.of == Smoke::SOOT ? .85f * (1 - smoke.gone) : .50f * falls(smoke.gone, 1.2f);
    const float grown = smoke.is_grown ? .5f : smoke.gone, size = smoke.size * .95f;
    if (covers < .01f || size < 4) return;

    Chance chance(smoke.seed);
    std::vector<Ball> balls;
    for (int i = 0; i < BALLS; i++) {
        const float angle = (float)i * TAU / BALLS + chance() * 1.2f, radius = size * lin(.24f, .40f, ease(grown * 2)) * (.8f + chance() * .4f);
        const float away = size * lin(.14f, .42f, ease(grown)), up = (chance() - .4f) * .4f * size;
        balls.push_back({at + V3{std::cos(angle) * away, up, std::sin(angle) * away}, radius});
    }
    Rgb gas[4];
    for (int i = 0; i < 4; i++) {
        const float white = .10f + .12f * (float)i, light = 150 + 32 * (float)i;
        gas[i] = {light * lin(smoke.hue.r, 1, white), light * lin(smoke.hue.g, 1, white), light * lin(smoke.hue.b, 1, white)};
    }
    add_veil(shapes, at, widest(at, balls), balls, SIDES, [&](float share, float light) {
        switch (smoke.of) {
        case Smoke::GAS: return veiled(gas, gas[0], covers, share, light);
        case Smoke::FIRE: return veiled(FIRE, FIRE_RIM, covers * 1.3f, share, light);
        case Smoke::SOOT: return veiled(SOOTY, SOOTY[0], covers, share, light);
        default: return veiled(CLOUDY, hex(0xb8b2aa), covers, share, light);
        }
    });
}

// ---------------------------------------------------------------- explosions
void add_explosion(Shapes& shapes, V3 at, float size, float gone) {   // fire, then pale smoke in the same balls
    constexpr float NOTHING_LEFT_AT = .62f, STARTS_TO_FADE = .35f;
    constexpr int AROUND = 6, SIDES = 56;
    const float t = gone / NOTHING_LEFT_AT, scale = size * EXPLOSION_IS_SEEN;
    if (t >= 1) return;
    const float left = t < STARTS_TO_FADE ? 1 : 1 - std::pow((t - STARTS_TO_FADE) / (1 - STARTS_TO_FADE), 1.3f);
    const float hot = std::clamp(1 - (gone - .30f) / .16f, 0.f, 1.f);

    Chance chance(11);
    const V3 middle = at + V3{0, size * lin(.35f, .62f, ease(gone)), 0};
    std::vector<Ball> balls;
    for (int i = 0; i < AROUND; i++) {
        const bool is_low = i % 2;
        const float angle = (float)i * TAU / AROUND + .3f + (chance() - .5f) * .7f, large = .66f + chance() * .5f;
        const float radius = scale * lin(.24f, .46f, ease(t * 2)) * large * (1 - .35f * std::clamp((t - .5f) * 2, 0.f, 1.f));
        const float away = scale * lin(.10f, .62f, ease(t * 1.3f)) * (is_low ? 1 : .7f), up = (is_low ? -.16f : .26f) * scale * ease(t * 2) + t * .22f * scale;
        balls.push_back({middle + V3{std::cos(angle) * away, up, std::sin(angle) * away}, radius});
    }
    balls.push_back({middle + V3{0, .1f * scale, 0}, scale * lin(.36f, .52f, ease(t * 2))});
    add_veil(shapes, middle, widest(middle, balls), balls, SIDES, [&](float share, float light) {
        return over(veiled(PALE, hex(0x8a7564), .66f * left * (1 - hot), share, light), veiled(FIRE, FIRE_RIM, .86f * left * hot, share, light));
    });
}

void add_scorch(Shapes& ground, V3 at, float size, float gone, const Spread& spread, float ring_gone_at) {
    const float burnt = .34f * ease(gone * 5) * (1 - std::clamp((gone - .45f) / .55f, 0.f, 1.f));
    add_ground_mark(ground, at, {size * EXPLOSION_IS_SEEN * 1.05f, hex(0x2a1a0c), burnt, spread.ring, .029f * spread.farthest, hex(0xfff0c4),
                                 gone < ring_gone_at ? .50f * falls(gone / ring_gone_at, 1.2f) : 0});
}

// ---------------------------------------------------------------- waves
namespace {
// The disc and the ring of each, in the order of WaveOf
const struct { Rgb disc, ring; } WAVES[] = {{hex(0x2f8df2), hex(0xa8e4ff)}, {hex(0xa24cf0), hex(0xeac4ff)}, {hex(0x5fd02c), hex(0xd4ff9a)}, {hex(0x6fd0f4), hex(0xeefcff)}, {hex(0xe8e2d2), hex(0xffffff)}};
}

void add_wave_ball(Shapes& shapes, V3 at, WaveOf of, float size, float gone) {
    const float radius = size * lin(.2f, .5f, ease(gone * 2)), covers = .42f * (1 - gone / .6f);
    if (covers <= 0 || radius < 2) return;
    const Rgb disc = WAVES[of].disc, colours[4] = {disc, disc, WAVES[of].ring, WHITE_LIGHT};
    const V3 middle = at + V3{0, radius * .7f, 0};
    add_veil(shapes, middle, radius * 1.05f, {{middle, radius}}, 40, [&](float share, float light) { return veiled(colours, disc, covers, share, light); });
}

void add_wave_ring(Shapes& ground, V3 at, WaveOf of, const Spread& spread, float gone) {
    add_ground_mark(ground, at, {spread.ring, WAVES[of].disc, .24f * (1 - gone), spread.ring, .034f * spread.farthest, WAVES[of].ring, .75f * falls(gone, .8f)});
}

// ---------------------------------------------------------------- beams
namespace {
// The glow and the bright thread in it, in the order of BeamOf
const struct { Rgb glow, thread; } BEAMS[] = {{hex(0xff1c0c), hex(0xffc8a8)}, {hex(0x4a96ff), hex(0xe2f2ff)}, {hex(0x3c9cff), hex(0xeefaff)}, {hex(0x4cdc20), hex(0xe4ffc0)}, {hex(0xe838f0), hex(0xfff0ff)}};

// One of the lines of a beam: a bright thread in a glow, gone softly at its ends
struct Strand { int seed; float wide, bright, white; };   // seed: of its corners, 0 straight; white: how bright its thread is
void add_strand(Shapes& shapes, BeamOf of, const Beam& beam, const Strand& strand) {
    static const float ACROSS[] = {-1, -.62f, -.34f, -.16f, 0, .16f, .34f, .62f, 1}, COVERS[] = {0, .20f, .52f, .90f, 1, .90f, .52f, .20f, 0},
                       HEART[] = {0, 0, .10f, .80f, 1, .80f, .10f, 0, 0};
    constexpr int CORNERS = 7, PIECES = 28, PIECES_A_CORNER = PIECES / CORNERS;
    const float radius = beam.width * beam.bright, length = len(beam.to - beam.from);
    const V3 side = across_seen(shapes.watcher, beam.from, (beam.to - beam.from) * (1 / length));
    float off[CORNERS + 1] = {};                   // how far each corner lies aside, by turns to one side and the other
    if (strand.seed) {
        Chance chance(strand.seed);
        for (int i = 1; i < CORNERS; i++) off[i] = (i % 2 ? 1.f : -1.f) * beam.width * (1.6f + chance() * 2.4f);
    }
    std::vector<V3> middles;
    for (int i = 0; i <= PIECES; i++) {
        const int corner = std::min(i / PIECES_A_CORNER, CORNERS - 1);
        const float aside = lin(off[corner], off[corner + 1], (float)(i - PIECES_A_CORNER * corner) / PIECES_A_CORNER);
        middles.push_back(beam.from + (beam.to - beam.from) * ((float)i / PIECES) + side * aside);
    }
    SoftNet net(PIECES + 1, std::size(ACROSS));
    const float runs = (float)(g_dbg_frames % 4000) * .11f;
    for (int i = 0; i <= PIECES; i++) {
        const float t = (float)i / PIECES, end = std::min(.30f, 3 * radius / length), there = smooth(0, end * .3f, t) * (1 - smooth(1 - end, 1, t));
        const float flow = .90f + .10f * std::sin((t * length / (9 * radius) - runs) * TAU);
        const V3 along = middles[(size_t)std::min(i + 1, PIECES)] - middles[(size_t)std::max(i - 1, 0)], middle = middles[(size_t)i];
        const V3 out = across_seen(shapes.watcher, middle, along) * (radius * strand.wide * lin(.45f, 1, there));
        for (size_t k = 0; k < std::size(ACROSS); k++) {
            const float white = strand.white * HEART[k];
            Soft look = layer(mix(BEAMS[of].glow, BEAMS[of].thread, white), COVERS[k] * there * flow * strand.bright * lin(.35f, 1, beam.bright));
            look.covers *= lin(.90f, .60f, white); // the rest is light added
            net.at((size_t)i, k) = {middle + out * ACROSS[k], look};
        }
    }
    shapes.add_soft(net.triangles());
}
bool is_too_small(const Beam& beam) { return beam.width * beam.bright < 2 || len(beam.to - beam.from) < 1; }
} // namespace

void add_beam(Shapes& shapes, BeamOf of, const Beam& beam) {
    if (is_too_small(beam)) return;
    if (beam.jagged) add_strand(shapes, of, beam, {beam.jagged + 31, 1.6f, .50f, .25f});
    add_strand(shapes, of, beam, {beam.jagged, 2.6f, .92f, beam.jagged ? 1 : of == LASER ? .3f : .8f});
}

void add_streak(Shapes& shapes, const Beam& beam) {
    static const float ACROSS[] = {-1, -.45f, 0, .45f, 1}, WHITE_OF[] = {0, .92f, 1, .92f, 0};
    if (is_too_small(beam)) return;
    const V3 side = across_seen(shapes.watcher, beam.from, beam.to - beam.from) * (beam.width * beam.bright);
    SoftNet net(2, std::size(ACROSS));
    for (size_t k = 0; k < std::size(ACROSS); k++) {
        const Soft look = layer(WHITE_LIGHT, WHITE_OF[k] * beam.bright);
        net.at(0, k) = {beam.from + side * ACROSS[k], look};
        net.at(1, k) = {beam.to + side * ACROSS[k], look};
    }
    shapes.add_soft(net.triangles());
}

void add_beam_light(Shapes& shapes, V3 at, BeamOf of, float size) {
    static const float FAR_[] = {0, .20f, .38f, .58f, .80f, 1}, COVERS[] = {.95f, .85f, .55f, .26f, .08f, 0}, HEART[] = {1, .8f, .25f, 0, 0, 0};
    std::vector<SoftStep> steps;
    for (size_t i = 0; i < std::size(FAR_); i++) steps.push_back({FAR_[i], layer(mix(BEAMS[of].glow, BEAMS[of].thread, HEART[i]), COVERS[i])});
    add_soft_disc(shapes, at, shapes.watcher.card_at(at), size * 1.1f, steps, 24);
}

// ---------------------------------------------------------------- fire that flies
void add_flame_jet(Shapes& shapes, V3 from, V3 to, float width) {   // blue where it leaves, then yellow with a red border, thin where it ends
    static const float ACROSS[] = {-1, -.70f, -.36f, 0, .36f, .70f, 1}, COVERS[] = {0, .50f, .92f, 1, .92f, .50f, 0};
    constexpr int PIECES = 26;
    constexpr float WAVES_LONG = 8;                // the length of the jet, in the measure its swelling is told in
    const V3 way = to - from;
    if (len(way) < 1) return;
    const V3 side = across_seen(shapes.watcher, from, way);
    const float clock = (float)(g_dbg_frames % 4000) * .5f;
    SoftNet net(PIECES + 1, std::size(ACROSS));
    for (int i = 0; i <= PIECES; i++) {
        const float t = (float)i / PIECES, along = t * WAVES_LONG, runs = along - clock;
        const float opens = along < 1 ? lin(.10f, .5f, along) : lin(.5f, 2.3f, std::min(1.f, (along - 1) / 5));
        const float swells = (3 + 1.6f * std::sin(runs * TAU / WAVES_LONG) + std::min(along, 5.f)) / 4;
        const float wide = 1.5f * width * lin(opens, swells, smooth(.5f, 4, along) * .5f), sway = width * .22f * smooth(.1f, .8f, t) * std::sin(runs * TAU / 5.3f);
        const float covers = smooth(0, .03f, t) * (1 - smooth(.80f, 1, t)) * lin(.72f, .88f, smooth(.1f, .4f, t));
        const float hot = smooth(.10f, .26f, t), old = smooth(.55f, 1, t);
        for (size_t k = 0; k < std::size(ACROSS); k++) {
            const float inside = COVERS[k] * COVERS[k];
            const Rgb blue = mix({40, 96, 255}, {190, 220, 255}, inside);
            const Rgb flame = mix(mix({255, 112, 14}, {226, 58, 10}, old), mix({255, 240, 150}, {255, 176, 48}, old), inside);
            Soft look = layer(mix(blue, flame, hot), covers * COVERS[k]);
            look.covers *= .80f;                   // the rest is light added
            net.at((size_t)i, k) = {from + way * t + side * (sway + wide * ACROSS[k]), look};
        }
    }
    shapes.add_soft(net.triangles());
}

void add_fireball(Shapes& shapes, V3 at, V3 way, float size) {
    const float flickers = std::sin(share_of_time(24) * TAU);
    const V3 to_eye = unit(shapes.watcher.eye - at), side = unit(cross(way, to_eye)) * (.24f * size), behind = at - way * (.2f * size);
    shapes.begin(Blend::PLAIN);
    const Rgb body = hex(0xfb6b1b);
    add_jets(shapes, {drop_jet(at, way, .42f * size, (1.9f + .2f * flickers) * size), drop_jet(behind + side, way, .28f * size, (1.35f - .15f * flickers) * size),
                      drop_jet(behind - side, way, .28f * size, (1.35f + .15f * flickers) * size)},
             16, {[&](V3) { return body; }, hex(0x8a1c06), hex(0xffb23e), 8, 4.6f});
    const V3 heart = at + to_eye * (.5f * size);
    add_jets(shapes, {drop_jet(heart, way, .27f * size, 1.05f * size)}, 14,
             {[&](V3 place) { return ramp(HOT, std::clamp(1 - len(place - heart) / (.6f * size), 0.f, 1.f)); }, hex(0xd2500c), hex(0xfff0a0), 5.4f, 3});
}

// ---------------------------------------------------------------- pieces of what blew up
void add_shard(Shapes& shapes, const Shard& shard) {
    // the haze it leaves behind, one puff a step, which cools
    static const struct { Rgb middle, rim; } TRAIL[] = {{hex(0xffe08a), hex(0xff9a2a)}, {hex(0xffb648), hex(0xe8641c)}, {hex(0xf08a3a), hex(0xb0583a)}, {hex(0xb08468), hex(0x8a7a70)}, {hex(0x8c8480), hex(0x7c7672)}};
    for (int i = std::min((int)shard.steps, (int)std::size(TRAIL)) - 1; i >= 0; i--) {
        const float back = (float)(i + 1);
        add_haze(shapes, shard.at - shard.speed * back - V3{0, 16 * back, 0}, 125 - 16 * (float)i, TRAIL[i].middle, TRAIL[i].rim, .62f - .10f * (float)i);
    }
    // the piece: six corners by chance, turned by its steps, both as the game has them (ENG 8008A570)
    const auto part = [&](u32 shift, u32 most) { return (float)(shard.chance >> shift & most); };
    constexpr u32 ASIDE = 63, UP = 127;
    Lump lump{{{32 - part(7, ASIDE), 128 + part(0, UP), 32 + part(4, ASIDE)}, {-32 - part(6, ASIDE), 128 + part(4, UP), -32 - part(3, ASIDE)},
               {32 + part(5, ASIDE), 128 + part(8, UP), -32 - part(2, ASIDE)}, {-32 - part(4, ASIDE), -128 - part(1, UP), 32 + part(7, ASIDE)},
               {32 - part(5, ASIDE), -128 - part(2, UP), -32 - part(8, ASIDE)}, {32 + part(6, ASIDE), -128 - part(3, UP), 32 + part(9, ASIDE)}}, 3};
    constexpr float FULL_TURN = 4096;
    const float steps = (float)shard.steps, chance = (float)shard.chance;
    const float about_x = (steps * 256 + chance) * TAU / FULL_TURN, about_y = (steps * 64 + chance * 16) * TAU / FULL_TURN, about_z = (steps * 128 + chance * 256) * TAU / FULL_TURN;
    for (V3& corner : lump.corners) {
        V3 p = corner;
        p = {p.x * std::cos(about_z) - p.y * std::sin(about_z), p.x * std::sin(about_z) + p.y * std::cos(about_z), p.z};
        p = {p.x * std::cos(about_y) + p.z * std::sin(about_y), p.y, p.z * std::cos(about_y) - p.x * std::sin(about_y)};
        corner = shard.at + V3{p.x, p.y * std::cos(about_x) - p.z * std::sin(about_x), p.y * std::sin(about_x) + p.z * std::cos(about_x)};
    }
    shapes.begin(Blend::PLAIN);
    add_lump(shapes, lump, {std::max(shard.colour.r, 44.f), std::max(shard.colour.g, 40.f), std::max(shard.colour.b, 40.f)});   // a burnt one still shows its sides
}

// ---------------------------------------------------------------- on the map's edge
namespace {
// A band round `at` on one of the planes. What would be under the ground lies on it
struct Band { float inner, outer; Rgb inside, outside; };
void add_band(Shapes& shapes, V3 at, EdgePlane plane, const Band& band, int sides) {
    const V3 first = plane == ALONG_Z ? V3{0, 0, 1} : V3{1, 0, 0}, second = plane == FLAT ? V3{0, 0, 1} : V3{0, 1, 0};
    const auto place = [&](float radius, int side) {
        const float angle = (float)side * TAU / (float)sides;
        return at + first * (radius * std::cos(angle)) + second * (radius * std::sin(angle));
    };
    SoftNet net(2, (size_t)sides + 1);
    for (int side = 0; side <= sides; side++) {
        net.at(0, (size_t)side) = {place(band.inner, side), {band.inside, 0}};
        net.at(1, (size_t)side) = {place(band.outer, side), {band.outside, 0}};
    }
    std::vector<SoftCorner> corners = cut_where_ground_bends(net.triangles());
    for (SoftCorner& corner : corners) corner.at.y = std::max(corner.at.y, ground_under(corner.at.x, corner.at.z));
    for (size_t i = 0; i + 2 < corners.size(); i += 3)
        shapes.add(corners[i].at, corners[i].look.colour, corners[i + 1].at, corners[i + 1].look.colour, corners[i + 2].at, corners[i + 2].look.colour);
}
} // namespace

// One thin ring, as wide as the middle of the game's band, that fades as it grows. Pale on dark and on colours; between two
// bluish lines, to be seen on snow and on a pale sky too
void add_edge_ring(Shapes& shapes, V3 at, EdgePlane plane, float radius, float gone, bool on_snow) {
    constexpr int SIDES = 128;
    const float left = 1 - smooth(.25f, 1.05f, gone), one_line = shapes.watcher.lines(at, 1), half = std::max(20.f, one_line), line = std::max(10.f, one_line * .6f);
    const Rgb pale = on_snow ? hex(0x86ccf6) : WHITE_LIGHT, blue = on_snow ? hex(0x2f8fd6) : hex(0x7dbbe6);
    const auto band = [&](float inner, float outer, Rgb colour, float covers) {
        shapes.begin(Blend::COVERS, covers * left);
        add_band(shapes, at, plane, {radius + inner, radius + outer, colour, colour}, SIDES);
    };
    band(-half - line, -half, blue, .6f);
    band(-half, half, pale, .75f);
    band(half, half + line, blue, .6f);
}

void add_light_band(Shapes& shapes, V3 at, EdgePlane plane, const LightBand& band) {
    shapes.begin(band.takes_away ? Blend::TAKEN_AWAY : Blend::ADDED);
    add_band(shapes, at, plane, {band.inner, band.outer, {0, 0, 0}, band.colour}, 96);
}

} // namespace effect_drawings
