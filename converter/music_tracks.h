// music_tracks.h - the disc's music, as the values an ordinary audio file has.
//
// A music file holds several songs at once, a sector of each in turn, so that the drive could play one while it read past
// the others. A song is what the sectors of one channel hold, from one place of the file to another.
#pragma once
#include "adpcm.h"
#include <cstddef>
#include <cstdint>
#include <vector>

namespace converter {

constexpr size_t RAW_SECTOR_BYTES = 2352;            // a sector with what the drive needs around its data

// Values in one, whether they are for one ear or shared by two. Of the kind this disc has, four bits each
constexpr uint32_t VALUES_OF_SECTOR = 18 * 8 * adpcm::VALUES_OF_UNIT;

struct SectorOfMusic {
    bool is_sound;
    uint8_t file, channel;
    bool two_ears;
    int rate;                                        // values a second, for each ear
};
SectorOfMusic look_at_sector(const uint8_t* raw);

// Reads one song, a sector after the other: what stands in one is foretold from the one before.
class SongReader {
public:
    // Adds what the sector holds: left and right in turn, or the one ear a song has
    void read(const uint8_t* raw, std::vector<int16_t>& values);

private:
    adpcm::Before ears_[2];
};

}  // namespace converter
