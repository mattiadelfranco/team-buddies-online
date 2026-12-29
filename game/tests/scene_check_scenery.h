// scene_check_scenery.h - test harness (scene_check.h): each part of a model the port has for a view, beside the same part as the
// game draws it: where it is, its palette, its page and its colour.
#pragma once
#include "game/hd/scene/scene_model.h"
#include <functional>
#include <string>

namespace scene {

enum class PartFound { SAME, DIFFERENT, NOT_DRAWN, NOT_OURS };

class PartsCheck {
public:
    // While the camera's matrices are the view's. `parts`: what the port has of it, all parts of each thing that has any
    void view_begins(std::vector<PlacedPart> parts);
    void part_is_drawn(CPU* c, u32 thing);     // the game's routine for a part of a model begins, for this thing
    // Each part of the things the port has parts of: what was found, whose it is, and both sides in words
    using Tell = std::function<void(PartFound, u32 thing, const std::string&)>;
    void compare(const Tell& tell);
    double most_apart() const { return most_apart_; }   // of the parts that are taken to be in the same place, in all views so far
private:
    struct Drawn { u32 thing, polygons; Place before_camera; Look look; };
    std::vector<PlacedPart> parts_;
    std::vector<Drawn> drawn_;
    Place world_ = {};                         // what puts the world before the camera
    double most_apart_ = 0;
};

}
