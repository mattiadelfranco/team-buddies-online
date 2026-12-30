// scene.cpp - what a view shows (scene.h). It leaves out what the game's drawing leaves out, and for the same reasons.
#include "scene.h"
#include "drawn_distance.h"
#include "game/battle/physics/bodies.h"
#include "game/battle/effects/effects.h"
#include "game/battle/map/ground.h"
#include "game/battle/physics/physics.h"
#include "game/battle/teams/teams.h"
#include "game/battle/camera/view_frame.h"
#include "game/battle/camera/wide_picture.h"
#include <algorithm>
#include <initializer_list>

namespace scene {
namespace {

using shots::Vector;
using view_ours::Blocks, view_ours::Eye;

// ---------------------------------------------------------------- the ground
constexpr s32 BLOCK_SQUARES = 8;                 // along a side of a block

Vector corner_place(terrain::Cell at) {
    const s32 height = ground_corner_point::height(terrain::corner(at));
    return {at.column * terrain::SQUARE - (s32)MAP_HX, height, at.row * terrain::SQUARE - (s32)MAP_HZ};
}

Square square_of(terrain::Cell at) {
    const u32 shape = ground_square::shape(terrain::square(at));
    return {(u32)at.row * MAP_W + (u32)at.column, (shape & ground_square::FOLDED) != 0, (shape & ground_square::OTHER_FOLD) != 0};
}

// Where a view ends for the ground: at the edges of its picture. The four sides that things are held against
// (view_ours::sides_outside) are not quite there: at the left and the right they leave out squares of which a little is seen.
class PictureEdges {
public:
    PictureEdges(const SceneCamera& camera, u32 part_of_screen)
        : camera_(camera), wide_(view_picture::shown_wide(part_of_screen)), high_(view_picture::shown_high(part_of_screen)) {}

    // The edges that a place is beyond, a bit for each view_ours::Side
    u32 beyond(const Vector& place) const {
        const double ahead = along(2, place);
        const double divisor = std::max(ahead, nearest());
        const double across = camera_.middle[0] + (along(0, place) - camera_.middle[0] * ahead) / divisor;
        const double down = camera_.middle[1] + (along(1, place) - camera_.middle[1] * ahead) / divisor;
        return side(view_ours::LEFT, across < -ROUNDING) | side(view_ours::RIGHT, across >= wide_ + SPARE + ROUNDING) |
               side(view_ours::TOP, down < -ROUNDING) | side(view_ours::BOTTOM, down >= high_ + SPARE + ROUNDING);
    }
private:
    static constexpr double SPARE = 2;           // so many dots more the game allows to the right and below;
    static constexpr double ROUNDING = 0.5;      // and its numbers are whole ones on the way there
    static u32 side(view_ours::Side which, bool is_beyond) { return is_beyond ? 1u << which : 0; }
    double along(u32 row, const Vector& place) const {
        const double (&numbers)[4] = camera_.m[row];
        return numbers[0] * place.x + numbers[1] * place.y + numbers[2] * place.z + numbers[3];
    }
    // What is nearer than half the way to the picture, or behind the camera, the console's geometry unit takes to be there
    double nearest() const { return camera_.reach / 2 / view_ours::ONE; }

