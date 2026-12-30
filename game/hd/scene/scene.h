// scene.h - what a view shows, found out from the battle's memory alone: its camera, the squares of the ground, the things
// that stand there. Nothing here asks what the game's own drawing did, changes the game's memory or is kept from one picture
// to the next.
#pragma once
#include "game/battle/memory/game_records.h"
#include "game/console/psx.h"
#include "scene_camera.h"
#include <vector>

namespace scene {

struct Square {
    u32 number;                                // a row of the map after the other, MAP_W of them
    bool is_folded;                            // it is two triangles, and not one plane;
    bool has_other_fold;                       // along which of its diagonals (ground_square); of a whole one, how its picture lies
};

struct Thing {
    ThingKind kind;                            // KIND_UNIT, KIND_CRATE, KIND_TOY, KIND_VEHICLE, KIND_SHOT or KIND_SCENERY
    u32 at;                                    // -> its record (thing)
    bool is_only_shadow;                       // the one this view is of cannot see it
};

struct Scene {
    SceneCamera camera;
    u32 view;                                  // -> its record (view)
    u32 unit;                                  // -> the one the view is of, 0 no one
    std::vector<Square> squares;
    std::vector<Thing> things;
    // Those of the whole map, for no block of it knows its own: the drawing leaves out what is beyond the picture
    std::vector<u32> effects;                  // -> each seen_effect: smoke, light, sparks, marks over things
    std::vector<u32> small_effects;            // -> each small_effect: waves of explosions, bolts, flying pieces, light at the map's edge
};

// part_of_screen -> view_picture. The matrix is the one in the scratchpad (view_frame.h), made for its_camera
// behind: how far behind it the picture is drawn from; 0: as the rules see it
SceneCamera camera_of(u32 part_of_screen, u32 its_camera, double behind);
// To be asked once the view's camera has moved and its part of the screen is made ready (view_ours::go_on)
Scene of_view(u32 part_of_screen, u32 view);

}
