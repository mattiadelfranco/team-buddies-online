// ground_pictures.cpp - see ground_pictures.h. The file is the measures of a picture (converter/measures.h), of no size, and then two
// numbers of 64 bits for each: the hash of its dots and that of its colours. The lowest byte comes first.
#include "ground_pictures.h"
#include "converter/measures.h"

namespace ground_pictures {
namespace {

constexpr size_t HEADER = measures::picture::WORDS * 4, ENTRY = 16;
constexpr uint32_t COLOURS_IN_ROW = 16;

uint64_t number_at(const uint8_t* at) {
    uint64_t number = 0;
    for (int byte = 7; byte >= 0; byte--) number = number << 8 | at[byte];
    return number;
}

void add_number(std::vector<uint8_t>& file, uint64_t number) {
    measures::add_word(file, (uint32_t)number);
    measures::add_word(file, (uint32_t)(number >> 32));
}

} // namespace

std::vector<uint8_t> file_of(const Known& pictures) {
    uint32_t header[measures::picture::WORDS] = {measures::picture::MEASURED};
    header[measures::picture::COLOURS_IN_ROW] = COLOURS_IN_ROW;
    header[measures::picture::ROWS_OF_COLOURS] = (uint32_t)pictures.size();
    std::vector<uint8_t> file;
    for (const uint32_t word : header) measures::add_word(file, word);
    for (const ground::KnownTile* one : pictures) {
        add_number(file, one->picture);
        add_number(file, one->colours);
    }
    return file;
}

Known read(const uint8_t* file, size_t bytes) {
    Known pictures;
    if (bytes < HEADER || (uint32_t)number_at(file) != measures::picture::MEASURED) return pictures;
    for (size_t at = HEADER; at + ENTRY <= bytes; at += ENTRY) {
        const ground::KnownTile* const one = ground::known_tile(number_at(file + at), number_at(file + at + ENTRY / 2));
        if (!one) return {};
        pictures.push_back(one);
    }
    return pictures;
}

} // namespace ground_pictures
