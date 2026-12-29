// hud_results.h - the table a player's part of the screen shows once the battle is over: awards, points and kills
#pragma once
#include "game/console/psx.h"
#include <string>
#include <vector>

// Places are the game's pixels in that part of the screen, colours the game's: 0x80 is a texel's own
struct ResultsText { std::string text; int x, y; };         // in the player's language
struct ResultsNumber { int value, x, y; u32 colour; };
struct ResultsTable {
    std::vector<ResultsText> texts;
    std::vector<ResultsNumber> numbers;
    u32 brightness = 0;                                     // of the texts, 0x7F: all of it
    int high = 0;                                           // of the part of the screen
};
int with_free_line(int size);                               // of view_picture::wide or high
bool results_are_shown(u32 a_view);                          // the word of an ending has made room for them
u8 darkness_behind_results(u32 a_view);                      // how much of its light the world loses behind them, 0 none
ResultsTable results_table_of(u32 a_view, u32 its_picture); // records view and view_picture. Only reads
