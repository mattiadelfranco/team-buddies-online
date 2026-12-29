// next_frame.h - a battle goes on in frames, 49.75 a second offline and online, two to a step of the rules (pictures.cpp).
#pragma once

// One frame, whole (game/app/next_frame.cpp): the picture that is ready comes on the window when its time has come, the pads
// are read, the session's other machines and the launcher are heard, and the sound goes on by as much as a frame lasts.
// It does not come back when the game starts again (SoftReset, psx.h)
void next_frame();

// The game starts again: its frames and their sound are counted from here
void frames_start_again();