    const SceneCamera& camera_;
    double wide_, high_;                         // in dots
};

// The squares of a block but for those whose four corners are all beyond the same edge
void add_squares(std::vector<Square>& squares, const PictureEdges& edges, u32 block) {
    const s32 first_column = (s32)(block % MAP_BW) * BLOCK_SQUARES;
    const s32 first_row = (s32)(block / MAP_BW) * BLOCK_SQUARES;
    const auto cell = [&](s32 column, s32 row) { return terrain::Cell{first_column + column, first_row + row}; };
    u32 beyond[BLOCK_SQUARES + 1][BLOCK_SQUARES + 1];
    for (s32 row = 0; row <= BLOCK_SQUARES; row++)
        for (s32 column = 0; column <= BLOCK_SQUARES; column++) beyond[row][column] = edges.beyond(corner_place(cell(column, row)));
    for (s32 row = 0; row < BLOCK_SQUARES; row++) {
        for (s32 column = 0; column < BLOCK_SQUARES; column++) {
            const u32 all = beyond[row][column] & beyond[row][column + 1] & beyond[row + 1][column] & beyond[row + 1][column + 1];
            if (!all) squares.push_back(square_of(cell(column, row)));
        }
    }
}

// ---------------------------------------------------------------- the things
constexpr u32 kinds(std::initializer_list<ThingKind> all) {
    u32 bits = 0;
    for (const ThingKind kind : all) bits |= 1u << kind;
    return bits;
}
// Units and vehicles are looked for in more blocks than the others: they may be high over the ground
constexpr u32 KINDS_NEAR_THE_GROUND = kinds({KIND_CRATE, KIND_TOY, KIND_SHOT, KIND_SCENERY});
constexpr u32 KINDS_OVER_IT = kinds({KIND_UNIT, KIND_VEHICLE});
constexpr s32 NEAREST = 16;                      // scenery that ends before this, ahead of the camera, is not drawn

struct Viewer {
    Eye eye;
    u32 unit;                                    // the one the view is of, 0 no one
};

bool same_team(u32 one, u32 other) { return one && other && unit::team(one) == unit::team(other); }

// As the thing's own type answers (ArmedThing::hidden_from) when what it carries is not to give it away
bool is_hidden(const Viewer& viewer, ThingKind kind, u32 one) {
    if (kind == KIND_UNIT) return !same_team(one, viewer.unit) && bodies::is_invisible_to(one, viewer.unit);
    if (kind != KIND_VEHICLE) return false;
    const u32 driver = vehicle::driver(one);
    if (!driver || same_team(driver, viewer.unit)) return false;
    const bool rides_it = viewer.unit && unit::vehicle(viewer.unit) == one;
    return !rides_it && bodies::is_invisible_to(one, viewer.unit);
}

// What is drawn of it, 0 nothing
u32 mesh_of(ThingKind kind, u32 one) {
    const u32 its_figure = thing::skeleton(one);
    const u32 its_model = its_figure ? figure::model(its_figure) : 0;
    if (!its_model) return 0;
    const bool is_wrecked = kind == KIND_SCENERY && scenery::flags(one) & scenery::WRECKED;
    const u32 WHOLE = 0, WRECKED = 1;
    return model::mesh_at(its_model, is_wrecked ? WRECKED : WHOLE);
}

// Of the other kinds the game draws all there are in the blocks in view
bool is_looked_at(ThingKind kind) { return kind == KIND_UNIT || kind == KIND_VEHICLE || kind == KIND_SCENERY; }

bool is_in_view(const Viewer& viewer, ThingKind kind, u32 one) {
    const u32 its_mesh = mesh_of(kind, one);
    if (!its_mesh) return false;
    const s32 radius = mesh::radius(its_mesh);
    const Vector middle = viewer.eye.sees(shots::vector_at(one + thing::POSITION));
    if (kind == KIND_SCENERY && middle.z + radius < NEAREST) return false;
    return view_ours::sides_outside(view_ours::within_16_bits(middle), radius) == 0;
}

// The game draws nothing of who rides a walker, not even the head
bool rides_walker(u32 a_unit) {
    const u32 its_vehicle = unit::vehicle(a_unit);
    return its_vehicle && vehicle::species(its_vehicle) == vehicle::WALKER;
}

bool is_drawn(const Viewer& viewer, ThingKind kind, u32 one) {
    if (kind == KIND_UNIT && rides_walker(one)) return false;
    return !is_looked_at(kind) || is_in_view(viewer, kind, one);
}

void add_things(std::vector<Thing>& things, const Viewer& viewer, const Blocks& blocks, u32 of_kinds) {
    for (u32 block = 0; block < MAP_NS; block++) {
        if (!blocks.has(block)) continue;
        const u32 sector = physics::sector_numbered(block);
        for (u32 number = 0; number < sector::KINDS; number++) {
            if (!(of_kinds >> number & 1)) continue;
            const ThingKind kind = (ThingKind)number;
            for (u32 one = sector::first(sector, kind); one; one = thing::next_in_sector(one)) {
                if (!(thing::body_flags(one) & thing::IN_BATTLE)) continue;
                const bool hidden = is_hidden(viewer, kind, one);
                if (hidden || is_drawn(viewer, kind, one)) things.push_back({kind, one, hidden});
            }
        }
    }
}

} // namespace

// The matrix that what is drawn is turned by, and the picture's middle and distance as view_ours::make_ready() gives them
// for the rules; put together as they do (view_ours::Picture), before anything is rounded
SceneCamera camera_of(u32 part_of_screen, u32 its_camera, double behind) {
    constexpr double ONE = view_ours::ONE;
    constexpr u32 AXES = 3, MOVE = 3, AHEAD = 2;
    const u32 eye = its_camera + camera::POSITION;
    double turn[AXES][AXES + 1];
    for (u32 row = 0; row < AXES; row++) {
        for (u32 column = 0; column < AXES; column++)
            turn[row][column] = matrix::turn(view_ours::WORLD_TO_PICTURE, row * AXES + column) / ONE;
        turn[row][MOVE] = -(turn[row][0] * position::x(eye) + turn[row][1] * position::y(eye) + turn[row][2] * position::z(eye));
    }
    turn[AHEAD][MOVE] += behind;
    SceneCamera camera;
    camera.behind = behind;
    camera.middle[0] = view_picture::wide(part_of_screen) / 2;
    camera.middle[1] = view_picture::high(part_of_screen) / 2;
    camera.reach = (u16)view_picture::distance(part_of_screen);
    camera.wide = wide_picture::narrowed(1.0);
    for (u32 column = 0; column <= AXES; column++) {
        camera.m[0][column] = (turn[0][column] * camera.reach * camera.wide + turn[2][column] * camera.middle[0]) / ONE;
        camera.m[1][column] = (turn[1][column] * camera.reach + turn[2][column] * camera.middle[1]) / ONE;
        camera.m[2][column] = turn[2][column] / ONE;
    }
    return camera;
}

Scene of_view(u32 part_of_screen, u32 view) {
    Scene scene;
    scene.camera = camera_of(part_of_screen, view::camera(view), drawn_distance::behind(view::camera(view)));
    scene.view = view;
    scene.unit = view::unit(view);
    const Blocks blocks = view_ours::blocks_seen(view_ours::AS_ITS_GROUND);
    const PictureEdges edges(scene.camera, part_of_screen);
    for (u32 block = 0; block < MAP_NS; block++)
        if (blocks.has(block)) add_squares(scene.squares, edges, block);
    // The game asks of the things by the matrix they are drawn with, though its four sides are not squeezed like that
    const Viewer viewer = {Eye(view_ours::WORLD_TO_PICTURE), scene.unit};
    add_things(scene.things, viewer, blocks, KINDS_NEAR_THE_GROUND);
    add_things(scene.things, viewer, view_ours::blocks_seen(view_ours::AS_THINGS_OVER_IT), KINDS_OVER_IT);
    scene.effects = effects::effects_there_are();
    scene.small_effects = effects::small_effects_there_are();
    return scene;
}

} // namespace scene
