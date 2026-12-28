// big_word.h - READY, GO, YOU WIN and the like, which come up over a player's part of the screen (big_word.cpp)
#pragma once
#include "game/console/psx.h"

namespace big_word {

enum Word : u32 { NONE = 0, READY = 2, GO = 3, WON = 4, LOST = 5, TIME_IS_UP = 6, DRAW = 7 };   // as view::word has it
inline bool is_of_an_ending(u32 word) { return word >= WON; }

void find_pictures(CPU* c);               // as a battle is loaded
void say(Word word, u32 a_view);          // and it has been there for a picture
void go_on(u32 a_view);                   // once for each picture of that view

// Where the word of a view stands in its part of the screen, in the game's pixels
struct Place {
    int middle, high;
};
Place place_of(u32 a_view, u32 its_picture);   // records view and view_picture

}  // namespace big_word
