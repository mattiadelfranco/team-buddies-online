// wav.cpp - see wav.h. Numbers are written byte by byte, the lowest first, whatever the PC's own order is.
#include "wav.h"
#include <cstring>

namespace converter {
namespace {

class Header {
public:
    void name(const char* four_letters) {
        std::memcpy(&bytes[at_], four_letters, 4);
        at_ += 4;
    }
    void number(uint32_t value, int size) {
        for (int i = 0; i < size; i++) bytes[at_++] = (uint8_t)(value >> (i * 8));
    }
    std::array<uint8_t, WAV_HEADER_BYTES> bytes{};

private:
    size_t at_ = 0;
};

}  // namespace

std::array<uint8_t, WAV_HEADER_BYTES> wav_header(uint32_t values, int ears, int rate) {
    constexpr uint32_t VALUE_BYTES = 2, NAME_AND_SIZE = 8, FORMAT_BYTES = 16, PLAIN_VALUES = 1;
    const uint32_t data = values * VALUE_BYTES, frame = (uint32_t)ears * VALUE_BYTES;
    Header header;
    header.name("RIFF");
    header.number(WAV_HEADER_BYTES - NAME_AND_SIZE + data, 4);
    header.name("WAVE");
    header.name("fmt ");
    header.number(FORMAT_BYTES, 4);
    header.number(PLAIN_VALUES, 2);
    header.number((uint32_t)ears, 2);
    header.number((uint32_t)rate, 4);
    header.number((uint32_t)rate * frame, 4);
    header.number(frame, 2);
    header.number(VALUE_BYTES * 8, 2);
    header.name("data");
    header.number(data, 4);
    return header.bytes;
}

}  // namespace converter
