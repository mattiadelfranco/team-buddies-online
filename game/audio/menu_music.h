// menu_music.h - the port's own songs in place of two of the game's: the menus' (hd/music-menu.mp3) and the story's
// level selection's (hd/music-worlds.mp3). Only what the speakers play: the emulated drive reads the disc's track at the
// same pace, and its samples still go where the game could see them (spu.cpp's capture buffers and reverb).
#pragma once
#include "game/console/psx.h"

enum MenuSong : u8 { SONG_NONE, SONG_MENU, SONG_WORLDS };

// one frame at 44.1 kHz of what is heard of the drive's sound, in place: of is the song the disc's l, r belong to
// (SONG_NONE another sound); given false when the drive had nothing to play (l, r 0): of is then the song whose track
// it is still on. A song whose file is missing leaves the disc's.
void menu_music_frame(MenuSong of, bool given, s32& l, s32& r);

void menu_music_silence();   // none of them is heard any more, and none fades away: a battle begins
