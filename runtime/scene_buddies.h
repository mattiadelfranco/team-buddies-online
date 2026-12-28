// scene_buddies.h - the Buddies of a view: what is drawn of each of them and where, asked of the battle's memory alone.
#pragma once
#include "scene_pose.h"
#include <vector>

namespace scene {

// One part of a model that belongs to a Buddy's picture
struct BuddyPiece {
    enum Of { ITS_OWN, HELD, WORN, BESIDE };       // BESIDE: of the second model that some types have, a ninja's sword
    Of of;
    u32 number;                                    // of the part in its model
    u32 part;                                      // -> its record (mesh_part)
    Place place;
};

bool is_buddy(u32 a_unit);                         // else it has another body, and is drawn in another way
std::vector<BuddyPiece> pieces_of_buddy(u32 buddy);
float shadow_of_buddy(u32 buddy);                  // the radius of the shadow under it, 0 it has none

}
