// scene_drawing.cpp - draws what was gathered of a view (scene_drawing.h)
#include "scene_drawing.h"
#include "game/hd/models/hd_order.h"
#include "game/hd/models/hd_solid.h"
#include "game/hd/models/hd_textured.h"
#include "game/hd/ground/hd_world.h"
#include <algorithm>
#include <cmath>
#include <iterator>

namespace scene {
namespace {

constexpr u32 AXES = 3, MOVE = 3;                // the column of a matrix that moves
constexpr double ONE = 4096;                     // the game's matrices count in this
constexpr double SMALLEST = 1e-12;               // no length is taken to be less, to divide by it
constexpr float NEAREST = 16;                    // the game's units before the camera where the picture begins
constexpr double LINE = 64;                      // so many of them the line around a thing may add to it

// The view's camera taken apart: the game's own matrix, which turns the world before the camera, without the picture's size in it
struct Eye { double m[AXES][AXES + 1]; float light[AXES]; };

Eye eye_of(const SceneCamera& camera) {
    Eye eye;
    for (u32 column = 0; column <= AXES; column++) {
        const double ahead = camera.m[2][column] * ONE;
        eye.m[0][column] = (camera.m[0][column] * ONE - ahead * camera.middle[0]) / (camera.reach * camera.wide);
        eye.m[1][column] = (camera.m[1][column] * ONE - ahead * camera.middle[1]) / camera.reach;
        eye.m[2][column] = ahead;
    }
    hd_model_light(eye.m, eye.light);
    return eye;
}

// From a thing's own axes to the camera's
Place before(const Eye& eye, const Place& place) {
    Place seen = {};
    for (u32 row = 0; row < AXES; row++) {
        seen.m[row][MOVE] = eye.m[row][MOVE];
        for (u32 column = 0; column <= AXES; column++)
            for (u32 k = 0; k < AXES; k++) seen.m[row][column] += eye.m[row][k] * place.m[k][column];
    }
    return seen;
}

float line_around() { return hd_ink() * (float)gpu_display().h / 240; }

HdBodySeen seen_by(const Eye& eye, const SceneCamera& camera, const Place& place) {
    HdBodySeen seen = {};
    const Place from_camera = before(eye, place);
    for (u32 row = 0; row < AXES; row++) {
        const double (&along)[AXES + 1] = from_camera.m[row];
        std::copy(std::begin(along), std::end(along), seen.m[row]);
        const double length = along[0] * along[0] + along[1] * along[1] + along[2] * along[2];
        seen.row[row] = (float)(1 / std::sqrt(std::max(length, SMALLEST)));
        seen.light[row] = eye.light[row];
    }
    const float line = line_around();
    seen.row[3] = std::max(1.5f * line / (float)camera.reach * seen.m[2][MOVE] * seen.row[2], 0.f);
    seen.screen[0] = (float)camera.middle[0];
    seen.screen[1] = (float)camera.middle[1];
    seen.screen[2] = (float)camera.reach;
    seen.screen[3] = (float)camera.wide;
    return seen;
}

// Where the camera is, by the axes of what it sees; false: it sees that squeezed flat, and there is no such place
bool camera_place(const HdBodySeen& seen, double (&place)[AXES]) {
    const auto& m = seen.m;
    const auto minor = [&](u32 row, u32 column) {   // the four numbers in neither, signed
        const u32 a = (row + 1) % AXES, b = (row + 2) % AXES, c = (column + 1) % AXES, d = (column + 2) % AXES;
        return (double)m[a][c] * m[b][d] - (double)m[a][d] * m[b][c];
    };
    const double volume = m[0][0] * minor(0, 0) + m[0][1] * minor(0, 1) + m[0][2] * minor(0, 2);
    if (std::fabs(volume) < SMALLEST) return false;
    for (u32 axis = 0; axis < AXES; axis++) {
        place[axis] = 0;
        for (u32 row = 0; row < AXES; row++) place[axis] -= minor(row, axis) / volume * m[row][MOVE];
    }
    return true;
}

double length_of(const Place& place, u32 axis) { return std::hypot(place.m[0][axis], place.m[1][axis], place.m[2][axis]); }

// How wide a line is in the world, at the distance of what is `seen`, to be on the picture as wide as those the game's models had
// around them there. The camera squeezes the picture's height, and the line with it: it starts out wider by as much
double line_in_world(const Eye& eye, const SceneCamera& camera, const HdBodySeen& seen) {
    const double* down = eye.m[1];
    const double squeezed = std::sqrt(down[0] * down[0] + down[1] * down[1] + down[2] * down[2]);
    const double on_picture = hd_ink() * gpu_display().h / 240;
    return on_picture * std::max((double)seen.m[2][MOVE], (double)NEAREST) / (camera.reach * squeezed);
}

u32 number_of(const Who& who) { return who.at ? who.at ^ (who.part + 1) << 2 : 0; }

// ---------------------------------------------------------------- triangles
// As the camera's matrix gives a corner: x and y times the distance, and the distance; and what goes along with it, colour first
struct Seen { double x, y, ahead; double with[8]; };
constexpr u32 ACROSS = 3, DOWN = 4, PLACE = 5;   // in `with`, behind the colour's three. The first two: in its picture; PLACE: where it is in the world, three

Seen seen_at(const SceneCamera& camera, const float (&place)[AXES]) {
    const auto along = [&](u32 row) {
        const double (&m)[AXES + 1] = camera.m[row];
        return m[0] * place[0] + m[1] * place[1] + m[2] * place[2] + m[MOVE];
    };
    Seen seen = {along(0), along(1), along(2), {}};
    std::copy(std::begin(place), std::end(place), seen.with + PLACE);
    return seen;
}
Seen seen_by(const SceneCamera& camera, const Corner& corner) {
    Seen seen = seen_at(camera, corner.at);
    std::copy(std::begin(corner.rgb), std::end(corner.rgb), seen.with);
    return seen;
}
Seen seen_by(const SceneCamera& camera, const PicturedCorner& corner) {
    Seen seen = seen_at(camera, corner.at);
    std::copy(std::begin(corner.rgb), std::end(corner.rgb), seen.with);
    seen.with[ACROSS] = corner.on.across;
    seen.with[DOWN] = corner.on.down;
    return seen;
}

Seen between(const Seen& a, const Seen& b, double share) {
    const auto mix = [&](double from, double to) { return from + (to - from) * share; };
    Seen seen = {mix(a.x, b.x), mix(a.y, b.y), mix(a.ahead, b.ahead), {}};
    for (u32 i = 0; i < std::size(seen.with); i++) seen.with[i] = mix(a.with[i], b.with[i]);
    return seen;
}

// Hands on what of the triangles is far enough ahead to be in the picture, three corners at a time: a triangle that begins
// nearer is cut there, into one or two
template <class AnyCorner, class Each> void each_seen(const SceneCamera& camera, const std::vector<AnyCorner>& corners, const Each& each) {
    constexpr double BEGINS = NEAREST / ONE;     // in the numbers of SceneCamera
    for (size_t first = 0; first + 2 < corners.size(); first += 3) {
        const Seen whole[3] = {seen_by(camera, corners[first]), seen_by(camera, corners[first + 1]), seen_by(camera, corners[first + 2])};
        if (whole[0].ahead >= BEGINS && whole[1].ahead >= BEGINS && whole[2].ahead >= BEGINS) {   // most of them
            each(whole[0], whole[1], whole[2]);
            continue;
        }
        Seen left[4];
        u32 count = 0;
        for (u32 i = 0; i < 3; i++) {
            const Seen &here = whole[i], &next = whole[(i + 1) % 3];
            const bool is_here = here.ahead >= BEGINS, is_next = next.ahead >= BEGINS;
            if (is_here) left[count++] = here;
            if (is_here != is_next) left[count++] = between(here, next, (BEGINS - here.ahead) / (next.ahead - here.ahead));
        }
        for (u32 i = 2; i < count; i++) each(left[0], left[i - 1], left[i]);
    }
}

// How what is half seen through is mixed
GpuDrawState mixed_in_way(HdMix way, const GpuDrawState& state) {
    GpuDrawState mixed = state;
    mixed.mix = way;
    return mixed;
}

u8 whole(double number) { return (u8)(number + 0.5); }

HdVertex plain_vertex(const Seen& seen) {
    return {(float)(seen.x / seen.ahead), (float)(seen.y / seen.ahead), (float)seen.ahead, whole(seen.with[0]), whole(seen.with[1]), whole(seen.with[2])};
}

// The same corner as the camera of a frame before saw it; one that was behind that camera is taken to have been where it is now
HdVertex plain_vertex_before(const SceneCamera& before, const Seen& now) {
    float place[AXES];
    std::copy_n(now.with + PLACE, AXES, place);
    Seen then = seen_at(before, place);
    if (then.ahead * ONE < NEAREST) return plain_vertex(now);
    std::copy_n(now.with, PLACE, then.with);
    return plain_vertex(then);
}

// ---------------------------------------------------------------- what is out of the picture
struct Picture { float left, top, right, bottom; }; // its edges, as the camera counts

Picture picture_of(float ox, float oy, const GpuDrawState& state) {
    return {(float)state.clip_x1 - ox, (float)state.clip_y1 - oy, (float)(state.clip_x2 + 1) - ox, (float)(state.clip_y2 + 1) - oy};
}

// All of them lie beyond one side of the picture, and so far that what is there could not come into it, or from it, in a frame of
// the game: the pictures in between do not look for it either (MOST_MOVED)
bool are_out_of_sight(const std::vector<HdVertex>& corners, const Picture& picture) {
    float left = corners[0].x, right = left, top = corners[0].y, bottom = top;
    for (const HdVertex& corner : corners) {
        left = std::min(left, corner.x);
        right = std::max(right, corner.x);
        top = std::min(top, corner.y);
        bottom = std::max(bottom, corner.y);
    }
    return right < picture.left - MOST_MOVED || left > picture.right + MOST_MOVED || bottom < picture.top - MOST_MOVED || top > picture.bottom + MOST_MOVED;
}

// The planes along the picture's sides, and the one where it begins before the camera: what lies wholly behind one of them is
// left out without a closer look, which is most of a map.
class Sides {
public:
    Sides(const Eye& eye, const SceneCamera& camera, const Picture& picture) {
        const double across = camera.reach * camera.wide, down = camera.reach;
        const double inside[SIDES][AXES] = {     // how much of the camera's x, y and depth: more than nothing inside
            {across, 0, camera.middle[0] - picture.left}, {-across, 0, picture.right - camera.middle[0]},
            {0, down, camera.middle[1] - picture.top}, {0, -down, picture.bottom - camera.middle[1]}, {0, 0, 1}};
        for (u32 side = 0; side < SIDES; side++) {
            double (&plane)[AXES + 1] = planes_[side];
            for (u32 column = 0; column <= AXES; column++) {
                plane[column] = 0;
                for (u32 row = 0; row < AXES; row++) plane[column] += inside[side][row] * eye.m[row][column];
            }
            const double length = std::sqrt(plane[0] * plane[0] + plane[1] * plane[1] + plane[2] * plane[2]);
            for (double& number : plane) number /= std::max(length, SMALLEST);
        }
    }

