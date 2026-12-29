// battle.h - a battle from its beginning to its end: it is waited for (battle_start.cpp), loaded (battle_load.cpp), played a turn at
// a time (match_turn.cpp), each with a step of all that it holds (battle_steps.cpp), and left. The two pictures it is drawn in:
// pictures.h.
//
// A function with a CPU* still calls a routine of the game by its address. It loses it with the last of those.
#pragma once
#include "game/recompiled/rec.h"

namespace battle {

void wait_for_next();                // the next battle is asked for, by the launcher or by the session, and set up
void play(CPU* c);                   // it is loaded and played until it is left

// ---- loading
void load(CPU* c);
void make_ready(CPU* c);             // all that it holds, before the level is read; the teams take the colours chosen for them
void bring_people(CPU* c);           // the players get their views, and all that is there from the start comes
void read_words();                   // words.cpp: of the battle; the pause menu will open at its beginning

// ---- playing
void take_turn(CPU* c);
void make_picture(CPU* c);           // battle_picture.cpp: of this step, seen by every view; it waits for its time on the screen
bool is_decided_by_rules();          // the rules of the level have nothing more to decide
void step(CPU* c);                   // of all that it holds. While the battle waits only the units and the effects go on
void look_with_every_camera(u32 mode);   // camera::Mode, as if every player had chosen it in the options
void begin_messages();               // the text in the middle of the screen: where it is, and that there is none
void step_message();                 // one stays for three seconds, then the next one comes or none
void shuffle(u32 row, u32 count);    // the numbers below `count` in an order drawn at random, one byte each; the first is not the one that
                                     // was last before
void last_meeting(CPU* c, u32 met);  // it is over for the unit a mission was about: it and the first of player 1's team stand face to
                                     // face at a place the level names, the camera looks there, and the unit dies

}  // namespace battle
