// scene_dust.cpp - puffs of dust round a crate that has landed (scene_dust.h): balls that go through each other, drawn as one
// body with one outline
#include "scene_dust.h"
#include "game/hd/effects/effect_shapes.h"
#include "game/battle/memory/game_records.h"
#include <algorithm>
#include <cmath>

extern u64 g_dbg_frames;                     // sched.cpp: vblanks

namespace scene {
namespace {

using effect_shapes::Rgb, effect_shapes::Shapes, effect_shapes::TAU, effect_shapes::V3, effect_shapes::Watcher, effect_shapes::hex;

struct Landing { u32 crate; u64 at; };
std::vector<Landing> s_landings;
constexpr u64 SEEN_FOR = 34;                   // vblanks

struct Ball { V3 middle; float radius; };

// ---------------------------------------------------------------- balls as one body
// They are flattened. All is worked out where they are still round, with the height stretched as much, and flattened at the end
class Balls {
public:
    Balls(Shapes& shapes, const std::vector<Ball>& balls);
    void add_outline(Rgb colour, float wide);      // in lines of a picture of 240
    void add_bodies();                             // without what is within another ball
private:
    static constexpr float FLAT = .85f;
    struct Round {
        V3 middle;
        float radius;
        V3 to_eye, right, up;                      // three axes, the first towards who looks
        float seen_to;                             // the angle from the first at which its surface turns away from the eye
        int sides;
        V3 at_angle(float off, int side) const;    // from its middle: so far off the first axis, on that of its sides
    };
    struct Cut { V3 way; float from; };            // beyond that plane it is within another ball
    static V3 flattened(V3 at) { return {at.x, at.y * FLAT, at.z}; }
    std::vector<Cut> cuts_of(const Round& one) const;
    void add_piece(const Round& one, std::vector<V3> corners, const std::vector<Cut>& cuts);

