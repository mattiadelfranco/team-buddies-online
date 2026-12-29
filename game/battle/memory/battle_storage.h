// battle_storage.h - the memory for all that is loaded with a battle: one space, taken from below and from above.
//
// What stays until the battle ends is taken from below, what is needed only while it is loaded from above. Nothing is given
// back one by one but the last block of an end; whole loads go back together, to where their end stood when it was marked.
#pragma once
#include "game/recompiled/rec.h"
#include "storage_routines.h"

namespace battle_storage {

enum End : u32 { BELOW, ABOVE };

void lay_out(u32 from, u32 to);                   // where the space is; begin() makes it ready
void begin();                                     // nothing is taken any more. The console's fast memory is cleared with it

// Memory for so many bytes, rounded up to whole words. 0: none was asked for, or there is no room
u32 take(u32 bytes, End end = BELOW);
u32 take_all_below();                             // for what is only as long as it turns out to be: keep_of_last ends it
void keep_of_last(u32 bytes);                     // of the last block from below only these stay, one word at least
void begin_last_at(u32 address);                  // the last block from above begins here now: what is before it is free
void give_back(u32 address, End end);             // nothing happens when it is not the last block of that end

// Marks lie one on the other: each return is to the last one, which is then gone. With none left nothing happens
void mark(End end);
void back_to_mark(End end);

// What is taken from above while this lives goes back when it ends
class ForAWhile {
public:
    ForAWhile() { mark(ABOVE); }
    ~ForAWhile() { back_to_mark(ABOVE); }
    ForAWhile(const ForAWhile&) = delete;
    ForAWhile& operator=(const ForAWhile&) = delete;
};

struct Space { u32 from, to; };                   // addresses as the game has them here, without their highest bit
Space free_space();

} // namespace battle_storage
