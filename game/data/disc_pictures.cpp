// disc_pictures.cpp - see disc_pictures.h. A .TIM is a header of two words, a block of colours when the second word says so,
// and a block of dots. Everything is in the order of the console: the lowest byte first.
#include "disc_pictures.h"
#include "converter/measures.h"

namespace disc_pictures {
namespace {

constexpr u32 KIND = 7, SIXTEEN_COLOURS = 0, MANY_COLOURS = 1, HAS_COLOURS = 8;     // in the second one
constexpr size_t HEADER_BYTES = 8, BLOCK_HEADER_BYTES = 12, LEFT_AT = 4, TOP_AT = 6, WIDTH_AT = 8, HEIGHT_AT = 10;

u32 half(const u8* at) { return at[0] | (u32)at[1] << 8; }
u32 word(const u8* at) { return half(at) | half(at + 2) << 16; }

// A rectangle of the video memory. What goes along it is counted in its places of two bytes
struct Block {
    u32 left = 0, top = 0, width = 0, height = 0;
    const u8* content = nullptr;
    size_t bytes = 0;                                // with its own header

    // false: it does not end inside the `rest` of the file, so many bytes
    bool read(const u8* at, size_t rest) {
        if (rest < BLOCK_HEADER_BYTES) return false;
        bytes = word(at);
        left = half(at + LEFT_AT);
        top = half(at + TOP_AT);
        width = half(at + WIDTH_AT);
        height = half(at + HEIGHT_AT);
        content = at + BLOCK_HEADER_BYTES;
        return bytes <= rest && bytes >= BLOCK_HEADER_BYTES && (u64)width * height * 2 <= bytes - BLOCK_HEADER_BYTES;
    }
};

std::vector<u16> colours_in(const Block& block) {
    std::vector<u16> colours((size_t)block.width * block.height);
    for (size_t i = 0; i < colours.size(); i++) colours[i] = (u16)half(block.content + i * 2);
    return colours;
}

// Two dots a byte, the left one in its lower half
std::vector<u8> dots_of_sixteen_colours(const Block& block) {
    std::vector<u8> dots;
    const size_t bytes = (size_t)block.width * block.height * 2;
    dots.reserve(bytes * 2);
    for (size_t i = 0; i < bytes; i++) {
        dots.push_back(block.content[i] & 15);
        dots.push_back(block.content[i] >> 4);
    }
    return dots;
}

bool read_measures(const u8* file, size_t bytes, Picture& out) {
    using namespace measures::picture;
    if (bytes < WORDS * 4) return false;
    const auto said = [&](Word which) { return word(file + which * 4); };
    out.width = said(WIDTH);
    out.height = said(HEIGHT);
    out.place = {said(LEFT), said(TOP)};
    out.colours_in_row = said(COLOURS_IN_ROW);
    out.colours.resize((size_t)out.colours_in_row * said(ROWS_OF_COLOURS));
    out.number = said(DOTS);
    return true;
}

} // namespace

bool read(const u8* file, size_t bytes, Picture& out) {
    out = Picture{};
    if (bytes < HEADER_BYTES) return false;
    if (word(file) == measures::picture::MEASURED) return read_measures(file, bytes, out);
    if (word(file) != measures::picture::OF_DISC) return false;
    const u32 how = word(file + 4), kind = how & KIND;
    if (kind != SIXTEEN_COLOURS && kind != MANY_COLOURS) return false;

    size_t at = HEADER_BYTES;
    Block colours, dots;
    if (how & HAS_COLOURS) {
        if (!colours.read(file + at, bytes - at)) return false;
        at += colours.bytes;
    }
    if (!dots.read(file + at, bytes - at)) return false;

    const u32 dots_in_place = kind == SIXTEEN_COLOURS ? 4 : 2;
    out.place = {dots.left * dots_in_place, dots.top};
    out.width = dots.width * dots_in_place;
    out.height = dots.height;
    if (kind == SIXTEEN_COLOURS) out.dots = dots_of_sixteen_colours(dots);
    else out.dots.assign(dots.content, dots.content + (size_t)dots.width * dots.height * 2);
    out.number = measures::crc32(dots.content, (size_t)dots.width * dots.height * 2);
    if (how & HAS_COLOURS) {
        out.colours = colours_in(colours);
        out.colours_in_row = colours.width;
    }
    return true;
}

} // namespace disc_pictures
