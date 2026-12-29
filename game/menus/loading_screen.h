// loading_screen.h - the picture shown while a battle loads
#pragma once
#include "game/console/psx.h"
struct FpsOverlay;

void loading_screen_list();     // a list of the game's goes out (hud_source.cpp)
void loading_screen_frame();    // a frame was shown
void loading_screen_reset();    // the game starts again: what it was loading never comes
bool loading_screen_is_on();    // it is in the place of everything of the battle
bool loading_screen_due();      // it began or all is read, and the window has not shown it since: a fast load lasts a few frames only
const FpsOverlay* loading_screen_overlay(int ww, int wh); // over the whole window; nullptr: nothing loads
