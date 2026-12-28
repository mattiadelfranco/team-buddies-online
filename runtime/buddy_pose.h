// buddy_pose.h - a pack's animations on the Buddies drawn (buddy_pack.h)
#pragma once
#include "hd_buddy.h"

// A part of a Buddy the game is about to draw: m and at, from the part to the view, become those of the pack's pose. buddy: which part,
// of whom. They stay as they are when the pack has nothing for what the Buddy is doing.
void buddy_pose(const HdBuddy& buddy, double (&m)[3][3], double (&at)[3]);