    Shapes& shapes_;
    std::vector<Round> rounds_;                    // the farthest first
};

Balls::Balls(Shapes& shapes, const std::vector<Ball>& balls) : shapes_(shapes) {
    const V3 eye = {shapes.watcher.eye.x, shapes.watcher.eye.y / FLAT, shapes.watcher.eye.z};
    for (const Ball& ball : balls) {
        constexpr V3 NEARLY_UP = {0, 1, 0.01f};
        constexpr float SIDES_A_LINE = 2.2f;
        constexpr int LEAST_SIDES = 12, MOST_SIDES = 40;
        const V3 middle = {ball.middle.x, ball.middle.y / FLAT, ball.middle.z};
        const V3 to_eye = effect_shapes::unit(eye - middle), right = effect_shapes::unit(cross(to_eye, NEARLY_UP));
        const float seen_to = std::acos(std::clamp(ball.radius / std::max(ball.radius + 1, len(eye - middle)), 0.f, 1.f));
        const int sides = std::clamp((int)(ball.radius / shapes.watcher.lines(ball.middle, 1) * SIDES_A_LINE) + 8, LEAST_SIDES, MOST_SIDES);
        rounds_.push_back({middle, ball.radius, to_eye, right, cross(right, to_eye), seen_to, sides});
    }
    std::sort(rounds_.begin(), rounds_.end(), [&](const Round& a, const Round& b) { return len(a.middle - eye) > len(b.middle - eye); });
}

V3 Balls::Round::at_angle(float off, int side) const {
    const float round = TAU * (float)(side % sides) / (float)sides;
    return to_eye * std::cos(off) + (right * std::cos(round) + up * std::sin(round)) * std::sin(off);
}

void Balls::add_outline(Rgb colour, float wide) {
    for (const Round& one : rounds_) {
        const float radius = one.radius + shapes_.watcher.lines(flattened(one.middle), wide);
        const auto rim = [&](int side) { return flattened(one.middle + one.at_angle(one.seen_to, side) * radius); };
        for (int side = 0; side < one.sides; side++) shapes_.add(flattened(one.middle), colour, rim(side), colour, rim(side + 1), colour);
    }
}

std::vector<Balls::Cut> Balls::cuts_of(const Round& one) const {
    constexpr float NOTHING = 1e-3f;
    std::vector<Cut> cuts;
    for (const Round& other : rounds_) {
        const V3 way = other.middle - one.middle;
        const float apart = len(way);
        if (&other == &one || apart >= one.radius + other.radius || (apart < NOTHING && &other < &one)) continue;
        cuts.push_back({way, (dot(way, way) + one.radius * one.radius - other.radius * other.radius) / 2});
    }
    return cuts;
}

// Four or three corners of its surface, from its middle: what the planes leave of them
void Balls::add_piece(const Round& one, std::vector<V3> corners, const std::vector<Cut>& cuts) {
    for (const Cut& cut : cuts) {
        std::vector<V3> left;
        for (size_t i = 0; i < corners.size(); i++) {
            const V3 here = corners[i], next = corners[(i + 1) % corners.size()];
            const float beyond = dot(here, cut.way) - cut.from, next_beyond = dot(next, cut.way) - cut.from;
            if (beyond <= 0) left.push_back(here);
            if ((beyond < 0 && next_beyond > 0) || (beyond > 0 && next_beyond < 0)) left.push_back(here + (next - here) * (beyond / (beyond - next_beyond)));
        }
        corners.swap(left);
    }
    const auto look = [](V3 from_middle) {
        static const Rgb SAND[4] = {hex(0xa8743e), hex(0xd2a062), hex(0xecc68c), hex(0xfff0cc)};
        const V3 out = effect_shapes::unit({from_middle.x, from_middle.y / FLAT, from_middle.z});
        return effect_shapes::ramp(SAND, .92f * (.5f + .5f * dot(out, effect_shapes::LIGHT)));
    };
    const auto at = [&](V3 from_middle) { return flattened(one.middle + from_middle); };
    for (size_t i = 2; i < corners.size(); i++)
        shapes_.add(at(corners[0]), look(corners[0]), at(corners[i - 1]), look(corners[i - 1]), at(corners[i]), look(corners[i]));
}

void Balls::add_bodies() {
    for (const Round& one : rounds_) {
        const std::vector<Cut> cuts = cuts_of(one);
        const int rings = std::max(3, one.sides / 4);
        const auto corner = [&](int ring, int side) { return one.at_angle(one.seen_to * (float)ring / (float)rings, side) * one.radius; };
        for (int ring = 0; ring < rings; ring++)
            for (int side = 0; side < one.sides; side++) {
                std::vector<V3> corners = {corner(ring, side), corner(ring + 1, side), corner(ring + 1, side + 1)};
                if (ring) corners.push_back(corner(ring, side + 1));
                add_piece(one, std::move(corners), cuts);
            }
    }
}

// ---------------------------------------------------------------- the dust
// The puffs go outwards and grow, then shrink one after the other. gone: 0 as the crate lands, 1 when nothing is left
std::vector<Ball> puffs(V3 on_ground, float gone) {
    constexpr int PUFFS = 10;
    constexpr float SIZE = 330, WHOLE_UP_TO = .25f, SMALLEST = .015f, HIGH = .7f;   // of the size, of a puff's radius
    effect_shapes::Chance chance(6);
    std::vector<Ball> balls;
    for (int i = 0; i < PUFFS; i++) {
        const float angle = (float)i * TAU / PUFFS, lasts = .7f + chance() * .3f, full = .8f + chance() * .4f;
        const float shrinking = gone < WHOLE_UP_TO ? 0 : (gone - WHOLE_UP_TO) / (1 - WHOLE_UP_TO) / lasts;
        const float radius = SIZE * effect_shapes::lin(.12f, .26f, effect_shapes::ease(gone * 2)) * full * std::clamp(1 - shrinking * shrinking, 0.f, 1.f);
        const float away = SIZE * effect_shapes::lin(.45f, 1.05f, effect_shapes::ease(gone));
        if (radius > SMALLEST * SIZE) balls.push_back({on_ground + V3{std::cos(angle) * away, radius * HIGH, std::sin(angle) * away}, radius});
    }
    return balls;
}

// How far the dust of that crate is, 1 when it has none
float dust_gone(u32 the_crate) {
    for (const Landing& landing : s_landings)
        if (landing.crate == the_crate && g_dbg_frames - landing.at < SEEN_FOR) return (float)(g_dbg_frames - landing.at) / SEEN_FOR;
    return 1;
}

} // namespace

void note_landing(u32 the_crate) {
    const auto is_past = [&](const Landing& landing) { return landing.crate == the_crate || g_dbg_frames - landing.at > SEEN_FOR; };
    s_landings.erase(std::remove_if(s_landings.begin(), s_landings.end(), is_past), s_landings.end());
    s_landings.push_back({the_crate, g_dbg_frames});
}

void add_dust(const Scene& scene, Drawing& drawing) {
    constexpr float DARK_LINE = 1.16f, LIGHT_LINE = .65f;   // round all the puffs, in lines of a picture of 240
    constexpr u32 ITS_DUST = 128;                  // a number that none of the crate's parts has
    if (s_landings.empty()) return;
    const Watcher watcher(scene.camera);
    for (const Thing& thing : scene.things) {
        if (thing.kind != KIND_CRATE || thing.is_only_shadow) continue;
        const float gone = dust_gone(thing.at);
        if (gone >= 1) continue;
        const float x = thing::x(thing.at), z = thing::z(thing.at);
        const V3 on_ground = {x, effect_shapes::ground_under(x, z), z};
        // each half round the crate by itself, for the farther one is behind it
        const std::vector<Ball> all = puffs(on_ground, gone);
        const V3 to_eye = watcher.eye - on_ground;
        for (const bool is_near : {false, true}) {
            std::vector<Ball> half;
            std::copy_if(all.begin(), all.end(), std::back_inserter(half), [&](const Ball& ball) {
                const V3 way = ball.middle - on_ground;
                return (way.x * to_eye.x + way.z * to_eye.z >= 0) == is_near;
            });
            if (half.empty()) continue;
            Shapes shapes(watcher);
            shapes.begin(Blend::PLAIN);
            Balls balls(shapes, half);
            balls.add_outline(hex(0x7a4e24), DARK_LINE);
            balls.add_outline(hex(0xfff0cc), LIGHT_LINE);
            balls.add_bodies();
            const V3 middle = half.front().middle;
            const float place[3] = {middle.x, -middle.y, middle.z};
            for (Triangles& triangles : shapes.all) drawing.see_through({thing.at, ITS_DUST + is_near}, place, std::move(triangles));
        }
    }
}

} // namespace scene
