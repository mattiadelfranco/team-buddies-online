// level_pictures.cpp - see level_pictures.h. The file is a "BIND", files put together: its name, how many they are, a row for each (its
// name, where it begins, how many bytes) and then the files.
#include "level_pictures.h"
#include "disc_image.h"
#include <cstring>

namespace converter {
namespace {

constexpr size_t COUNT = 4, ROWS = 8, ROW = 40;        // where they are
constexpr size_t BEGINS = 32, BYTES = 36;              // of a row
constexpr uint32_t FILES = 7, KEPT = 3;                // the ground's big picture, the other pictures, the models

uint32_t number_at(const std::vector<uint8_t>& bytes, size_t at) {
    return bytes[at] | bytes[at + 1] << 8 | bytes[at + 2] << 16 | (uint32_t)bytes[at + 3] << 24;
}

void put_number(std::vector<uint8_t>& bytes, size_t at, uint32_t number) {
    for (size_t i = 0; i < 4; i++) bytes[at + i] = (uint8_t)(number >> 8 * i);
}

} // namespace

std::vector<uint8_t> level_pictures(const std::vector<uint8_t>& level) {
    constexpr size_t FIRST_FILE = ROWS + FILES * ROW, FIRST_KEPT_FILE = ROWS + KEPT * ROW;
    if (level.size() < FIRST_FILE || memcmp(level.data(), "BIND", COUNT) != 0 || number_at(level, COUNT) != FILES)
        throw DiscError("a level is not as it has to be");
    const size_t last = ROWS + (KEPT - 1) * ROW;
    const size_t end = (size_t)number_at(level, last + BEGINS) + number_at(level, last + BYTES);
    if (end < FIRST_FILE || end > level.size()) throw DiscError("a level's pictures and models are not all there");

    std::vector<uint8_t> kept(level.begin(), level.begin() + FIRST_KEPT_FILE);
    kept.insert(kept.end(), level.begin() + FIRST_FILE, level.begin() + (std::ptrdiff_t)end);
    put_number(kept, COUNT, KEPT);
    for (size_t row = ROWS; row < FIRST_KEPT_FILE; row += ROW)
        put_number(kept, row + BEGINS, number_at(level, row + BEGINS) - (uint32_t)(FIRST_FILE - FIRST_KEPT_FILE));
    return kept;
}

} // namespace converter
