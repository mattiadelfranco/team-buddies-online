// effect_shapes.h - what the port's effects are made of: triangles of plain colours at places of the world, and the shapes that
// several of them share. A veil is balls that touch, seen as one cloud; a jet is a round body along a line; a lump an angular
// piece with a line round it. Who draws an effect puts its shapes in Shapes and hands them to the view's drawing (scene_drawing.h).
//
// In here up is more: a place is turned over when it goes into a triangle, for in the game's units down is.
#pragma once
#include "game/hd/models/hd_solid.h"
#include "game/hd/scene/scene_camera.h"
#include "game/hd/scene/scene_drawing.h"
#include <functional>
#include <vector>

namespace effect_shapes {

using hd::Rgb, hd::V3, hd::hex, hd::mix, hd::unit, hd::cross, hd::dot, hd::len;

constexpr float PI = 3.14159265f, TAU = 2 * PI;
constexpr float LINE_OF_DRAWINGS = 0.8f / 4.4f;    // lines of a 240 line picture for a dot of the drawings, whose ink was 4.4 wide
const V3 LIGHT = unit({-0.683f, 0.75f, -0.347f});  // where the light comes from, the same in every battle

// ---------------------------------------------------------------- numbers
float smooth(float from, float to, float x);       // 0 before `from`, 1 after `to`, without corners between
float lin(float a, float b, float t);              // a at 0, b at 1
float ease(float t);                               // 0 to 1, fast at first
Rgb bright(Rgb colour, float times);
Rgb ramp(const Rgb (&colours)[4], float t);        // from the first at 0 to the last at 1

// The drawings' own numbers by chance: always the same ones for the same seed, so that a drawing keeps its shape
class Chance {
public:
    explicit Chance(int seed) : state_(seed * 9301 + 7) {}
    float operator()() { state_ = (state_ * 9301 + 49297) % 233280; return (float)state_ / 233280; }   // 0 to 1
private:
    int state_;
};

// ---------------------------------------------------------------- who looks
class Watcher {
public:
    explicit Watcher(const SceneCamera& camera);
    V3 eye;
    float ahead(V3 at) const;                      // how far before the camera it is, below 0 behind
    float lines(V3 at, float count) const;         // how long so many lines, of a picture of 240, are there
    float across() const;                          // how many of the picture's dots across are as long as one of them down
    // Nothing of a square card at `at` that faces the watcher and reaches `reach` from its middle is in the picture
    bool misses(V3 at, float reach) const;
    bool misses_for_long(V3 at, float reach) const { return misses(at, reach + lines(at, MOST_MOVED)); }   // and it cannot come into the picture in a frame, or have just left it
    // How a picture there lies: to its right and upwards as it is seen, turned by an angle the other way round from a clock
    struct Card { V3 right, up; };
    Card card_at(V3 at, float turned = 0) const;
    // The same of one that lies along the picture, as the game's pictures do: its sides stay level wherever it is
    Card card_along_picture(float turned = 0) const;
private:
    struct Seen { double x, y, ahead; };
    Seen seen(V3 at) const;
    SceneCamera camera_;
    Card along_picture_{};
    double width_ = 1, height_ = 1;                // how long one to the right and one upwards are in the camera's own matrix
};

// ---------------------------------------------------------------- triangles
// A colour and how much of what is behind it hides: the colour is already multiplied by that. What `covers` less than its
// colour tells is light added
struct Soft { Rgb colour; float covers; };
Soft layer(Rgb colour, float covers);
Soft over(Soft top, Soft low);
struct SoftCorner { V3 at; Soft look; };

class Shapes {
public:
    explicit Shapes(const Watcher& watcher) : watcher(watcher) {}
    const Watcher& watcher;

    void begin(scene::Blend blend, float share = 1);   // what is added from here on is drawn so, over what there is
    void add(V3 a, Rgb of_a, V3 b, Rgb of_b, V3 c, Rgb of_c);
    void add(V3 a, V3 b, V3 c, Rgb colour) { add(a, colour, b, colour, c, colour); }
    // Triangles that cover as much as each of their corners says; no two of them may lie over each other
    void add_soft(const std::vector<SoftCorner>& corners);

