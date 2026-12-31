// level_of_ours.cpp - see level_of_ours.h
#include "level_of_ours.h"
#include "ground/known_tiles.h"
#include "ground/pad_names.h"
#include "ground/ground_sheet.h"
#include "ground/tile_drawing.h"
#include "measures.h"
#include "picture_names.h"
#include "team_colours.h"
#include <algorithm>
#include <array>
#include <set>

namespace level_of_ours {
namespace {

using ground::PictureSheet;
using ground::ShownPicture;
using ground::TILE;

enum Part : size_t { GROUND_PICTURES = 0, TERRAIN = 4 };       // of a level's seven files

uint64_t name_of(const ground::Tile& tile) {
    constexpr int SIDE = TILE + 2 * picture_names::PAD;
    std::vector<uint32_t> colours;
    colours.reserve((size_t)SIDE * SIDE);
    const auto inside = [](int at) { return (size_t)std::clamp(at - picture_names::PAD, 0, TILE - 1); };
    for (int down = 0; down < SIDE; down++)
        for (int across = 0; across < SIDE; across++)
            colours.push_back(picture_names::rgba_of(tile.colours[tile.dots[inside(down)][inside(across)]]));
    return picture_names::hash(colours.data(), SIDE, SIDE);
}

// The pictures of a level's ground, one after the other made ours. The places on the sheet stay; the rows of colours are new, one for
// each picture in each of the colours that the ground shows it in
class Ground {
public:
    Ground(PictureSheet& sheet, const Pictures& pictures) : was_(sheet), now_(sheet) {
        now_.colours.clear();
        for (const auto& one : pictures) names_.insert(one.first);
    }

    // What a square showed -> its row of colours now
    uint32_t row_of(const ShownPicture& shown) {
        const size_t place = place_of(shown);
        const auto [its, is_new] = rows_.emplace(std::pair(place, shown.colours), (uint32_t)now_.colours.size());
        if (is_new) {
            const ground::Tile tile = {was_.pictures.at(place), was_.colours.at(shown.colours)};
            now_.colours.push_back(ours_or_its_authors(tile, place));
            places_of_names_.push_back({name_of(tile), place});
        }
        return its->second;
    }

    // Those that no square shows can be of the disc's too. The author's can be waiting there to be painted with
    void finish() {
        std::set<size_t> shown;
        for (const auto& one : rows_) shown.insert(one.first.first);
        for (size_t place = 0; place < was_.pictures.size(); place++) {
            if (shown.count(place) || is_empty(was_.pictures[place])) continue;
            const ground::KnownTile* const known = known_by_dots(was_.pictures[place]);
            if (known) now_.pictures[place] = ground::drawing_of(*known).dots;
            else if (!keep_its_authors(place)) now_.pictures[place] = {};
        }
    }

    const PictureSheet& sheet() const { return now_; }
    // The old name of each picture that the ground shows, and its new one: not known until all are drawn, as a drawing is one for all colours
    std::map<uint64_t, uint64_t> new_names() const {
        std::map<uint64_t, uint64_t> names;
        for (size_t row = 0; row < places_of_names_.size(); row++) {
            const auto& [name, place] = places_of_names_[row];
            names[name] = name_of({now_.pictures[place], now_.colours[row]});
            for (int colour = 0; colour < team_colours::COLOURS; colour++) {      // a crate pad has the same names either way
                const uint64_t name_as_pad = ground::name_of_pad(was_.pictures[place], colour);
                if (name_as_pad) names[name_as_pad] = name_as_pad;
            }
        }
        return names;
    }
    int not_known() const { return not_known_; }

private:
    size_t place_of(const ShownPicture& shown) const { return (size_t)shown.line * was_.columns + shown.column; }
    static bool is_empty(const ground::TileDots& dots) { return dots == ground::TileDots{}; }

    static const ground::KnownTile* known_by_dots(const ground::TileDots& dots) {
        if (const ground::KnownTile* const drawn = ground::drawn_tile({dots, {}})) return drawn;
        const ground::KnownTiles all = ground::known_tiles_of(ground::hash_of(dots));
        return all.begin() == all.end() ? nullptr : all.begin();
    }

    ground::RowOfColours ours_or_its_authors(const ground::Tile& tile, size_t place) {
        const ground::KnownTile* known = ground::known_tile(tile);
        if (!known) known = known_by_dots(tile.dots);          // in colours that the disc has not: the nearest thing that we have
        if (!known) {
            if (!names_.count(name_of(tile))) not_known_++;
            return tile.colours;
        }
        const ground::Tile drawing = ground::drawing_of(*known);
        now_.pictures[place] = drawing.dots;
        return drawing.colours;
    }

    bool keep_its_authors(size_t place) {
        for (const ground::RowOfColours& colours : was_.colours) {
            const uint64_t name = name_of({was_.pictures[place], colours});
            if (!names_.count(name)) continue;
            now_.colours.push_back(colours);
            places_of_names_.push_back({name, place});
            return true;
        }
        return false;
    }

    const PictureSheet was_;
    PictureSheet now_;
    std::set<uint64_t> names_;                         // of the author's pictures
    std::map<std::pair<size_t, uint32_t>, uint32_t> rows_;
    std::vector<std::pair<uint64_t, size_t>> places_of_names_;     // of each row: what its picture was called, and where that is
    int not_known_ = 0;
};

} // namespace

bool of(const std::vector<uint8_t>& level, const Pictures& pictures, Made& made, std::string& err) {
    made = {};
    std::vector<std::pair<std::string, std::vector<uint8_t>>> files;
    PictureSheet sheet;
    if (!tbmap::read_bind(level, files) || files.size() <= TERRAIN || !ground::read_sheet(files[GROUND_PICTURES].second, sheet)) {
        err = "the pictures of its ground are not as the game has them";
        return false;
    }
    Ground of_level(sheet, pictures);
    ground::change_shown_pictures(files[TERRAIN].second, [&](ShownPicture& shown) { shown.colours = of_level.row_of(shown); });
    of_level.finish();
    if (of_level.not_known()) {
        err = "its ground shows " + std::to_string(of_level.not_known()) + " pictures that are neither the game's nor in textures/";
        return false;
    }
    if (of_level.sheet().colours.size() > ground::MOST_ROWS_OF_COLOURS) {
        err = "its ground shows too many pictures";
        return false;
    }
    files[GROUND_PICTURES].second = ground::file_of(of_level.sheet());

    try {
        for (size_t i = 0; i < files.size(); i++)
            if (i != GROUND_PICTURES && measures::is_bind(files[i].second)) files[i].second = measures::with_parts_changed(files[i].second, [](measures::Part& part) {
                if (part.ends_with(".LOD")) part.bytes = measures::of_model(part.bytes, [](const measures::Shape&) {});
                else part.bytes = measures::of_picture(part.bytes);
            });
    } catch (const measures::NotAsExpected& error) {
        err = error.what();
        return false;
    }
    made.level = tbmap::make_bind(files);

    const std::map<uint64_t, uint64_t> new_names = of_level.new_names();
    std::map<uint64_t, std::vector<uint8_t>> named;
    for (const auto& [name, picture] : pictures) {
        const auto now = new_names.find(name);
        if (now == new_names.end()) made.left_out++;
        else named[now->second] = picture;
    }
    made.pictures.assign(named.begin(), named.end());
    return true;
}

} // namespace level_of_ours
