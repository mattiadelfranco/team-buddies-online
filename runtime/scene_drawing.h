// scene_drawing.h - what the port draws of a view, gathered while the battle's memory is the view's own and drawn when its list
// goes to the graphics card, up to a picture later. Who adds to it says where a thing is in the world and what it looks like; the
// camera, what is out of the picture and what hides what are the drawing's own business.
#pragma once
#include "hd_kept.h"
#include "scene_camera.h"
#include <utility>
#include <vector>

namespace scene {

// Whose it is, so that the frames between two pictures find it again in the one before
struct Who {
    u32 at = 0;                                // -> its record in the game's memory, 0: of nobody that moves
    u32 part = 0;
};

// From a thing's own axes to the game's units: 512 to a square of the ground, down is more. The last column: where it is.
struct Place { double m[3][4]; };

// The colours of a thing that has its team's, 0 to 255 (hd_buddy_team), and whether it is all white, as what is hit is for a moment
struct Tint {
    float cloth[3] = {255, 255, 255}, band[3] = {255, 255, 255};
    bool is_white = false;
};

// ---- triangles of plain colours, three corners each, for what has no solid shape
struct Corner {
    float at[3];                               // in the game's units, down is more
    u8 rgb[3];
};
enum class Blend { PLAIN, ADDED, TAKEN_AWAY, COVERS, TIMES };   // COVERS: a share of it hides what is there; TIMES: what is there times it
struct Triangles {
    std::vector<Corner> corners;
    Blend blend = Blend::PLAIN;
    float share = 1;                           // of COVERS
};

class Drawing {
public:
    explicit Drawing(const SceneCamera& camera) : camera_(camera) {}

    // A model with a picture of its own (hd_textured.h), which hides what is behind it. It has to outlive the drawing.
    void solid(const Who& who, const Place& place, const HdSolid& model) { solids_.push_back({who, place, &model}); }
    // One of the port's own models, by its number (hd_arm_of); it hides what is behind it
    void port_model(const Who& who, const Place& place, int number, const Tint& tint) { port_models_.push_back({who, place, number, tint}); }
    // What lies on the ground, a shadow or a mark: over the ground and what was laid there before it, under all that stands
    void on_ground(const Who& who, Triangles triangles) { on_ground_.push_back({who, 0, std::move(triangles)}); }
    // What is seen through, or is only light: hidden by solid things, over all that is farther away. middle: how far it is taken to be
    void see_through(const Who& who, const float (&middle)[3], Triangles triangles);

    // ox, oy: the view's place in video memory. First what lies on the ground, once that is drawn; then all the rest
    void show_on_ground(float ox, float oy, const GpuDrawState& state) const;
    void show(float ox, float oy, const GpuDrawState& state) const;
private:
    struct Solid { Who who; Place place; const HdSolid* model; };
    struct PortModel { Who who; Place place; int number; Tint tint; };
    struct Loose { Who who; double ahead; Triangles triangles; };   // ahead: how far before the camera

    void show_solids(float ox, float oy, const GpuDrawState& state) const;
    void show_port_models(float ox, float oy, const GpuDrawState& state) const;
    void show_loose(const Loose& one, float ox, float oy, const GpuDrawState& state) const;

    SceneCamera camera_;
    std::vector<Solid> solids_;
    std::vector<PortModel> port_models_;
    std::vector<Loose> on_ground_, see_through_;
};

}
