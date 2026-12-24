// remix.h - the player's own versions of the game's songs: MP3 files in the folder remix/ next to the game (TB_REMIX:
// another folder), played in place of the music the disc streams (TEAMBUDM.XA, TEAMBUDG.XA). A song without a file
// plays as on the disc. Only what the speakers play changes: the emulated drive reads the same sectors at the same
// pace, so the game and online play go on as without them, whatever a file's length.
#pragma once
#include <cstdint>

// finds the disc's music files (the disc is open)
void remix_init();
// the drive read a sector of music the game listens to, on this channel; last: the end of the disc's song.
// True: a remix plays in its place, the sector is not heard
bool remix_sector(uint32_t lba, uint8_t channel, bool last);
// the drive was told to stop reading
void remix_pause();
// something else comes from the disc now
void remix_off();
// adds frames stereo frames at 44100 Hz to out (L, R)
void remix_mix(int16_t* out, int frames);
