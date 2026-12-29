// drawn_level.cpp - see drawn_level.h. The level editor's docs/FORMATS.md describes the files.
#include "drawn_level.h"
#include "bundles.h"
#include "ground_pictures.h"
#include "game/console/psx.h"
#include "shared/ground/tile_drawing.h"
#include "shared/tbmap.h"
#include <map>

namespace drawn_level {
namespace {

using ground::TILE;

enum Part : size_t { PICTURES = 0, TERRAIN = 4 };      // of a level's seven files

u32 half(const std::vector<u8>& bytes, size_t at) { return bytes.at(at) | (u32)bytes.at(at + 1) << 8; }
void put_half(std::vector<u8>& bytes, size_t at, u32 value) {
    bytes.at(at) = (u8)value;
    bytes.at(at + 1) = (u8)(value >> 8);
}
void add_half(std::vector<u8>& bytes, u32 value) {
    bytes.push_back((u8)value);
    bytes.push_back((u8)(value >> 8));
}
void add_word(std::vector<u8>& bytes, u32 value) {
    add_half(bytes, value & 0xFFFF);
    add_half(bytes, value >> 16);
}

// The pictures lie in four rows, one that the level has in more than one row of colours only once. There are free places at the end,
// for what the level's author puts there
class Sheet {
public:
    static constexpr u32 ROWS = 4, FREE = 24, WHOLE_COLUMNS = 4;   // a square finds its picture in steps of so many columns

    explicit Sheet(const ground_pictures::Known& pictures) {
        std::map<uint64_t, u32> places;
        for (const ground::KnownTile* const one : pictures) place_.push_back(places.emplace(one->picture, (u32)places.size()).first->second);
        const u32 needed = ((u32)places.size() + FREE + ROWS - 1) / ROWS;
        columns_ = (needed + WHOLE_COLUMNS - 1) / WHOLE_COLUMNS * WHOLE_COLUMNS;
    }
    u32 across(u32 picture) const { return place_.at(picture) % columns_ * TILE; }
    u32 down(u32 picture) const { return place_.at(picture) / columns_ * TILE; }
    u32 wide() const { return columns_ * TILE; }
    static constexpr u32 deep() { return ROWS * TILE; }

private:
    std::vector<u32> place_;                           // by the pictures' numbers
    u32 columns_;
};

// A picture of 16 colours as the PlayStation has them (TIM): a row of colours for each of the drawings, two dots in a byte
std::vector<u8> picture_of(const ground_pictures::Known& pictures, const Sheet& sheet) {
    constexpr u32 MARK = 0x10, SIXTEEN_COLOURS_WITH_ROWS = 8, BLOCK_HEADER = 12, COLOURS = 16, DOTS_IN_HALF = 4;
    std::vector<ground::Tile> drawings;
    for (const ground::KnownTile* const one : pictures) drawings.push_back(ground::drawing_of(*one));

    std::vector<u8> file;
    add_word(file, MARK);
    add_word(file, SIXTEEN_COLOURS_WITH_ROWS);
    add_word(file, BLOCK_HEADER + (u32)drawings.size() * COLOURS * 2);
    for (const u32 value : {0u, 0u, COLOURS, (u32)drawings.size()}) add_half(file, value);
    for (const ground::Tile& one : drawings)
        for (const uint16_t colour : one.colours) add_half(file, colour);

    const size_t row_bytes = sheet.wide() / 2;
    add_word(file, BLOCK_HEADER + (u32)row_bytes * Sheet::deep());
    for (const u32 value : {0u, 0u, sheet.wide() / DOTS_IN_HALF, Sheet::deep()}) add_half(file, value);
    const size_t dots = file.size();
    file.resize(dots + row_bytes * Sheet::deep());
    for (u32 i = 0; i < drawings.size(); i++)
        for (u32 row = 0; row < TILE; row++)
            for (u32 column = 0; column < TILE; column += 2) {
                const auto& from = drawings[i].dots[row];
                file[dots + (sheet.down(i) + row) * row_bytes + (sheet.across(i) + column) / 2] = (u8)(from[column] | from[column + 1] << 4);
            }
    return file;
}

// Where the squares and the frames of the moving ones find their pictures: side by side before, in the sheet's rows now
void move_pictures(std::vector<u8>& terrain, const Sheet& sheet) {
    constexpr size_t COUNTS = 4, SIZES = 8, HEADER = 12, NAME = 32, THING = 20, SQUARE = 28, FRAME = 12, KINDS = 4;   // a square has four kinds of ground
    const auto move = [&](size_t at) {
        const u32 across = half(terrain, at), picture = across / TILE;
        put_half(terrain, at, sheet.across(picture) + across % TILE);
        terrain.at(at + 2) = (u8)(sheet.down(picture) + terrain.at(at + 2) % TILE);
    };
    const size_t corners_across = half(terrain, SIZES), corners_down = half(terrain, SIZES + 2);
    const size_t squares = (corners_across - 1) * (corners_down - 1);
    size_t at = HEADER + half(terrain, COUNTS) * NAME + half(terrain, COUNTS + 2) * THING;
    at += 2 + half(terrain, at) * THING;               // the vehicles
    at += corners_across * corners_down * 2;           // the heights
    for (size_t i = 0; i < squares; i++, at += SQUARE) move(at);
    at += squares * KINDS;
    const size_t frames = half(terrain, at);
    at += 2;
    for (size_t i = 0; i < frames; i++, at += FRAME) move(at);
}

} // namespace

std::vector<u8> of(const std::vector<u8>& level) {
    Bundle files;
    if (!tbmap::read_bind(level, files) || files.size() <= TERRAIN) return level;
    std::vector<u8>& shown = files[PICTURES].second;
    const ground_pictures::Known pictures = ground_pictures::read(shown.data(), shown.size());
    if (pictures.empty()) return level;
    const Sheet sheet(pictures);
    shown = picture_of(pictures, sheet);
    move_pictures(files[TERRAIN].second, sheet);
    return tbmap::make_bind(files);
}

} // namespace drawn_level
