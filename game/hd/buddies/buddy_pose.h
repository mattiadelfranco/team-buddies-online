// buddy_pose.h - a pack's animations on the Buddies drawn (buddy_pack.h)
#pragma once
#include "buddy_pack.h"
#include "hd_buddy.h"

// A part of a Buddy the game is about to draw: m and at, from the part to the view, become those of the pack's pose. buddy: which part,
// of whom. They stay as they are when the pack has nothing for what the Buddy is doing.
void buddy_pose(const HdBuddy& buddy, double (&m)[3][3], double (&at)[3]);

// how something is turned, and where it is, in the unit's axes (buddy_pose.cpp)
struct BuddyPlace { double m[3][3], at[3]; };
// Where an animation has the bones of a part at a tick: the body; the palm and the fingers; the toes and the heel
const int BUDDY_PART_BONES = 2;
void buddy_pose_bones(const BuddyAnimation& animation, int part, float tick, BuddyPlace (&bones)[BUDDY_PART_BONES]);