    std::vector<scene::Triangles> all;                 // drawn one after the other
    struct Solid { scene::Place place; hd::Power which; };
    std::vector<Solid> solids;                         // drawn before them; they hide what is behind them
};

// A net of soft corners, row by row, as triangles
struct SoftNet {
    SoftNet(size_t rows, size_t columns) : columns(columns), corners(rows * columns) {}
    SoftCorner& at(size_t row, size_t column) { return corners[row * columns + column]; }
    std::vector<SoftCorner> triangles() const;
    size_t columns;
    std::vector<SoftCorner> corners;
};

// ---------------------------------------------------------------- shapes
struct Ball { V3 middle; float radius; };
float widest(V3 middle, const std::vector<Ball>& balls);   // how far from there the farthest of them reaches

// Balls that touch as one see-through body round `middle`. look(share, light): how it looks at a share of `reach` from there,
// where so much light falls. It always has `sides` rays of corners, so that the frames between two pictures can move them
using VeilLook = std::function<Soft(float share, float light)>;
void add_veil(Shapes& shapes, V3 middle, float reach, const std::vector<Ball>& balls, int sides, const VeilLook& look);
// The usual look: the middle hides most, the edge about half as much, in the colour `rim`
Soft veiled(const Rgb (&colours)[4], Rgb rim, float covers, float share, float light);

// A round light that faces the watcher: `far` and `lit` say how bright it is at each share of its radius
struct LightStep { float far_, lit; };
void add_light(Shapes& shapes, V3 at, const Watcher::Card& card, float radius, const std::vector<LightStep>& steps, Rgb colour, int sides);
// The same, of any soft look at each step
struct SoftStep { float far_; Soft look; };
void add_soft_disc(Shapes& shapes, V3 at, const Watcher::Card& card, float radius, const std::vector<SoftStep>& steps, int sides);
// A disc of haze that faces the watcher, `middle` at its heart and `rim` at its edge
void add_haze(Shapes& shapes, V3 at, float radius, Rgb middle, Rgb rim, float covers);

// On the ground, round `at`: a disc that ends softly and a thin ring over it
struct GroundMark { float disc; Rgb disc_colour; float disc_covers; float ring, ring_width; Rgb ring_colour; float ring_covers; };
void add_ground_mark(Shapes& shapes, V3 at, const GroundMark& mark);
void add_ground_band(Shapes& shapes, V3 at, float inner, float outer, Soft look);   // one look from the one radius to the other
float ground_under(float x, float z);
// The same triangles cut where the ground bends, along the borders of its squares and both their diagonals: with each corner
// put on the ground, all of them lies on it
std::vector<SoftCorner> cut_where_ground_bends(const std::vector<SoftCorner>& corners);
std::vector<SoftCorner> laid_on_ground(const std::vector<SoftCorner>& corners);   // cut like that, and put just over the ground

// Round bodies along a line, with a dark line and a light band around all of them
struct Jet { std::vector<V3> middles; std::vector<float> radii; V3 way; };
struct JetLook { std::function<Rgb(V3)> colour; Rgb dark, light; float dark_width, light_width; };   // the widths: as add_outline has them
Jet drop_jet(V3 at, V3 way, float radius, float length);   // a ball that flies that way, with a tail behind it
void add_jets(Shapes& shapes, const std::vector<Jet>& jets, int sides, const JetLook& look);

// An angular piece: the hull of its corners, with the models' line round it. The first `burnt` corners are black
struct Lump { std::vector<V3> corners; size_t burnt = 0; };
void add_lump(Shapes& shapes, const Lump& lump, Rgb colour);

// One of the power-ups' solids, upright, `size` units for one of its own, its front turned to (facing.x, facing.z)
void add_power_up(Shapes& shapes, hd::Power which, V3 at, float size, V3 facing);
void add_solid_along(Shapes& shapes, hd::Power which, V3 at, float size, V3 up);   // its top that way

} // namespace effect_shapes
