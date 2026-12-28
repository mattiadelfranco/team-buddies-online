// buddies_dat.h - BUDDIES.DAT, the disc's archive with nearly all of the game's data. Its files have no names, only numbers.
#pragma once
#include "disc_image.h"

namespace converter {

class BuddiesDat {
public:
    explicit BuddiesDat(DiscImage& disc);

    uint32_t count() const { return (uint32_t)entries_.size(); }
    std::vector<uint8_t> entry(uint32_t number);

private:
    DiscImage& disc_;
    DiscFile archive_;
    std::vector<DiscFile> entries_;   // first_sector counts from the archive's own
};

} // namespace converter