    bool leave_out(const HdSolid& model, const Place& place) const {
        const double (&m)[AXES][AXES + 1] = place.m;
        double size = 0, reach = 0;              // how large it is drawn, and how far it goes from where it stands
        for (u32 row = 0; row < AXES; row++) size += m[row][0] * m[row][0] + m[row][1] * m[row][1] + m[row][2] * m[row][2];
        for (u32 axis = 0; axis < AXES; axis++) {
            const double far_corner = std::fabs(model.mid[axis]) + model.half[axis];
            reach += far_corner * far_corner;
        }
        reach = std::sqrt(size * reach) + LINE;  // never less than it is: `size` is that of all three axes together
        for (const double (&plane)[AXES + 1] : planes_)
            if (plane[0] * m[0][MOVE] + plane[1] * m[1][MOVE] + plane[2] * m[2][MOVE] + plane[MOVE] < -reach) return true;
        return false;
    }
private:
    static constexpr u32 SIDES = 5;
    double planes_[SIDES][AXES + 1];
};

// All of its box lies beyond one side of the picture, or behind the camera
bool is_out_of_sight(const HdSolid& model, const HdBodySeen& seen, const Picture& picture) {
    enum { LEFT = 1, RIGHT = 2, ABOVE = 4, BELOW = 8, BEHIND = 16 };
    constexpr u32 CORNERS = 8;
    int beyond = LEFT | RIGHT | ABOVE | BELOW | BEHIND;
    for (u32 corner = 0; corner < CORNERS; corner++) {
        float at[AXES];
        for (u32 row = 0; row < AXES; row++) {
            at[row] = seen.m[row][MOVE];
            for (u32 k = 0; k < AXES; k++)
                at[row] += seen.m[row][k] * (model.mid[k] + (corner >> k & 1 ? 1.f : -1.f) * (model.half[k] + seen.row[3] * model.out));
        }
        const float ahead = at[2];
        const float x = seen.screen[0] * ahead + at[0] * seen.screen[2] * seen.screen[3], y = seen.screen[1] * ahead + at[1] * seen.screen[2];
        beyond &= (x < picture.left * ahead ? LEFT : 0) | (x > picture.right * ahead ? RIGHT : 0) | (y < picture.top * ahead ? ABOVE : 0) |
                  (y > picture.bottom * ahead ? BELOW : 0) | (ahead < NEAREST ? BEHIND : 0);
    }
    return beyond != 0;
}

} // namespace

void Drawing::show_solids(const SceneCamera& camera, bool only_still, float ox, float oy, const GpuDrawState& state) const {
    const Eye eye = eye_of(camera);
    const Picture picture = picture_of(ox, oy, state);
    const Sides sides(eye, camera, picture);
    static HdShown shown;                        // kept for its memory only
    for (const Solid& one : solids_) {
        if (only_still && one.who.at) continue;
        if (one.model->points.empty() || sides.leave_out(*one.model, one.place)) continue;
        HdBodySeen seen = seen_by(eye, camera, one.place);
        seen.row[3] = (float)line_in_world(eye, camera, seen) * seen.row[2];
        if (is_out_of_sight(*one.model, seen, picture)) continue;
        shown.clear();
        hd_textured_show(*one.model, seen, shown);
        shown.who = number_of(one.who);
        g_renderer->hd_shown(shown, ox, oy, state);
        // What does not move is not kept for the frames in between: they draw it anew by their own camera (show_still)
        if (one.who.at && g_interp_on) interp_rec_shown(shown, ox, oy, state);
    }
}

namespace {

// The port's own model as it is seen; false: nothing of it is in the picture
bool port_model_shown(const Eye& eye, const SceneCamera& camera, const PlacedPortModel& one, HdHalf half, HdShown& shown) {
    const HdBodySeen seen = seen_by(eye, camera, one.place);
    double turn[AXES][AXES], at[AXES], from[AXES];
    for (u32 row = 0; row < AXES; row++) {
        for (u32 column = 0; column < AXES; column++) turn[row][column] = seen.m[row][column];
        at[row] = seen.m[row][MOVE];
    }
    if (!hd_eye_by(turn, at, from)) return false;
    const float line = seen.row[3] / std::max(seen.row[2], (float)SMALLEST);
    const float (&cloth)[3] = one.tint.cloth, (&band)[3] = one.tint.band;
    const HdArmView view = {turn, at, seen.screen[0], seen.screen[1], seen.screen[2], seen.screen[3], {from[0], from[1], from[2]},
                            {eye.light[0], eye.light[1], eye.light[2]}, line, one.tint.is_white, half,
                            {{cloth[0], cloth[1], cloth[2]}, {band[0], band[1], band[2]}}, one.tint.is_cold, one.gone};
    shown.clear();
    if (!hd_arm_draw(one.number, view, shown) || shown.empty()) return false;
    if (one.tint.is_white) hd_flash_in(shown, one.tint.flash);
    shown.who = number_of(one.who);
    return true;
}

void give_place(const Eye& eye, const Place& place, double (&turn)[AXES][AXES], double (&at)[AXES]) {
    const Place seen = before(eye, place);
    for (u32 row = 0; row < AXES; row++) {
        std::copy(seen.m[row], seen.m[row] + AXES, turn[row]);
        at[row] = seen.m[row][MOVE];
    }
}

HdBuddy part_seen(const Eye& eye, const SceneCamera& camera, const Buddy::Part& part, const std::optional<Place>& body) {
    HdBuddy seen = part.look;
    give_place(eye, part.place, seen.m, seen.at);
    if (body) give_place(eye, *body, seen.bm, seen.bat);
    seen.ox = (float)camera.middle[0];
    seen.oy = (float)camera.middle[1];
    seen.h = (float)camera.reach;
    seen.wide = (float)camera.wide;
    seen.line = line_around();
    std::copy(std::begin(eye.light), std::end(eye.light), seen.light);
    return seen;
}

// A Buddy's parts and what it has, as hd_order.h takes them. In its order the farthest come first, as in the game's
class BuddySeen {
public:
    struct Thing { std::optional<HdBuddy> part; const PlacedPortModel* model; HdHalf half; double ahead; };

