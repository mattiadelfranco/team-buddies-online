// buddies_dat.cpp - see buddies_dat.h.
#include "buddies_dat.h"

namespace converter {
namespace {

// The archive begins with its index: "BD", u16 how many entries, then for each of them u32 sector and u32 bytes
constexpr uint32_t INDEX_COUNT = 2, INDEX_ROWS = 4, ROW_BYTES = 8;

} // namespace

BuddiesDat::BuddiesDat(DiscImage& disc) : disc_(disc), archive_(disc.find("BUDDIES.DAT")) {
    const std::vector<uint8_t> head = disc.data(archive_.first_sector, INDEX_ROWS);
    if (head[0] != 'B' || head[1] != 'D') throw DiscError("BUDDIES.DAT has no index");
    const uint32_t entries = little_endian_16(&head[INDEX_COUNT]);
    const std::vector<uint8_t> index = disc.data(archive_.first_sector, INDEX_ROWS + entries * ROW_BYTES);
    for (uint32_t i = 0; i < entries; i++) {
        const uint8_t* row = &index[INDEX_ROWS + i * ROW_BYTES];
        const DiscFile entry = {little_endian_32(row), little_endian_32(row + 4)};
        if ((uint64_t)entry.first_sector * DiscImage::DATA_BYTES + entry.bytes > archive_.bytes)
            throw DiscError("entry " + std::to_string(i) + " of BUDDIES.DAT goes past its end");
        entries_.push_back(entry);
    }
}

std::vector<uint8_t> BuddiesDat::entry(uint32_t number) {
    if (number >= count()) throw DiscError("BUDDIES.DAT has no entry " + std::to_string(number));
    const DiscFile& entry = entries_[number];
    return disc_.data(archive_.first_sector + entry.first_sector, entry.bytes);
}

} // namespace converter
