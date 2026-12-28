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

void Drawing::show(float ox, float oy, const GpuDrawState& state) const {
    if (empty() || camera_.reach <= 0) return;
    const Eye eye = eye_of(camera_);
    const Picture picture = picture_of(ox, oy, state);
    const Sides sides(eye, camera_, picture);
    GpuDrawState deep = state;
    deep.hd_deep = DEEP_SOLID;
    deep.hd_thing = 0;                           // each is a thing of its own
    static HdShown shown;                        // kept for its memory only
    for (const Solid& one : solids_) {
        if (one.model->points.empty() || sides.leave_out(*one.model, one.place)) continue;
        const HdBodySeen seen = seen_by(eye, camera_, one.place);
        if (is_out_of_sight(*one.model, seen, picture)) continue;
        shown.clear();
        hd_textured_show(*one.model, seen, shown);
        if (one.who.at) shown.who = one.who.at ^ (one.who.part + 1) << 2;
        g_renderer->hd_shown(shown, ox, oy, deep);
        // What does not move is not kept for the frames in between: they draw it anew by their own camera
        if (one.who.at && g_interp_on) interp_rec_shown(shown, ox, oy, deep);
    }
}

} // namespace scene
