// disc_pictures.h - a picture's file, read into what a drawing needs: which colour each dot has, and the colours. A level that somebody
// made has whole ones (a .TIM file, as on the disc); of the disc's own the game's data has the measures alone (game/data/measures.h),
// and then all dots are missing. Only this file's .cpp knows how either is written.
#pragma once
#include "game/recompiled/rec.h"
#include <cstddef>
#include <vector>

namespace disc_pictures {

// In dots, on sheets of 256 x 256, sixteen side by side in a row
struct Place { u32 left = 0, top = 0; };

struct Picture {
    u32 width = 0, height = 0;                       // in dots
    Place place;                                     // where its file wants it among the others: the console had all on such sheets
    std::vector<u8> dots;                            // row after row: the place of its colour in a row of colours. Empty: only its measures are known
    u32 number = 0;                                  // which picture it is: the CRC-32 of its dots, as its file has them
    // Rows of colours, one after the other: a picture can have several, and be drawn with any of them. Empty when the
    // file has none, as those that are drawn with the colours of another. All 0 where only its measures are known
    std::vector<u16> colours;                        // five bits each of red, green and blue from the lowest, then the see-through bit
    u32 colours_in_row = 0;                          // it can be less than what a dot can ask for
};

// The `bytes` of a file into `out`. false, and an empty `out`: it is no picture, it is cut short (a level that somebody made
// can bring any file), or its dots are colours themselves (whole screens, as those of the loading)
bool read(const u8* file, size_t bytes, Picture& out);

} // namespace disc_pictures
