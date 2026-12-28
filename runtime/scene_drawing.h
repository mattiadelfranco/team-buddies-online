// scene_drawing.h - what the port draws of a view, gathered while the battle's memory is the view's own and drawn when its list
// goes to the graphics card, up to a picture later. Who adds to it says where a thing is in the world and what it looks like; the
// camera, what is out of the picture and what hides what are the drawing's own business.
#pragma once
#include "hd_kept.h"
#include "scene_camera.h"
#include <vector>

namespace scene {

// Whose it is, so that the frames between two pictures find it again in the one before
struct Who {
    u32 at = 0;                                // -> its record in the game's memory, 0: of nobody that moves
    u32 part = 0;
};

// From a thing's own axes to the game's units: 512 to a square of the ground, down is more. The last column: where it is.
struct Place { double m[3][4]; };

class Drawing {
public:
    explicit Drawing(const SceneCamera& camera) : camera_(camera) {}

    // A model with a picture of its own (hd_textured.h), which hides what is behind it. It has to outlive the drawing.
    void solid(const Who& who, const Place& place, const HdSolid& model) { solids_.push_back({who, place, &model}); }

    bool empty() const { return solids_.empty(); }
    void show(float ox, float oy, const GpuDrawState& state) const;   // ox, oy: the view's place in video memory
private:
    struct Solid { Who who; Place place; const HdSolid* model; };

    SceneCamera camera_;
    std::vector<Solid> solids_;
};

}
