// scene_pose.h - how a unit's picture stands in the world, asked of the battle's memory alone: a place for each of its bones,
// so for each part of its model, for what it holds or wears and for who only borrows its skeleton.
//
// The rules set a unit's bones in each of its steps (ENG 800ADD90), in the unit's own axes. What the picture adds to them, as
// the game's drawing does, is where the unit is, how it is turned, pulled and pumped up, and how it aims.
#pragma once
#include "scene_drawing.h"
#include "shots.h"

namespace scene {

Place combined(const Place& outer, const Place& inner);   // from the inner's axes through the outer's
Place place_at(u32 its_matrix);                // one of the game's (namespace matrix; a bone is one too)

// The bones of a Buddy, and so the parts of its model. Other bodies have others, with their back at unit::back_bone.
enum BuddyBone : u32 { BODY_BONE, LEFT_HEEL, LEFT_TOES, RIGHT_HEEL, RIGHT_TOES, RIGHT_PALM, RIGHT_FINGERS, LEFT_PALM, LEFT_FINGERS };

class UnitPose {
public:
    explicit UnitPose(u32 a_unit);

    // Where the game draws what goes with a bone. `its_part` (mesh_part) is what is drawn there, of the unit's own model or of
    // another: where the unit has no bones it lies as it does at rest.
    Place of(u32 bone, u32 its_part) const;
    Place of_own(u32 part) const;              // a part of its own model
    // A part of the second model that some types have: it goes with the bones, but not with what the picture adds to them
    Place of_second_model(u32 bone, u32 its_part) const;
private:
    bool has_bone(u32 bone) const;
    const Place& frame_of(u32 bone) const;     // from the unit's own axes, which are not the same for all of its bones

    u32 unit_, own_parts_, bones_;             // -> the first of each, 0 it has no bones
    bool is_buddy_;                            // its body turns apart from its legs
    Place body_, chest_, aiming_arm_, legs_;   // body_ alone is pumped up
};

}
