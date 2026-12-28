// scene_camera.h - the camera of a view, as numbers that nothing has rounded (scene.cpp reads it)
#pragma once

struct SceneCamera {
    double m[3][4];                            // rows x * w, y * w, w; columns x, y, z in the game's units, 1
    double middle[2] = {}, reach = 0, wide = 1; // the picture's middle, how far before the camera it lies, how much wider than the game's own
};
