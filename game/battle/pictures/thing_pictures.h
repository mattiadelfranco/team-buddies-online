// thing_pictures.h - the pictures a battle's things are drawn with: which there are, the colour of every dot, the colours. All of
// them are read while the battle is loaded and none changes afterwards, so that they are no part of what a step can alter:
// two PCs with the same level have the same ones, and going back some steps need not bring any back.
//
// The console's video memory still has them too, for what is still read from there. They are put in both places at once, by
// add; game/tests/thing_pictures_test.cpp compares the two.
#pragma once
#include "game/data/disc_pictures.h"
#include "game/recompiled/rec.h"
#include <string>

namespace thing_pictures {

using Number = u32;                                  // of a picture among the battle's: in the order they were added

struct Picture : disc_pictures::Picture {
    std::string name;                                // in capitals, without folder and ending: 8 letters at most
};

// The highest bit of a colour lets what is behind be seen, where the thing that wears the picture is one to be seen through
enum class SeeThrough { AS_IN_FILE, EVERY_COLOUR, ALL_BUT_BLACK };

// Where a picture is in the game's memory while a file is read: itself, how long it is, and its name
struct InFile {
    u32 at, bytes, name_at;
};

// Where the video memory is to have it
struct InVideoMemory {
    bool shares_place = true;                        // small ones are put together, several where a large one would go
    u32 place = 0;                                   // -> where, 0: where there is room
};

void forget_all(CPU* c);
// -> its number. A name that is there already keeps the picture it has
Number add(CPU* c, const InFile& file, SeeThrough see_through, const InVideoMemory& where = {});

u32 count();
const Picture* find(const std::string& name);        // nullptr: there is none

} // namespace thing_pictures
