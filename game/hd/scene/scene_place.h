// scene_place.h - where a thing of the scene is, and whose it is. The numbers are never rounded, as the game's own are.
#pragma once
#include "game/console/psx.h"
#include "scene_camera.h"

namespace shots { struct Vector; }          // a point of the game's, three whole numbers (shots.h)

namespace scene {

// Whose it is, so that the frames between two pictures find it again in the one before
struct Who {
    u32 at = 0;                                // -> its record in the game's memory, 0: of nobody that moves
    u32 part = 0;
};

// From a thing's own axes to the game's units: 512 to a square of the ground, down is more. The last column: where it is.
struct Place { double m[3][4]; };

// A way to go, along x, y and z
struct Direction { double x, y, z; };

Place place_at(const shots::Vector& position);                      // not turned
Place place_turned(u32 its_turn, const shots::Vector& position);    // -> a 3 x 3 matrix of the game's, 4096 = 1
Place place_of_bone(u32 bone);                                      // -> a bone, or a part of a model at rest (matrix)
// Turned by three angles, a whole turn 4096: around z, then y, then x, as the game does it (ENG 800B1000)
Place place_by_angles(const shots::Vector& angles, const shots::Vector& position);
Place operator*(const Place& outer, const Place& inner);            // of what is at `inner` in something that is at `outer`
// For what is made with up as more and its front ahead (hd_solid.h): turned round, seen from above, by an angle in radians
Place place_upright(const Direction& position, double angle);
Place place_pointing(const Direction& position, const Direction& way);     // ... and with its top that way, one long
Place enlarged(Place place, double times);
Place moved(Place place, const Direction& way);
// A way given as someone behind the camera sees it - so much to the right, down and away from them - in the world's axes
Direction as_seen(const SceneCamera& camera, const Direction& way);

}
