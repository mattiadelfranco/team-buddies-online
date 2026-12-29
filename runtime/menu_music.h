// menu_music.h - the port's own songs in place of the game's: those of the menus, the story's level selection and the credits (this
// program's hd/), and those of the levels and their ends (the newer game's, beside the launcher: its sounds/ or maker/). Only what the speakers play: the emulated drive reads the disc's track at the
// same pace, and its samples still go where the game could see them (spu.cpp's capture buffers and reverb).
#pragma once
#include "psx.h"

enum MenuSong : u8 {
    SONG_NONE, SONG_MENU, SONG_WORLDS, SONG_CREDITS, SONG_VR, SONG_SPECIAL, SONG_LAST_SECONDS, SONG_VICTORY, SONG_DEFEAT,
    SONG_BATTLE, // and seven more: the channels of TEAMBUDG.XA
};

// one frame at 44.1 kHz of what is heard of the drive's sound, in place: of is the song the disc's l, r belong to
// (SONG_NONE another sound); given false when the drive had nothing to play (l, r 0): of is then the song whose track
// it is still on. A song whose file is missing leaves the disc's.
void menu_music_frame(MenuSong of, bool given, s32& l, s32& r);
