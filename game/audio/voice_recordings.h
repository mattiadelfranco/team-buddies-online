// voice_recordings.h - what the Buddies say, as it is heard: the recordings of the player's own disc, in the language chosen on this
// machine. Without them the Buddies are silent, and the battle is the same.
#pragma once
#include "game/data/disc_sounds.h"

namespace voice_recordings {

// One that says it, none: there is none. A people says most things in several ways: the same serial (played_sound) gives the same one
std::shared_ptr<const DiscSound> one_of(u32 people, u32 which, u16 serial);

} // namespace voice_recordings
