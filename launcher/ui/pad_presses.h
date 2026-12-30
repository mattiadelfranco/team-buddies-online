// pad_presses.h - what the players press on their controllers while the launcher is in front: the same few things the
// keyboard gives, so that a page works with either (ui.h's moves). All the controllers count as one. A direction held
// repeats, as a key does; the left stick is a direction too.
#pragma once
#include <vector>

enum PadPress {
    PAD_LEFT, PAD_RIGHT, PAD_UP, PAD_DOWN, // the d-pad or the left stick
    PAD_CHOOSE, PAD_BACK,                  // A / Cross, B / Circle
    PAD_SECTION_BEFORE, PAD_SECTION_AFTER, // LB / L1, RB / R1
    PAD_MAIN,                              // Menu / Options: the page's main thing (Start, Play)
    PAD_SCROLL_UP, PAD_SCROLL_DOWN,        // the right stick, repeating
    PAD_ERASE, PAD_SPACE,                  // X / Square, Y / Triangle: on the on-screen keyboard
    PAD_PRESSES
};
enum PadLook { PAD_LOOK_XBOX, PAD_LOOK_PLAYSTATION }; // whose signs to show for the buttons

// The launcher has the controllers, or lets them go to the game that runs. Nothing else starts or stops SDL's
// controllers: the ones open here are closed with them, and opened again when they come back.
void pads_have(bool here);
bool pads_here();
// What went down since the last call. Call it some thirty times a second. Nothing while the game has the controllers;
// what is still held when they come back is no press.
void pad_presses(std::vector<PadPress>& out);
PadLook pad_look(); // of the controller pressed last
