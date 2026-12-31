// own_sounds.h - the port's own sounds of the battles (sounds/): the effects, a WAV file each, and the songs, an MP3 file each.
// effects.txt and songs.txt say in place of which of the disc's each is heard, and which map has a song of its own. The effects are read once,
// as the game starts, a song when it is played. What has none of ours is the disc's: what the Buddies say (game/audio/voice_recordings.h) and sing.
#pragma once
#include "disc_sounds.h"
#include <string>

namespace own_sounds {

void open();                                          // reads all of them; one that is missing or wrong ends the program
u64 hash();                                           // of the effects and the lists: online, every player has to have the same, for the rules ask how long they last

// The effects by their number, from 0 on, the same on every machine
constexpr s32 NONE = -1;
s32 effect_in_place_of(u32 file, u32 place);          // -> its number, NONE: we have none for that sound of the disc's
const std::shared_ptr<const DiscSound>& effect(u32 number);
std::vector<uint8_t> song_in_place_of(const std::string& file, u32 number);   // an MP3; empty: that song is the disc's
inline constexpr char SONG_OF_MAP[] = "map";          // the `file` of the song that is a map's own, whose `number` is the map's
bool has_song_of_map(u32 map);

} // namespace own_sounds
