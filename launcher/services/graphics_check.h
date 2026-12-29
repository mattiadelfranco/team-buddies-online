// graphics_check.h - can battles be drawn on this PC? The battles' game answers itself (--check-graphics, game/app/main.cpp):
// it opens the graphics card and the renderer unseen, as for a battle, and ends. Asked in the background, before anybody plays.
#pragma once
#include <string>

enum GraphicsAnswer {
    GRAPHICS_UNKNOWN,   // not asked yet, or the game could not say: a battle may start, and tells the same if it can't draw
    GRAPHICS_ASKING,
    GRAPHICS_FINE,
    GRAPHICS_MISSING,
};

void graphics_check_init(void (*changed)());   // changed: called from the worker when there is an answer
// Asks once for each version of the game (its file); cheap, at every frame. may_work: nothing else has the game's files now
void graphics_check_follow(const std::wstring& game, const std::wstring& folder, bool may_work);
void graphics_check_again();                    // the player has a new driver, perhaps
void graphics_check_set(GraphicsAnswer answer); // a battle's game ended with the answer; test harness
GraphicsAnswer graphics_check();