    BuddySeen(const Eye& eye, const SceneCamera& camera, const Buddy& buddy) : camera_(camera) {
        for (const Buddy::Part& part : buddy.parts) {
            const HdBuddy seen = part_seen(eye, camera, part, buddy.body);
            things_.push_back({seen, nullptr, HdHalf::WHOLE, seen.at[2]});
        }
        for (const PlacedPortModel& model : buddy.things) {
            const double ahead = before(eye, model.place).m[2][MOVE];
            const bool goes_around_it = hd_arm_when(model.number) == HdArm::BELT;
            if (!goes_around_it) { things_.push_back({{}, &model, HdHalf::WHOLE, ahead}); continue; }
            things_.push_back({{}, &model, HdHalf::FAR_SIDE, ahead});
            things_.push_back({{}, &model, HdHalf::NEAR_SIDE, ahead});
        }
        std::stable_sort(things_.begin(), things_.end(), [](const Thing& one, const Thing& other) { return one.ahead > other.ahead; });
        for (const Thing& thing : things_) in_order_.push_back(to_order(eye, thing));
    }

    // draw(thing, the lines it is cut along) for each piece in its order, and at last for what has no place in that
    template <class Draw> void each(const Draw& draw) const {
        std::vector<bool> is_drawn(things_.size());
        for (const hd_order::Piece& piece : hd_order::of(in_order_)) {
            draw(things_[piece.of], piece.cut);
            is_drawn[piece.of] = true;
        }
        for (size_t i = 0; i < things_.size(); i++) if (!is_drawn[i]) draw(things_[i], hd_order::Cut());
    }
private:
    hd_order::Thing to_order(const Eye& eye, const Thing& thing) const {
        hd_order::Thing one;
        if (thing.part) {
            one.round = &*thing.part;
            return one;
        }
        one.model = thing.model->number;
        one.turn = thing.half;
        give_place(eye, thing.model->place, one.m, one.at);
        one.ox = (float)camera_.middle[0];
        one.oy = (float)camera_.middle[1];
        one.h = (float)camera_.reach;
        one.wide = (float)camera_.wide;
        return one;
    }

