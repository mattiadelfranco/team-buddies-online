// own_sounds.h - the port's own sounds of the battles (sounds/): a WAV file each, and effects.txt, which says in place of which
// sounds of the disc each is heard. They are read once, as the game starts. A sound that has none of ours is the disc's.
#pragma once
#include "disc_sounds.h"

namespace own_sounds {

void open();                                          // reads all of them; one that is missing or wrong ends the program
u64 hash();                                           // of all of them: online, every player has to have the same, for the rules ask how long they last

std::shared_ptr<const DiscSound> in_place_of(u32 file, u32 place);   // none: that sound is the disc's

} // namespace own_sounds
