// animations.h - how the units, the weapons in their hands and the vehicles that walk move: our texts in animations/, beside the program.
// An animation is a pose of each bone for each frame; the moves say which frames of which animation a unit goes through.
// They are read once, as the program starts, and never change. In a battle's memory an animation is its number.
#pragma once
#include "game/recompiled/rec.h"
#include <string>
#include <vector>

namespace animations {

struct Pose { s16 angles[3], place[3]; };             // about x, y and z, 4096 a full turn; where it is from the middle of the unit

class Animation {
public:
    Animation() = default;
    Animation(u32 frames, std::vector<Pose> poses) : frames_(frames), poses_(std::move(poses)) {}   // all the frames of the first bone, then ...

    u32 frames() const { return frames_; }
    u32 bones() const { return frames_ ? (u32)poses_.size() / frames_ : 0; }
    Pose pose(u32 bone, u32 frame) const;             // after the last frame it stays in that one; a bone that it does not have: all 0

private:
    u32 frames_ = 0;
    std::vector<Pose> poses_;
};

constexpr u32 NONE = 0;                               // the number of an animation without bones
u32 number_of(const std::string& name);               // as "AGENT0". The same number on every machine
const Animation& numbered(u32 number);

// A walk begins, comes round from `first` to `last` for as long as it goes on, and ends
struct Gait {
    u16 begin, first, last, end;
    bool of_buddy;                                    // its frames are of the Buddies' animation, not of that of its own type
    u16 flags;                                        // of the second sort (moveset::gaits) with SECOND_SORT and without FIRST_SORT
    static constexpr u16 FIRST_SORT = 0x0001, SECOND_SORT = 0x0010;
};
struct Clip {
    u16 first, last;
    u16 flags;                                        // clip::JUMP ..., what sort of move it is, clip::POSES_OF_BUDDY, and more
};
struct UnitMoves {
    bool like_buddy = false;                          // it has none of its own, but those of the Buddies
    u16 poses = 0;                                    // the number in the name of its animation, "AGENT..."
    u16 body = 0;                                     // moveset::ANIMAL_BODY ...
    std::vector<Gait> gaits;
    std::vector<Clip> clips;
};
const UnitMoves& moves_of(u32 unit_type);             // a type that the text does not have has no moves

void open();                                          // reads all of the texts; one that is missing or wrong ends the program
u64 hash();                                           // of all that they say, without the remarks: online, every player has to have the same

} // namespace animations
