// scene_drawing.h - what the port draws of a view, gathered while the battle's memory is the view's own and drawn when its list
// goes to the graphics card, up to a picture later. Who adds to it says where a thing is in the world and what it looks like; the
// camera, what is out of the picture and what hides what are the drawing's own business.
#pragma once
#include "game/hd/buddies/hd_buddy.h"
#include "game/hd/models/hd_kept.h"
#include "game/hd/models/hd_textured.h"
#include "scene_camera.h"
#include "scene_place.h"
#include <memory>
#include <optional>
#include <utility>
#include <variant>
#include <vector>

namespace scene {

// The colours of a thing that has its team's, 0 to 255 (hd_buddy_team), and whether it flashes: all of it in one
// colour, white when it is hit, another when an order is about it
struct Tint {
    float cloth[3] = {255, 255, 255}, band[3] = {255, 255, 255};
    bool is_white = false, is_cold = false;    // is_white: it flashes
    HdFlash flash;                             // in this colour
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

// ---- triangles with a picture of the battle's (thing_pictures.h), for what the port has no drawing of: a level may bring its own
struct PicturedCorner {
    float at[3];                               // in the game's units, down is more
    u8 rgb[3];                                 // times the picture: 128 leaves it as it is
    HdPictured::Place on;
};
struct Pictured {
    std::vector<PicturedCorner> corners;
    std::shared_ptr<const HdPicture> picture;  // null: all of it is half seen
    std::shared_ptr<const HdPicture> half_seen;  // over the same corners: its dots are mixed with what is there. null: nothing is half seen
    u32 how_mixed = 0;                         // in which of the console's four ways: 0 half and half, 1 added, 2 taken away, 3 a quarter of it added
};

// ---- triangles on the picture itself, over all that is in the world
struct PictureCorner {
    float x, y;                                // in the dots of the view's part of the screen, as its camera counts them; down is more
    u8 rgb[3];
};

// One of the port's own models
struct PlacedPortModel { Who who; Place place; int number; Tint tint; double gone = 0; };

// A Buddy with what it holds and wears: they go into one another, so what is before what is worked out for all of them (hd_order.h)
struct Buddy {
    struct Part { Place place; HdBuddy look; };  // look (hd_buddy.h): all of it but where it is
    std::vector<Part> parts;
    std::optional<Place> body;                   // where its body is, which the hands lean with; none: the body is not drawn
    std::vector<PlacedPortModel> things;
};

class Drawing {
public:
    explicit Drawing(const SceneCamera& camera) : camera_(camera) {}
    const SceneCamera& camera() const { return camera_; }

    // A model with a picture of its own (hd_textured.h), which hides what is behind it. It has to outlive the drawing.
    void solid(const Who& who, const Place& place, const HdSolid& model) { solids_.push_back({who, place, &model}); }
    // One of the port's own models, by its number (hd_arm_of); it hides what is behind it
    // gone: how far what goes round in it has run, the pads of a track
    void port_model(const Who& who, const Place& place, int number, const Tint& tint, double gone = 0) {
        port_models_.push_back({who, place, number, tint, gone});
    }
    // It hides what is behind it
    void buddy(Buddy buddy) { buddies_.push_back(std::move(buddy)); }
    // One of the solids of the power-ups and of what flies (hd_solid.h: power_up): its place takes it from its own axes, where it is 2
    // high and up is more; it hides what is behind it
    void power_up(const Who& who, const Place& place, int which) { power_ups_.push_back({who, place, which}); }
    // What lies on the ground, a shadow or a mark: over the ground and what was laid there before it, under all that stands
    // Its triangles are cut along the squares and their folds (scene::Square): the ground hides what of them dips under it, as a hill
    // before them does
    void on_ground(const Who& who, Triangles triangles) { on_ground_.push_back({who, 0, std::move(triangles)}); }
    // The same for what is left on the ground itself (what an explosion burns): the pads lie over it
    void under_pads(const Who& who, Triangles triangles) { under_pads_.push_back({who, 0, std::move(triangles)}); }
    // What is seen through, or is only light: hidden by solid things, over all that is farther away. middle: how far it is taken to be
    void see_through(const Who& who, const float (&middle)[3], Triangles triangles);

    // A thing of solid parts that is half seen through as one, so that none of its parts shows behind another: all that is in `whole`
    void half_seen(const float (&middle)[3], Drawing whole);

    // The same with a picture; one that is not half seen hides what is behind it
    void pictured(const Who& who, const float (&middle)[3], Pictured pictured);

    // Three corners each, over all that is solid and over what was laid there before them. What is seen through comes over them, as the
    // marks do that say which button to press. The frames in between find them again in the picture before by how many there are: a
    // mark that moves keeps its number, and its order
    void on_picture(std::vector<PictureCorner> triangles) { on_picture_.push_back(std::move(triangles)); }

    // ox, oy: the view's place in video memory. First what is under the pads, once the ground is drawn; what lies on it, once they
    // are; then all the rest
    // before: this view's camera a frame before, null: not known. By it what lies on the ground moves with it in the frames in between
    void show_under_pads(const SceneCamera* before, float ox, float oy, const GpuDrawState& state) const;
    void show_on_ground(const SceneCamera* before, float ox, float oy, const GpuDrawState& state) const;
    void show(float ox, float oy, const GpuDrawState& state) const;
    // For the frames in between: only what does not move, as a camera on its way to the view's sees it
    void show_still(const SceneCamera& between, float ox, float oy, const GpuDrawState& state) const;
private:
    struct Solid { Who who; Place place; const HdSolid* model; };
    struct PowerUp { Who who; Place place; int which; };
    using Whole = std::shared_ptr<const Drawing>;
    struct Loose { Who who; double ahead; std::variant<Triangles, Pictured, Whole> what; };   // ahead: how far before the camera

    double ahead_of(const float (&middle)[3]) const;

    void show_all_solid(float ox, float oy, const GpuDrawState& state) const;
    void show_solids(const SceneCamera& camera, bool only_still, float ox, float oy, const GpuDrawState& state) const;
    void show_port_models(float ox, float oy, const GpuDrawState& state) const;
    void show_power_ups(float ox, float oy, const GpuDrawState& state) const;
    void show_buddies(float ox, float oy, const GpuDrawState& state) const;
    void show_whole(const Drawing& whole, float ox, float oy, const GpuDrawState& state) const;
    void show_on_picture(float ox, float oy, const GpuDrawState& state) const;
    void show_loose(const Loose& one, const SceneCamera* before, float ox, float oy, const GpuDrawState& state) const;
    void show_flat(const std::vector<Loose>& all, const SceneCamera* before, float ox, float oy, const GpuDrawState& state) const;
    void show_triangles(const Triangles& triangles, const SceneCamera* before, float ox, float oy, const GpuDrawState& state) const;
    void show_pictured(const Pictured& pictured, float ox, float oy, const GpuDrawState& state) const;

    SceneCamera camera_;
    std::vector<Solid> solids_;
    std::vector<PlacedPortModel> port_models_;
    std::vector<Buddy> buddies_;
    std::vector<PowerUp> power_ups_;
    std::vector<Loose> under_pads_, on_ground_, see_through_;
    std::vector<Pictured> solid_pictured_;
    std::vector<std::vector<PictureCorner>> on_picture_;
};

}
