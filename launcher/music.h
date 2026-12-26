// music.h - the launcher's song: the game's menu music, read from the player's own disc image while it plays (nothing of it
// is copied anywhere). A thread of its own reads, decodes and hands it to SDL's audio; without a disc, or without
// anything to hear it from, there is silence and the launcher is as it was.
#pragma once
#include <string>

// what should be heard now; cheap, for every frame. track: the disc's data track (raw 2352-byte sectors), "" none.
// volume: 0-1. It fades out when play goes false, and goes on from there when it is true again.
// The first play starts SDL's audio: call it from the window's thread.
void music_want(const std::wstring& track, bool play, float volume);
bool music_can();   // false once it turned out that this disc has no song, or this PC no sound
void music_stop();  // the launcher closes: before SDL_Quit
