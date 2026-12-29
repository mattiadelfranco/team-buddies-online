// thing_pictures.h - the pictures a battle's things are drawn with: which there are, the colour of every dot, the colours. All of
// them are read while the battle is loaded and none changes afterwards, so that they are no part of what a step can alter:
// two PCs with the same level have the same ones, and going back some steps need not bring any back. Only rows of colours are
// added later, for the teams that have a colour of the port's: what they are depends on nothing but the pictures.
//
// The console's video memory still has them too, for what is still read from there. They are put in both places at once, by
// add; game/tests/thing_pictures_test.cpp compares the two.
#pragma once
#include "game/data/disc_pictures.h"
#include "game/recompiled/rec.h"
#include <array>
#include <string>

namespace thing_pictures {

using Number = u32;                                  // of a picture among the battle's: 1 for the first that was added, then the next
constexpr Number NONE = 0;

struct Picture : disc_pictures::Picture {
    std::string name;                                // in capitals, without folder and ending: 8 letters at most
    // Where it lies, in dots, on the sheets with all of them: 256 x 256 dots each, sixteen side by side in two rows. The names of
    // the pictures in textures/ (texpack.h) are made of squares of a sheet, so a small one's has those beside it in it
    u32 left = 0, top = 0;
    u16 page = 0;                                    // what the renderer calls that place in the video memory, with how it is mixed
    u32 first_row = 0;                               // the number of its first row of colours (row)
    u32 record = 0;                                  // -> the game's record of it (named_picture)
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
// -> the number the game has for it. A name that is there already keeps the picture it has
u32 add(CPU* c, const InFile& file, SeeThrough see_through, const InVideoMemory& where = {});

u32 count();
u32 battle();                                        // another number for each battle: whoever keeps what it made of the pictures knows it is old

// ---- the colours by rows of sixteen
// Things that are alike in another team's colours, or white for a moment, show one picture with another row. A row has a number,
// which the battle's memory has for each thing and each square of the ground: the console's for its place in the video memory,
// where the next row of the same picture is NEXT_ROW further on
constexpr u32 IN_ROW = 16, NEXT_ROW = 64;
using Row = std::array<u16, IN_ROW>;
const Row& row(u32 number);                          // all 0: there is none
void add_row(u32 number, const Row& colours);        // one that the port made (team_palettes.h)

Number find(const std::string& name);                // NONE: there is none
Number number_of(u32 in_game);                       // that of the game's record of it (named_picture); 0 -> NONE
const Picture& picture(Number number);               // NONE: an empty one
// The game's record of it (named_picture), for what still draws from the video memory. 0: there is none
u32 record_of(const std::string& name);
std::string name_at(u32 address);                    // a name as the game's memory has it -> as Picture::name is written

// ---- its dots
// Which of its sixteen colours the dot has that lies so far from the picture's first one. Faces of the disc's models go over their
// picture's edge, most by one dot: there it is a dot of what lies beside it on its sheet, which goes round from edge to edge.
// Where nothing lies it is 0
u8 dot(Number number, int across, int down);

} // namespace thing_pictures
