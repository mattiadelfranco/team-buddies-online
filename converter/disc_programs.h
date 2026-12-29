// disc_programs.h - the game's programs on the disc, each at the place in the console's memory it runs at: some of the game's
// numbers are in them and in no file of data.
#pragma once
#include "disc_image.h"

namespace converter {

class DiscPrograms {
public:
    explicit DiscPrograms(DiscImage& disc);

    // `count` bytes as they are at an address of the console once a battle's programs are loaded; one of them has them all
    const uint8_t* bytes_at(uint32_t address, uint32_t count) const;

private:
    struct Program {
        uint32_t begins;                          // its address
        std::vector<uint8_t> bytes;
    };
    std::vector<Program> programs_;               // one that is loaded over another's end comes before it
};

} // namespace converter
