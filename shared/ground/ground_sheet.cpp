// ground_sheet.cpp - see ground_sheet.h
#include "ground_sheet.h"
#include <tuple>

namespace ground {
namespace {

constexpr uint32_t MARK = 0x10, SIXTEEN_COLOURS_WITH_ROWS = 8, BLOCKS = 8, BLOCK_HEADER = 12, DOTS_IN_HALF = 4;
constexpr uint32_t COLOURS = std::tuple_size<RowOfColours>::value;
constexpr size_t WIDE = 8, HIGH = 10;                          // in a block's header

uint32_t half(const Bytes& bytes, size_t at) { return bytes.at(at) | (uint32_t)bytes.at(at + 1) << 8; }
uint32_t word(const Bytes& bytes, size_t at) { return half(bytes, at) | half(bytes, at + 2) << 16; }
void put_half(Bytes& bytes, size_t at, uint32_t value) {
    bytes.at(at) = (uint8_t)value;
    bytes.at(at + 1) = (uint8_t)(value >> 8);
}
void add_half(Bytes& bytes, uint32_t value) {
    bytes.push_back((uint8_t)value);
    bytes.push_back((uint8_t)(value >> 8));
}
void add_word(Bytes& bytes, uint32_t value) {
    add_half(bytes, value & 0xFFFF);
    add_half(bytes, value >> 16);
}
void add_block_header(Bytes& bytes, uint32_t content, uint32_t wide, uint32_t high) {
    add_word(bytes, BLOCK_HEADER + content);
    for (const uint32_t value : {0u, 0u, wide, high}) add_half(bytes, value);
}

// Where the dots of a picture's row are, two in a byte
size_t row_at(const PictureSheet& sheet, size_t picture, size_t row) {
    const size_t line = picture / sheet.columns, column = picture % sheet.columns;
    return ((line * TILE + row) * sheet.columns + column) * TILE / 2;
}

} // namespace

bool read_sheet(const Bytes& file, PictureSheet& sheet) {
    sheet = {};
    if (file.size() < BLOCKS + BLOCK_HEADER || word(file, 0) != MARK || word(file, 4) != SIXTEEN_COLOURS_WITH_ROWS) return false;
    const size_t dots_block = BLOCKS + (size_t)word(file, BLOCKS);
    const uint32_t in_row = half(file, BLOCKS + WIDE), rows = half(file, BLOCKS + HIGH);
    if (dots_block + BLOCK_HEADER > file.size() || in_row != COLOURS || BLOCKS + BLOCK_HEADER + (size_t)rows * COLOURS * 2 > dots_block) return false;
    const uint32_t wide = half(file, dots_block + WIDE) * DOTS_IN_HALF, high = half(file, dots_block + HIGH);
    const size_t dots = dots_block + BLOCK_HEADER;
    if (!wide || !high || wide % TILE || high % TILE || dots + (size_t)wide * high / 2 > file.size()) return false;

    sheet.columns = wide / TILE;
    sheet.lines = high / TILE;
    sheet.colours.resize(rows);
    for (size_t row = 0; row < rows; row++)
        for (size_t i = 0; i < COLOURS; i++) sheet.colours[row][i] = (uint16_t)half(file, BLOCKS + BLOCK_HEADER + (row * COLOURS + i) * 2);
    sheet.pictures.resize((size_t)sheet.columns * sheet.lines);
    for (size_t picture = 0; picture < sheet.pictures.size(); picture++)
        for (size_t row = 0; row < TILE; row++)
            for (size_t dot = 0; dot < TILE; dot++) {
                const uint8_t two = file[dots + row_at(sheet, picture, row) + dot / 2];
                sheet.pictures[picture][row][dot] = dot & 1 ? two >> 4 : two & 15;
            }
    return true;
}

Bytes file_of(const PictureSheet& sheet) {
    Bytes file;
    add_word(file, MARK);
    add_word(file, SIXTEEN_COLOURS_WITH_ROWS);
    add_block_header(file, (uint32_t)sheet.colours.size() * COLOURS * 2, COLOURS, (uint32_t)sheet.colours.size());
    for (const RowOfColours& row : sheet.colours)
        for (const uint16_t colour : row) add_half(file, colour);

    const uint32_t wide = sheet.columns * TILE, high = sheet.lines * TILE;
    add_block_header(file, wide / 2 * high, wide / DOTS_IN_HALF, high);
    const size_t dots = file.size();
    file.resize(dots + (size_t)wide / 2 * high);
    for (size_t picture = 0; picture < sheet.pictures.size(); picture++)
        for (size_t row = 0; row < TILE; row++)
            for (size_t dot = 0; dot < TILE; dot += 2) {
                const auto& from = sheet.pictures[picture][row];
                file[dots + row_at(sheet, picture, row) + dot / 2] = (uint8_t)(from[dot] | from[dot + 1] << 4);
            }
    return file;
}

void change_shown_pictures(Bytes& terrain, const std::function<void(ShownPicture&)>& see) {
    constexpr size_t COUNTS = 4, SIZES = 8, HEADER = 12, NAME = 32, THING = 20, SQUARE = 28, FRAME = 12, KINDS = 4;   // a square has four kinds of ground
    constexpr size_t ACROSS = 0, DOWN = 2, ROW = 7;            // in a square and in a frame: the first corner's place, somewhere in its picture
    const auto change = [&](size_t at) {
        const uint32_t across = half(terrain, at + ACROSS), down = terrain.at(at + DOWN);
        ShownPicture shown = {across / TILE, down / TILE, terrain.at(at + ROW)};
        see(shown);
        put_half(terrain, at + ACROSS, shown.column * TILE + across % TILE);
        terrain.at(at + DOWN) = (uint8_t)(shown.line * TILE + down % TILE);
        terrain.at(at + ROW) = (uint8_t)shown.colours;
    };
    const size_t corners_across = half(terrain, SIZES), corners_down = half(terrain, SIZES + 2);
    const size_t squares = (corners_across - 1) * (corners_down - 1);
    size_t at = HEADER + half(terrain, COUNTS) * NAME + half(terrain, COUNTS + 2) * THING;
    at += 2 + half(terrain, at) * THING;                       // the vehicles
    at += corners_across * corners_down * 2;                   // the heights
    for (size_t i = 0; i < squares; i++, at += SQUARE) change(at);
    at += squares * KINDS;
    const size_t frames = half(terrain, at);
    at += 2;
    for (size_t i = 0; i < frames; i++, at += FRAME) change(at);
}

} // namespace ground
