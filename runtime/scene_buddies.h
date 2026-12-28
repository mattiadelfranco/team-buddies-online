// scene_buddies.h - the Buddies of a view: what is drawn of each of them and where, asked of the battle's memory alone.
#pragma once
#include "scene.h"
#include "scene_pose.h"
#include <vector>

namespace scene {

class Drawing;                                     // scene_drawing.h
struct PlacedPart;                                 // scene_model.h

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
bool holds_in_hand(u32 buddy);                      // something is drawn in its hand
float shadow_of_buddy(u32 buddy);                  // how wide the shadow under it is, 0 it has none

// Draws those of a view, with their shadows. It reads the battle's memory, so it is asked while that is the view's own; it changes
// nothing there. What each did a moment ago is remembered for its face and its moves (hd_buddy_of, buddy_pose)
void add_buddies(const Scene& scene, Drawing& drawing);
// Its body alone with the lights that has, where that part of its model is: of one that rides in a walker, and is not among the
// things of the view
void add_body_of(const Scene& scene, u32 buddy, const PlacedPart& body, Drawing& drawing);

}
