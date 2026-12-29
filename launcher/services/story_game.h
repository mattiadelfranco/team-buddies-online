// story_game.h - Story Mode's game: the 0.19 engine, a program of its own beside the battles' (folder story/). maker/make_game
// makes it from the player's disc in the background, after the battles' voices, so nobody waits for it to play a battle.
#pragma once
#include "game_maker.h"
#include <string>

enum StoryState {
    STORY_READY,
    STORY_MAKING,
    STORY_WAITS,   // still to be made, not now: a game is open, or there is no disc yet
    STORY_FAILED,  // story_game_maker() says why
    STORY_MISSING, // a build of one's own without it (docs/BUILDING.md)
};

void story_game_init(const std::wstring& launcher_dir);
void story_game_follow(const std::wstring& disc_cue, bool may_work); // starts or stops the work; cheap: at every frame
void story_game_tick();                                              // TIMER_STORY
void story_game_retry();
void story_game_stop();                                              // the launcher closes, or its files are about to change
StoryState story_game_state();
GameMaker& story_game_maker();
std::wstring story_game_program();                                   // the file to run
void story_game_pretend(StoryState s, int pct, const wchar_t* error); // test harness: the page's pictures
const int TIMER_STORY = 42;