    const SceneCamera& camera_;
    std::vector<Thing> things_;
    std::vector<hd_order::Thing> in_order_;
};

// GpuDrawState::hd_thing of a Buddy: the numbers after those that battle_views.cpp gives. Another one in each view, as each is drawn at once
int next_buddy() {
    constexpr int FIRST = DEEP_BUDDY + 0x1000000, MOST = 0x1000000;
    static int number = 0;
    number = (number + 1) % MOST;
    return FIRST + number;
}

} // namespace

void Drawing::show_port_models(float ox, float oy, const GpuDrawState& state) const {
    const Eye eye = eye_of(camera_);
    static HdShown shown;                        // kept for its memory only
    for (const PlacedPortModel& one : port_models_) {
        if (!port_model_shown(eye, camera_, one, HdHalf::WHOLE, shown)) continue;
        g_renderer->hd_shown(shown, ox, oy, state);
        if (g_interp_on) interp_rec_shown(shown, ox, oy, state);
    }
}

void Drawing::show_power_ups(float ox, float oy, const GpuDrawState& state) const {
    const Eye eye = eye_of(camera_);
    static HdShown shown;                        // kept for its memory only
    for (const PowerUp& one : power_ups_) {
        HdBodySeen seen = seen_by(eye, camera_, one.place);
        double from[AXES];
        if (!camera_place(seen, from)) continue;
        seen.row[3] = (float)(line_in_world(eye, camera_, seen) / length_of(one.place, 0));
        shown.clear();
        if (!hd::solid_show(hd::power_up(one.which), seen, {(float)from[0], (float)from[1], (float)from[2]}, shown)) continue;
        shown.who = number_of(one.who);
        g_renderer->hd_shown(shown, ox, oy, state);
        if (g_interp_on) interp_rec_shown(shown, ox, oy, state);
    }
}

void Drawing::show_buddies(float ox, float oy, const GpuDrawState& state) const {
    const Eye eye = eye_of(camera_);
    GpuDrawState as_one = state;
    static HdShown shown;                        // kept for its memory only
    for (const Buddy& buddy : buddies_) {
        as_one.hd_thing = next_buddy();
        BuddySeen(eye, camera_, buddy).each([&](const BuddySeen::Thing& thing, const hd_order::Cut& lines) {
            if (thing.part) {
                if (g_renderer->hd_buddy(*thing.part, ox, oy, as_one) && g_interp_on) interp_rec_buddy(*thing.part, ox, oy, as_one);
                return;
            }
            if (!port_model_shown(eye, camera_, *thing.model, thing.half, shown)) return;
            if (!lines.empty()) hd_order::cut(shown, lines);
            if (shown.empty()) return;
            g_renderer->hd_shown(shown, ox, oy, as_one);
            if (g_interp_on) interp_rec_shown(shown, ox, oy, as_one);
        });
    }
}

void Drawing::show_all_solid(float ox, float oy, const GpuDrawState& state) const {
    GpuDrawState deep = state;
    deep.hd_deep = DEEP_SOLID;
    deep.hd_thing = 0;                           // each is a thing of its own
    show_solids(camera_, false, ox, oy, deep);
    show_port_models(ox, oy, deep);
    show_power_ups(ox, oy, deep);
    show_buddies(ox, oy, deep);
    for (const Pictured& one : solid_pictured_) show_pictured(one, ox, oy, deep);
}

void Drawing::show_whole(const Drawing& whole, float ox, float oy, const GpuDrawState& state) const {
    static int number = 0;                       // two that are drawn one after the other have not the same
    GpuDrawState half = state;
    half.hd_half = number = number % 0xFFFF + 1;
    whole.show_all_solid(ox, oy, half);
}

void Drawing::show_triangles(const Triangles& triangles, const SceneCamera* before, float ox, float oy, const GpuDrawState& state) const {
    static std::vector<HdVertex> shown, was;     // kept for their memory only
    shown.clear();
    was.clear();
    each_seen(camera_, triangles.corners, [&](const Seen& a, const Seen& b, const Seen& c) {
        for (const Seen* corner : {&a, &b, &c}) {
            shown.push_back(plain_vertex(*corner));
            if (before) was.push_back(plain_vertex_before(*before, *corner));
        }
    });
    if (shown.empty() || are_out_of_sight(shown, picture_of(ox, oy, state))) return;
    const Blend blend = triangles.blend;
    const GpuDrawState mixed = mixed_in_way(blend == Blend::ADDED ? MIX_ADD : MIX_TAKE_AWAY, state);
    const bool is_mixed = blend == Blend::ADDED || blend == Blend::TAKEN_AWAY;
    const float over = blend == Blend::COVERS ? triangles.share : blend == Blend::TIMES ? -1.f : 0;   // as Renderer::hd_model takes it
    g_renderer->hd_model(shown.data(), (int)shown.size(), ox, oy, mixed, is_mixed, over);
    if (g_interp_on) interp_rec_model(shown, ox, oy, mixed, is_mixed, over, before ? was.data() : nullptr);
}

void Drawing::show_pictured(const Pictured& pictured, float ox, float oy, const GpuDrawState& state) const {
    std::vector<HdVertex> corners;
    HdPictured shown;
    each_seen(camera_, pictured.corners, [&](const Seen& a, const Seen& b, const Seen& c) {
        for (const Seen* corner : {&a, &b, &c}) {
            corners.push_back(plain_vertex(*corner));
            shown.corners.push_back({(float)corner->with[ACROSS], (float)corner->with[DOWN]});
        }
    });
    if (corners.empty()) return;
    const auto show = [&](const std::shared_ptr<const HdPicture>& picture, bool is_mixed) {
        if (!picture) return;
        const GpuDrawState mixed = mixed_in_way(MIX_HALVES, state);
        shown.picture = picture;
        g_renderer->hd_pictured(corners.data(), shown, ox, oy, mixed, is_mixed);
        if (g_interp_on) interp_rec_pictured(corners, shown, ox, oy, mixed, is_mixed);
    };
    show(pictured.picture, false);
    show(pictured.half_seen, true);
}

void Drawing::show_loose(const Loose& one, const SceneCamera* before, float ox, float oy, const GpuDrawState& state) const {
    if (const Triangles* triangles = std::get_if<Triangles>(&one.what)) show_triangles(*triangles, before, ox, oy, state);
    else if (const Pictured* pictured = std::get_if<Pictured>(&one.what)) show_pictured(*pictured, ox, oy, state);
    else show_whole(*std::get<Whole>(one.what), ox, oy, state);
}

double Drawing::ahead_of(const float (&middle)[3]) const { return seen_at(camera_, middle).ahead; }

void Drawing::see_through(const Who& who, const float (&middle)[3], Triangles triangles) {
    see_through_.push_back({who, ahead_of(middle), std::move(triangles)});
}

void Drawing::half_seen(const float (&middle)[3], Drawing whole) {
    see_through_.push_back({{}, ahead_of(middle), std::make_shared<const Drawing>(std::move(whole))});
}

void Drawing::pictured(const Who& who, const float (&middle)[3], Pictured pictured) {
    if (pictured.half_seen) see_through_.push_back({who, ahead_of(middle), std::move(pictured)});
    else solid_pictured_.push_back(std::move(pictured));
}

void Drawing::show_under_pads(const SceneCamera* before, float ox, float oy, const GpuDrawState& state) const {
    show_flat(under_pads_, before, ox, oy, state);
}

void Drawing::show_on_ground(const SceneCamera* before, float ox, float oy, const GpuDrawState& state) const {
    show_flat(on_ground_, before, ox, oy, state);
}

void Drawing::show_on_picture(float ox, float oy, const GpuDrawState& state) const {
    constexpr float SAME_FOR_ALL = 1;             // how far ahead: nothing is before or behind it
    GpuDrawState flat = state;
    flat.hd_deep = DEEP_OFF;
    for (const std::vector<PictureCorner>& corners : on_picture_) {
        std::vector<HdVertex> shown;
        shown.reserve(corners.size());
        for (const PictureCorner& corner : corners) shown.push_back({corner.x, corner.y, SAME_FOR_ALL, corner.rgb[0], corner.rgb[1], corner.rgb[2]});
        g_renderer->hd_model(shown.data(), (int)shown.size(), ox, oy, flat, false, 0);
        if (g_interp_on) interp_rec_model(shown, ox, oy, flat, false);
    }
}

void Drawing::show_flat(const std::vector<Loose>& all, const SceneCamera* before, float ox, float oy, const GpuDrawState& state) const {
    GpuDrawState deep = state;
    deep.hd_deep = DEEP_SEEN;
    deep.hd_thing = DEEP_ON_GROUND;               // a hill before it hides it
    for (const Loose& one : all) show_loose(one, before, ox, oy, deep);
}

void Drawing::show(float ox, float oy, const GpuDrawState& state) const {
    if (camera_.reach <= 0) return;
    show_all_solid(ox, oy, state);
    show_on_picture(ox, oy, state);
    GpuDrawState deep = state;
    deep.hd_deep = DEEP_SEEN;
    deep.hd_thing = 0;
    std::vector<const Loose*> far_first;
    for (const Loose& one : see_through_) far_first.push_back(&one);
    std::stable_sort(far_first.begin(), far_first.end(), [](const Loose* one, const Loose* other) { return one->ahead > other->ahead; });
    for (const Loose* one : far_first) show_loose(*one, nullptr, ox, oy, deep);
}

void Drawing::show_still(const SceneCamera& between, float ox, float oy, const GpuDrawState& state) const {
    if (between.reach <= 0) return;
    GpuDrawState deep = state;
    deep.hd_deep = DEEP_SOLID;
    deep.hd_thing = 0;
    show_solids(between, true, ox, oy, deep);
}

} // namespace scene
