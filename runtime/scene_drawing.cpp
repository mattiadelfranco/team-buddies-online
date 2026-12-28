// scene_drawing.cpp - draws what was gathered of a view (scene_drawing.h)
#include "scene_drawing.h"
#include "hd_textured.h"
#include "hd_world.h"
#include <algorithm>
#include <cmath>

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

HdBodySeen seen_by(const Eye& eye, const SceneCamera& camera, const Place& place) {
    HdBodySeen seen = {};
    for (u32 row = 0; row < AXES; row++) {
        double length = 0;
        for (u32 column = 0; column <= AXES; column++) {
            double sum = column == MOVE ? eye.m[row][MOVE] : 0;
            for (u32 k = 0; k < AXES; k++) sum += eye.m[row][k] * place.m[k][column];
            seen.m[row][column] = (float)sum;
            if (column < MOVE) length += sum * sum;
        }
        seen.row[row] = (float)(1 / std::sqrt(std::max(length, SMALLEST)));
        seen.light[row] = eye.light[row];
    }
    const float line = hd_ink() * (float)gpu_display().h / 240; // as gpu.cpp gives it to the port's drawings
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

u32 number_of(const Who& who) { return who.at ? who.at ^ (who.part + 1) << 2 : 0; }

// ---------------------------------------------------------------- triangles of plain colours
// As the camera's matrix gives a corner: x and y times the distance, and the distance
struct Seen { double x, y, ahead; double rgb[3]; };

Seen seen_by(const SceneCamera& camera, const Corner& corner) {
    const auto along = [&](u32 row) {
        const double (&m)[AXES + 1] = camera.m[row];
        return m[0] * corner.at[0] + m[1] * corner.at[1] + m[2] * corner.at[2] + m[MOVE];
    };
    return {along(0), along(1), along(2), {(double)corner.rgb[0], (double)corner.rgb[1], (double)corner.rgb[2]}};
}

Seen between(const Seen& a, const Seen& b, double share) {
    const auto mix = [&](double from, double to) { return from + (to - from) * share; };
    return {mix(a.x, b.x), mix(a.y, b.y), mix(a.ahead, b.ahead), {mix(a.rgb[0], b.rgb[0]), mix(a.rgb[1], b.rgb[1]), mix(a.rgb[2], b.rgb[2])}};
}

HdVertex on_screen(const Seen& seen) {
    const auto whole = [](double number) { return (u8)(number + 0.5); };
    return {(float)(seen.x / seen.ahead), (float)(seen.y / seen.ahead), (float)seen.ahead, whole(seen.rgb[0]), whole(seen.rgb[1]), whole(seen.rgb[2])};
}

// Adds what of a triangle is far enough ahead to be in the picture: nothing, all of it, or it is cut there into one or two
void add_seen(std::vector<HdVertex>& out, const Seen (&corners)[3]) {
    constexpr double BEGINS = NEAREST / ONE;     // in the numbers of SceneCamera
    Seen left[4];
    u32 count = 0;
    for (u32 i = 0; i < 3; i++) {
        const Seen &here = corners[i], &next = corners[(i + 1) % 3];
        const bool is_here = here.ahead >= BEGINS, is_next = next.ahead >= BEGINS;
        if (is_here) left[count++] = here;
        if (is_here != is_next) left[count++] = between(here, next, (BEGINS - here.ahead) / (next.ahead - here.ahead));
    }
    for (u32 i = 2; i < count; i++) for (const u32 corner : {0u, i - 1, i}) out.push_back(on_screen(left[corner]));
}

// ---------------------------------------------------------------- what is out of the picture
struct Picture { float left, top, right, bottom; }; // its edges, as the camera counts

Picture picture_of(float ox, float oy, const GpuDrawState& state) {
    return {(float)state.clip_x1 - ox, (float)state.clip_y1 - oy, (float)(state.clip_x2 + 1) - ox, (float)(state.clip_y2 + 1) - oy};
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

void Drawing::show_solids(float ox, float oy, const GpuDrawState& state) const {
    const Eye eye = eye_of(camera_);
    const Picture picture = picture_of(ox, oy, state);
    const Sides sides(eye, camera_, picture);
    static HdShown shown;                        // kept for its memory only
    for (const Solid& one : solids_) {
        if (one.model->points.empty() || sides.leave_out(*one.model, one.place)) continue;
        const HdBodySeen seen = seen_by(eye, camera_, one.place);
        if (is_out_of_sight(*one.model, seen, picture)) continue;
        shown.clear();
        hd_textured_show(*one.model, seen, shown);
        shown.who = number_of(one.who);
        g_renderer->hd_shown(shown, ox, oy, state);
        // What does not move is not kept for the frames in between: they draw it anew by their own camera
        if (one.who.at && g_interp_on) interp_rec_shown(shown, ox, oy, state);
    }
}

void Drawing::show_port_models(float ox, float oy, const GpuDrawState& state) const {
    const Eye eye = eye_of(camera_);
    static HdShown shown;                        // kept for its memory only
    for (const PortModel& one : port_models_) {
        const HdBodySeen seen = seen_by(eye, camera_, one.place);
        double turn[AXES][AXES], at[AXES], from[AXES];
        for (u32 row = 0; row < AXES; row++) {
            for (u32 column = 0; column < AXES; column++) turn[row][column] = seen.m[row][column];
            at[row] = seen.m[row][MOVE];
        }
        if (!camera_place(seen, from)) continue;
        const float line = seen.row[3] / std::max(seen.row[2], (float)SMALLEST);
        const float (&cloth)[3] = one.tint.cloth, (&band)[3] = one.tint.band;
        const HdArmView view = {turn, at, seen.screen[0], seen.screen[1], seen.screen[2], seen.screen[3], {from[0], from[1], from[2]},
                                {eye.light[0], eye.light[1], eye.light[2]}, line, one.tint.is_white, HdPacket::WHOLE,
                                {{cloth[0], cloth[1], cloth[2]}, {band[0], band[1], band[2]}}};
        shown.clear();
        if (!hd_arm_draw(one.number, view, shown) || shown.empty()) continue;
        shown.who = number_of(one.who);
        g_renderer->hd_shown(shown, ox, oy, state);
        if (g_interp_on) interp_rec_shown(shown, ox, oy, state);
    }
}

void Drawing::show_loose(const Loose& one, float ox, float oy, const GpuDrawState& state) const {
    const std::vector<Corner>& corners = one.triangles.corners;
    static std::vector<HdVertex> shown;          // kept for its memory only
    shown.clear();
    for (size_t i = 0; i + 2 < corners.size(); i += 3)
        add_seen(shown, {seen_by(camera_, corners[i]), seen_by(camera_, corners[i + 1]), seen_by(camera_, corners[i + 2])});
    if (shown.empty()) return;
    const Blend blend = one.triangles.blend;
    constexpr u32 MIXES = 0x60, ADDS = 1 << 5, TAKES_AWAY = 2 << 5;   // of a texture page: how what is half seen through is mixed
    GpuDrawState mixed = state;
    mixed.texpage = (u16)((state.texpage & ~MIXES) | (blend == Blend::ADDED ? ADDS : TAKES_AWAY));
    const bool is_mixed = blend == Blend::ADDED || blend == Blend::TAKEN_AWAY;
    const float over = blend == Blend::COVERS ? one.triangles.share : blend == Blend::TIMES ? -1.f : 0;   // as Renderer::hd_model takes it
    g_renderer->hd_model(shown.data(), (int)shown.size(), ox, oy, mixed, is_mixed, over);
    if (g_interp_on) interp_rec_model(shown, ox, oy, mixed, is_mixed, over);
}

void Drawing::see_through(const Who& who, const float (&middle)[3], Triangles triangles) {
    const double ahead = seen_by(camera_, Corner{{middle[0], middle[1], middle[2]}, {}}).ahead;
    see_through_.push_back({who, ahead, std::move(triangles)});
}

void Drawing::show_on_ground(float ox, float oy, const GpuDrawState& state) const {
    GpuDrawState deep = state;
    deep.hd_deep = DEEP_SEEN;
    deep.hd_thing = DEEP_GROUND;
    for (const Loose& one : on_ground_) show_loose(one, ox, oy, deep);
}

void Drawing::show(float ox, float oy, const GpuDrawState& state) const {
    if (camera_.reach <= 0) return;
    GpuDrawState deep = state;
    deep.hd_deep = DEEP_SOLID;
    deep.hd_thing = 0;                           // each is a thing of its own
    show_solids(ox, oy, deep);
    show_port_models(ox, oy, deep);
    deep.hd_deep = DEEP_SEEN;
    std::vector<const Loose*> far_first;
    for (const Loose& one : see_through_) far_first.push_back(&one);
    std::stable_sort(far_first.begin(), far_first.end(), [](const Loose* one, const Loose* other) { return one->ahead > other->ahead; });
    for (const Loose* one : far_first) show_loose(*one, ox, oy, deep);
}

} // namespace scene
