// buddy_rules.h - the animations of a Buddy pack that count in the rules ("rules": true, docs/TBBUDDY_FORMAT.md).
//
// The other animations of a pack are only drawn (buddy_pose.h). These become the game's own frames: the move takes as long
// as they do, and what the rules read from a pose (where the palms are) comes from them. So every machine of an online
// session must have the same ones, to the last bit: they are the host's, for everybody, and travel as finished frames,
// because the sines they are worked out with differ from one system to another.
#pragma once
#include <string>
#include <vector>
#include "game/battle/maths/matrices.h"
#include "game/hd/buddies/buddy_pack.h"

const int BUDDY_RULES_FRAMES = 700;             // the most in a pack, and in a battle: one is a step of the rules, 25 a second
const size_t BUDDY_RULES_MAX = 128 * 1024;      // bytes of such a file

bool buddy_rules_move(int move);                // can an animation for this BuddyMove count in the rules?
int buddy_rules_frames(const BuddyAnimation& animation);
void buddy_rules_own(const BuddyPack& pack);    // this machine's pack was read: its frames are worked out
const std::vector<u8>& buddy_rules_file();      // they, to send; empty: the pack has none
bool buddy_rules_ok(const std::vector<u8>& file, std::string& err);   // one from another machine: can it be used?
// An online session has those of this file (empty: none); null: no session, this machine's own count
void buddy_rules_session(const std::vector<u8>* file);

// The animation made of them in a battle (figures::animation_at), and how a bone lies in a frame of it
const u32 BUDDY_RULES_ANIMATION = 0xFFFF, BUDDY_RULES_BONES = 10;
maths::BoneRest buddy_rules_pose(u32 bone, u32 frame);
