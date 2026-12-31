// drawn_level.cpp - see drawn_level.h
#include "drawn_level.h"
#include "bundles.h"
#include "ground_pictures.h"
#include "shared/ground/ground_sheet.h"
#include "shared/ground/tile_drawing.h"
#include "shared/tbmap.h"
#include <map>

namespace drawn_level {
namespace {

enum Part : size_t { PICTURES = 0, TERRAIN = 4 };      // of a level's seven files

// The pictures lie in four lines, one that the level has in more than one row of colours only once. There are free places at the end,
// for what the level's author puts there
constexpr u32 LINES = 4, FREE = 24, WHOLE_COLUMNS = 4;         // a square finds its picture in steps of so many columns

// place: where each of the pictures is, by its number
ground::PictureSheet sheet_of(const ground_pictures::Known& pictures, std::vector<u32>& place) {
    ground::PictureSheet sheet;
    std::map<uint64_t, u32> places;
    for (const ground::KnownTile* const one : pictures) place.push_back(places.emplace(one->picture, (u32)places.size()).first->second);
    const u32 needed = ((u32)places.size() + FREE + LINES - 1) / LINES;
    sheet.columns = (needed + WHOLE_COLUMNS - 1) / WHOLE_COLUMNS * WHOLE_COLUMNS;
    sheet.lines = LINES;
    sheet.pictures.resize(sheet.columns * sheet.lines);
    for (size_t i = 0; i < pictures.size(); i++) {
        const ground::Tile drawing = ground::drawing_of(*pictures[i]);
        sheet.pictures[place[i]] = drawing.dots;
        sheet.colours.push_back(drawing.colours);
    }
    return sheet;
}

} // namespace

std::vector<u8> of(const std::vector<u8>& level) {
    Bundle files;
    if (!tbmap::read_bind(level, files) || files.size() <= TERRAIN) return level;
    std::vector<u8>& shown = files[PICTURES].second;
    const ground_pictures::Known pictures = ground_pictures::read(shown.data(), shown.size());
    if (pictures.empty()) return level;
    std::vector<u32> place;
    const ground::PictureSheet sheet = sheet_of(pictures, place);
    shown = ground::file_of(sheet);
    ground::change_shown_pictures(files[TERRAIN].second, [&](ground::ShownPicture& one) {      // side by side before
        const u32 now = place.at(one.column);
        one.column = now % sheet.columns;
        one.line = now / sheet.columns;
    });
    return tbmap::make_bind(files);
}

} // namespace drawn_level
