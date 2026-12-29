// disc_pictures.h - a picture as the disc's files have it (a .TIM file), read into what a drawing needs: which colour each
// dot has, and the colours. Only this file's .cpp knows how a .TIM is written.
#pragma once
#include "game/recompiled/rec.h"
#include <cstddef>
#include <vector>

namespace disc_pictures {

struct Picture {
    u32 width = 0, height = 0;                       // in dots
    std::vector<u8> dots;                            // row after row: the place of its colour in a row of colours
    // Rows of colours, one after the other: a picture can have several, and be drawn with any of them. Empty when the
    // file has none, as those that are drawn with the colours of another
    std::vector<u16> colours;                        // five bits each of red, green and blue from the lowest, then the see-through bit
    u32 colours_in_row = 0;                          // it can be less than what a dot can ask for
};

// The `bytes` of a file into `out`. false, and an empty `out`: it is no .TIM, it is cut short (a level that somebody made
// can bring any file), or its dots are colours themselves (whole screens, as those of the loading)
bool read(const u8* file, size_t bytes, Picture& out);

} // namespace disc_pictures
