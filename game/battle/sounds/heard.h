// heard.h - what a battle asks of whoever makes it heard (game/audio/). Nothing here gives an answer: how long a sound lasts,
// and when the next song begins, the rules count by themselves, so that it is the same on every machine.
#pragma once
#include "game/recompiled/rec.h"

void sounds_play(CPU* c);                            // the machine's half of the step of the sounds (sound_steps.cpp)
void sounds_silence();                               // every sound that is heard stops at once

namespace music {

enum Times { ONCE, AGAIN_AND_AGAIN };

// Songs are known by the disc's file of them, without its ending, and by their number in it. One that is played already stops
void play(const char* file, u32 number, Times times);
void pause();
bool go_on();                                        // from where it was paused; false: a battle's song was not
void stop();
void silence_menus();                                // their song fades away by itself, and a battle does not wait for it

}
