// scene_camera.h - the camera of a view, as numbers that nothing has rounded (scene.cpp reads it)
#pragma once

struct SceneCamera {
    double m[3][4];                            // rows x * w, y * w, w; columns x, y, z in the game's units, 1
    double middle[2] = {}, reach = 0, wide = 1; // the picture's middle, how far before the camera it lies, how much wider than the game's own
    double behind = 0;                         // how far behind the battle's own camera it is (drawn_distance.h)
};

// Where a place, in the game's units, is seen: in dots of the view's part of the screen, down is more. ahead: how far before the
// camera, in units; of what is not before it x and y say nothing
struct OnPicture { double x, y, ahead; };
inline OnPicture on_picture(const SceneCamera& camera, double x, double y, double z) {
    constexpr double UNITS = 4096;             // for a w of 1
    const auto along = [&](int row) { const double (&m)[4] = camera.m[row]; return m[0] * x + m[1] * y + m[2] * z + m[3]; };
    const double w = along(2);
    return w > 0 ? OnPicture{along(0) / w, along(1) / w, w * UNITS} : OnPicture{0, 0, w * UNITS};
}
