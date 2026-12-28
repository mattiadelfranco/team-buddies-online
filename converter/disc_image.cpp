// disc_image.cpp - see disc_image.h.
#include "disc_image.h"
#include <algorithm>
#include <cctype>
#include <cstring>

namespace converter {
namespace fs = std::filesystem;

uint32_t little_endian_32(const uint8_t* at) {
    return (uint32_t)at[0] | (uint32_t)at[1] << 8 | (uint32_t)at[2] << 16 | (uint32_t)at[3] << 24;
}
uint16_t little_endian_16(const uint8_t* at) { return (uint16_t)(at[0] | at[1] << 8); }

namespace {

// The file a .cue names first: the track with the disc's files. The music tracks some images have after it are not needed.
fs::path first_file_of(const fs::path& cue) {
    std::ifstream text(cue);
    if (!text) throw DiscError("the .cue file can't be opened");
    const std::string before = "FILE \"";
    for (std::string line; std::getline(text, line);) {
        const size_t from = line.find(before);
        if (from == std::string::npos) continue;
        const size_t name = from + before.size(), end = line.find('"', name);
        if (end == std::string::npos) break;
        const std::string file = line.substr(name, end - name);
        const fs::path as_written = cue.parent_path() / fs::path(file);
        std::error_code ignored;
        if (fs::exists(as_written, ignored)) return as_written;
        try {
            return cue.parent_path() / fs::u8path(file);   // on Windows a .cue may be in another code page than the system's
        } catch (const std::exception&) {
            return as_written;
        }
    }
    throw DiscError("the .cue file names no image");
}

bool same_name(const std::string& a, const std::string& b) {
    return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](unsigned char x, unsigned char y) {
        return std::toupper(x) == std::toupper(y);
    });
}

// ISO 9660: the volume's description is in sector 16 and holds the record of the root folder. A record:
constexpr uint32_t VOLUME_SECTOR = 16, ROOT_RECORD = 156;
constexpr uint32_t RECORD_LENGTH = 0, RECORD_SECTOR = 2, RECORD_BYTES = 10, RECORD_NAME_LENGTH = 32, RECORD_NAME = 33;

DiscFile file_of_record(const uint8_t* record) {
    return {little_endian_32(record + RECORD_SECTOR), little_endian_32(record + RECORD_BYTES)};
}

} // namespace

DiscImage::DiscImage(const fs::path& cue) : image_(first_file_of(cue), std::ios::binary) {
    if (!image_) throw DiscError("the disc image can't be opened");
}

void DiscImage::raw_sectors(uint32_t first, uint32_t count, uint8_t* out) {
    image_.clear();
    image_.seekg((std::streamoff)first * RAW_BYTES);
    image_.read(reinterpret_cast<char*>(out), (std::streamsize)count * RAW_BYTES);
    if (!image_) throw DiscError("the disc image ends too early, or can't be read");
}

std::vector<uint8_t> DiscImage::data(uint32_t first_sector, uint32_t bytes) {
    constexpr uint32_t DATA_BEGINS = 24;          // after the header of a raw sector
    constexpr uint32_t SECTORS_AT_ONCE = 64;
    std::vector<uint8_t> out, raw(SECTORS_AT_ONCE * RAW_BYTES);
    while (out.size() < bytes) {
        const uint32_t left = bytes - (uint32_t)out.size();
        const uint32_t sectors = std::min((left - 1) / DATA_BYTES + 1, SECTORS_AT_ONCE);
        raw_sectors(first_sector, sectors, raw.data());
        for (uint32_t i = 0; i < sectors; i++) {
            const uint8_t* from = &raw[i * RAW_BYTES + DATA_BEGINS];
            out.insert(out.end(), from, from + std::min(bytes - (uint32_t)out.size(), DATA_BYTES));
        }
        first_sector += sectors;
    }
    return out;
}

std::vector<uint8_t> DiscImage::read(const DiscFile& file) { return data(file.first_sector, file.bytes); }

DiscFile DiscImage::find(const std::string& name) {
    const std::vector<uint8_t> volume = data(VOLUME_SECTOR, DATA_BYTES);
    if (std::memcmp(&volume[1], "CD001", 5) != 0) throw DiscError("the image is not a disc with files");
    const DiscFile root = file_of_record(&volume[ROOT_RECORD]);
    constexpr uint32_t LARGEST_FOLDER = 1u << 20; // a damaged image could say anything
    if (root.bytes > LARGEST_FOLDER) throw DiscError("the disc's folder can't be read");
    const std::vector<uint8_t> folder = read(root);
    for (size_t at = 0; at + RECORD_NAME < folder.size();) {
        const uint8_t* record = &folder[at];
        const size_t length = record[RECORD_LENGTH];
        if (length == 0) {                        // no record goes over the end of a sector: the next one begins there
            at = (at / DATA_BYTES + 1) * DATA_BYTES;
            continue;
        }
        const size_t letters = record[RECORD_NAME_LENGTH];
        if (length < RECORD_NAME + letters || at + length > folder.size()) break;
        std::string found(reinterpret_cast<const char*>(record + RECORD_NAME), letters);
        found = found.substr(0, found.find(';'));  // ";1", its version
        if (same_name(found, name)) return file_of_record(record);
        at += length;
    }
    throw DiscError("the disc has no file " + name);
}

} // namespace converter
