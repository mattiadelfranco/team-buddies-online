// match_turn.h - a turn of the match (match_turn.cpp), for those who play one again.
#pragma once
#include "game/battle/input/battle_pads.h"
#include "game/recompiled/rec.h"
#include "game/recompiled/region.h"
#include <array>

const u32 INSIDE_THE_TURN = ra(0x800A5244u);         // a return address of the turn's own calls (teams.h, InsideTheStep)

// What the players do in a turn: the buttons and the stick of each pad's row (game_records.h, controller). How long its motors
// go on is in the row too, but that is the battle's, which counts it down
struct GamePads {
    struct Pad { u32 buttons; u8 stick_x, stick_y; };
    std::array<Pad, PAD_COUNT> pads;
};
GamePads pads_of_turn();                             // what the last turn was played with
void put_pads_of_turn(const GamePads& turn);

u32 turns_played();                                  // in this battle, so far
bool match_is_played();                              // the match loop's next step is a turn: it has been loaded and is not being left
bool match_is_left();                                // the next step leaves the battle
bool match_is_decided();                             // it is, and its end is being shown

// The rules' half of a turn: what match_turn does but for the picture, the sound chip, the music. The turn's pads are
// in their place.
void match_turn_rules(CPU* c);
