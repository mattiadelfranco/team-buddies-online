// buddy_voices.h - the Buddies' own voices, the one thing of a battle that only the disc has: who has chosen it for Story
// Mode hears them in battles too. maker/make_game takes them from it in the background; battles are the same without.
#pragma once
#include <string>

void buddy_voices_init(const std::wstring& launcher_dir);
void buddy_voices_follow(const std::wstring& disc_cue, bool may_work); // starts or stops the work; cheap: at every frame
bool buddy_voices_over();   // nothing more to do for them: they are there, or this disc didn't give them
void buddy_voices_tick();   // TIMER_VOICES
void buddy_voices_stop();   // the launcher closes, or its files are about to change
const int TIMER_VOICES = 40;
