// music.h - the launcher's song (hd/music-menu.mp3, the game's menus' too, built in). A thread of its own decodes it and hands it to SDL's audio;
// on a PC without sound there is silence and the launcher is as it was.
#pragma once

// what should be heard now; cheap, for every frame. volume: 0-1. It fades out when play goes false, and goes on from
// there when it is true again. The first play starts SDL's audio: call it from the window's thread.
void music_want(bool play, float volume);
bool music_can();   // false once it turned out that this PC has no sound
void music_stop();  // the launcher closes: before SDL_Quit
