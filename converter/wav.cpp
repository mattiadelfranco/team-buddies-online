// wav.cpp - see wav.h. Numbers are written byte by byte, the lowest first, whatever the PC's own order is.
#include "wav.h"

namespace converter {
namespace {

constexpr uint32_t VALUE_BYTES = 2, NAME_AND_SIZE = 8, HEADER_BYTES = 44;

void add_name(std::vector<uint8_t>& bytes, const char* four_letters) { bytes.insert(bytes.end(), four_letters, four_letters + 4); }

void add_number(std::vector<uint8_t>& bytes, uint32_t value, int size) {
    for (int i = 0; i < size; i++) bytes.push_back((uint8_t)(value >> (i * 8)));
}

// The chunk that samplers read: how a sound is played as a note, which means nothing here, and its one loop
constexpr uint32_t LOOP_BYTES = 24, SAMPLER_BYTES = 36 + LOOP_BYTES;
void add_loop(std::vector<uint8_t>& bytes, uint32_t from, uint32_t last, int rate) {
    constexpr uint32_t A_SECOND_IN_NS = 1000000000, MIDDLE_C = 60, FORWARDS = 0, FOR_EVER = 0;
    add_name(bytes, "smpl");
    add_number(bytes, SAMPLER_BYTES, 4);
    add_number(bytes, 0, 4);                         // the maker of the sampler, and which one of theirs
    add_number(bytes, 0, 4);
    add_number(bytes, A_SECOND_IN_NS / (uint32_t)rate, 4);
    add_number(bytes, MIDDLE_C, 4);
    for (int i = 0; i < 3; i++) add_number(bytes, 0, 4);   // a finer pitch; a time code and its place
    add_number(bytes, 1, 4);                         // loops
    add_number(bytes, 0, 4);                         // nothing after them
    add_number(bytes, 0, 4);                         // the loop's own number
    add_number(bytes, FORWARDS, 4);
    add_number(bytes, from, 4);
    add_number(bytes, last, 4);
    add_number(bytes, 0, 4);                         // a fraction of a value
    add_number(bytes, FOR_EVER, 4);
}

std::vector<uint8_t> header_before(uint32_t values, const WavFormat& format, uint32_t bytes_after) {
    constexpr uint32_t FORMAT_BYTES = 16, PLAIN_VALUES = 1;
    const uint32_t data = values * VALUE_BYTES, frame = (uint32_t)format.ears * VALUE_BYTES;
    std::vector<uint8_t> bytes;
    bytes.reserve(HEADER_BYTES);
    add_name(bytes, "RIFF");
    add_number(bytes, HEADER_BYTES - NAME_AND_SIZE + data + bytes_after, 4);
    add_name(bytes, "WAVE");
    add_name(bytes, "fmt ");
    add_number(bytes, FORMAT_BYTES, 4);
    add_number(bytes, PLAIN_VALUES, 2);
    add_number(bytes, (uint32_t)format.ears, 2);
    add_number(bytes, (uint32_t)format.rate, 4);
    add_number(bytes, (uint32_t)format.rate * frame, 4);
    add_number(bytes, frame, 2);
    add_number(bytes, VALUE_BYTES * 8, 2);
    add_name(bytes, "data");
    add_number(bytes, data, 4);
    return bytes;
}

}  // namespace

std::vector<uint8_t> wav_header(uint32_t values, const WavFormat& format) { return header_before(values, format, 0); }

std::vector<uint8_t> wav_file(const std::vector<int16_t>& values, const WavFormat& format, uint32_t repeats_from) {
    const bool repeats = repeats_from != NO_REPEAT;
    std::vector<uint8_t> bytes = header_before((uint32_t)values.size(), format, repeats ? NAME_AND_SIZE + SAMPLER_BYTES : 0);
    add_values(bytes, values);
    if (repeats) add_loop(bytes, repeats_from, (uint32_t)values.size() - 1, format.rate);
    return bytes;
}

void add_values(std::vector<uint8_t>& bytes, const std::vector<int16_t>& values) {
    bytes.reserve(bytes.size() + values.size() * VALUE_BYTES);
    for (const int16_t value : values) add_number(bytes, (uint16_t)value, VALUE_BYTES);
}

}  // namespace converter
