// disc_image.h - the player's disc image (a .cue and its .bin): its sectors, and the files in its root folder.
#pragma once
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace converter {

// The disc image can't be read, or is not what it should be
struct DiscError : std::runtime_error {
    using std::runtime_error::runtime_error;
};

struct DiscFile {
    uint32_t first_sector;
    uint32_t bytes;
};

class DiscImage {
public:
    static constexpr uint32_t RAW_BYTES = 2352;   // of a sector, with its header and its error correction
    static constexpr uint32_t DATA_BYTES = 2048;  // of a sector that holds a part of a file

    explicit DiscImage(const std::filesystem::path& cue);

    DiscFile find(const std::string& name);       // in the root folder, where all of this disc's files are
    std::vector<uint8_t> read(const DiscFile& file);

    void raw_sectors(uint32_t first, uint32_t count, uint8_t* out);           // RAW_BYTES each: sound is in such sectors
    std::vector<uint8_t> data(uint32_t first_sector, uint32_t bytes);

private:
    std::ifstream image_;
};

uint32_t little_endian_32(const uint8_t* at);
uint16_t little_endian_16(const uint8_t* at);

} // namespace converter
