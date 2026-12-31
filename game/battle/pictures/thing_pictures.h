// thing_pictures.h - the pictures a battle's things are drawn with: which there are, the colour of every dot, the colours. All of
// them are read while the battle is loaded and none changes afterwards, so that they are no part of what a step can alter:
// two PCs with the same level have the same ones, and going back some steps or joining a battle need not bring any.
//
// The battle's memory says what a thing looks like with two numbers: that of its picture and that of the row of colours.
#pragma once
#include "game/data/disc_pictures.h"
#include "game/recompiled/rec.h"
#include <array>
#include <optional>
#include <string>

namespace thing_pictures {

using Number = u32;                                  // of a picture among the battle's: 1 for the first that was added, then the next
constexpr Number NONE = 0;

struct Picture : disc_pictures::Picture {            // its place: where it really lies (picture_places.h)
    std::string name;                                // in capitals, without folder and ending: 8 letters at most
    u32 first_row = 0;                               // the number of its first row of colours; 0: it does not have sixteen to a row
    u32 first_of_port = 0;                           // of those in the colours that are the port's (team_colour_rows.h), 0: none
};

// The highest bit of a colour lets what is behind be seen, where the thing that wears the picture is one to be seen through
enum class SeeThrough { AS_IN_FILE, EVERY_COLOUR, ALL_BUT_BLACK };

// Where a picture is in the game's memory while a file is read: itself, how long it is, and its name
struct InFile {
    u32 at, bytes;
    std::string name;
};

void forget_all();
// A name that is there already keeps the picture it has. With no place it gets the one that is next
Number add(const InFile& file, SeeThrough see_through, const std::optional<disc_pictures::Place>& place = {});

u32 count();
u32 battle();                                        // another number for each battle: whoever keeps what it made of the pictures knows it is old

// ---- the colours by rows of sixteen
// Things that are alike in another team's colours, or white for a moment, show one picture with another row. The rows of a picture
// have consecutive numbers, in its file's order
constexpr u32 IN_ROW = 16, NO_ROW = 0, WHITE_ROW = 1;   // white: for what has just been hit
using Row = std::array<u16, IN_ROW>;
const Row& row(u32 number);                          // all 0: there is none
u32 add_rows(const std::vector<Row>& added);         // of no picture in particular -> the number of the first

Number find(const std::string& name);                // NONE: there is none
const Picture& picture(Number number);               // NONE: an empty one
std::string name_at(u32 address);                    // a name as the game's memory has it -> as Picture::name is written

// The disc's own numbers, of a toy's icon and an effect's look, count the battle's pictures from 0
constexpr Number at_place(u32 place) { return place + 1; }
constexpr u32 place_of(Number number) { return number - 1; }

// ---- its dots
// Which of its sixteen colours the dot has that lies so far from the picture's first one. Faces of the disc's models go over their
// picture's edge, most by one dot: there it is a dot of what lies beside it on its sheet, which goes round from edge to edge.
// Where nothing lies it is 0, and so it is where only the picture's measures are known
u8 dot(Number number, int across, int down);

} // namespace thing_pictures
