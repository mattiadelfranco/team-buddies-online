// level_text.cpp - see level_text.h. A section of the text becomes a table of one of the files; what the text leaves out is worked
// out here (distances, folds) or is always the same. The level editor's docs/FORMATS.md describes the files.
#include "level_text.h"
#include <algorithm>
#include <array>
#include <charconv>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string_view>

namespace level_text {
namespace {

using Bytes = std::vector<uint8_t>;

// ---------------------------------------------------------------- the text
struct Line {
    int number = 0;                                    // in the text, for what is wrong with it
    std::vector<std::string_view> words;

    [[noreturn]] void wrong(const std::string& what) const { throw Error(number, what); }
    void expect(size_t count) const {
        if (words.size() != count) wrong("has " + std::to_string(words.size()) + " words, not " + std::to_string(count));
    }
    int whole(std::string_view word, int least, int most) const {
        int value = 0;
        const char* const end = word.data() + word.size();
        const auto read = std::from_chars(word.data(), end, value);
        if (read.ec != std::errc() || read.ptr != end || value < least || value > most)
            wrong("\"" + std::string(word) + "\" is not a whole number from " + std::to_string(least) + " to " + std::to_string(most));
        return value;
    }
    int whole(size_t word, int least, int most) const { return whole(words.at(word), least, most); }
    int s16(size_t word) const { return whole(word, INT16_MIN, INT16_MAX); }
    int u16(size_t word) const { return whole(word, 0, UINT16_MAX); }
    int u8(size_t word) const { return whole(word, 0, UINT8_MAX); }
};
using Lines = std::vector<Line>;

constexpr const char* SECTIONS[] = {
    "heights", "pictures", "squares", "folds", "frames", "moving squares", "models", "things", "vehicles", "ground", "areas", "ways",
    "bases", "endings", "lying toys", "crate zones", "litter", "units", "outlines", "tunnels", "powerups", "posts ahead",
    "posts at home", "rounds", "edges"};

struct Text {
    std::string name;
    int wide = 0, deep = 0;                            // in squares
    int last_line = 0;
    std::map<std::string, Lines> sections;

    const Lines& section(const char* called) const {   // without lines when the text has none of that name
        static const Lines NONE;
        const auto found = sections.find(called);
        return found == sections.end() ? NONE : found->second;
    }
};

std::vector<std::string_view> words_of(std::string_view line) {
    std::vector<std::string_view> words;
    for (size_t at = 0; (at = line.find_first_not_of(" \t\r", at)) != line.npos;) {
        const size_t end = std::min(line.find_first_of(" \t\r", at), line.size());
        words.push_back(line.substr(at, end - at));
        at = end;
    }
    return words;
}

void read_heading(Text& text, const Line& line) {
    constexpr int WIDEST = 120;                        // that a battle has room for
    if (line.words[0] == "TBLEVEL" && line.number == 1) {
        line.expect(2);
        line.whole(1, 1, 1);
    } else if (line.words[0] == "name") {
        line.expect(2);
        text.name = line.words[1];
    } else if (line.words[0] == "squares") {
        line.expect(3);
        text.wide = line.whole(1, 8, WIDEST);
        text.deep = line.whole(2, 8, WIDEST);
    } else {
        line.wrong("\"" + std::string(line.words[0]) + "\" is not known here");
    }
}

// The words are parts of `all`, which has to stay
Text read_text(std::string_view all) {
    Text text;
    Lines* section = nullptr;
    if (all.substr(0, 8) != "TBLEVEL ") throw Error(1, "is not the beginning of a level, TBLEVEL");
    for (size_t at = 0; at < all.size();) {
        const size_t end = std::min(all.find('\n', at), all.size());
        const std::string_view written = all.substr(at, end - at);
        at = end + 1;
        const Line line = {++text.last_line, words_of(written)};
        if (line.words.empty() || line.words[0][0] == '#') continue;
        if (line.words[0][0] != '[') {
            if (section) section->push_back(line);
            else read_heading(text, line);
            continue;
        }
        const size_t close = written.find(']');
        const std::string name(written.substr(1, close == written.npos ? close : close - 1));
        if (std::none_of(std::begin(SECTIONS), std::end(SECTIONS), [&](const char* one) { return name == one; }))
            line.wrong("there is no section [" + name + "]");
        if (text.sections.count(name)) line.wrong("the section [" + name + "] is there twice");
        section = &text.sections[name];
    }
    if (text.name.empty() || !text.wide) throw Error(text.last_line, "the level has no name or no number of squares");
    return text;
}

// The words of a whole section as one row, for a table whose lines are only there to be read more easily
struct Word { const Line* line; std::string_view word; };
std::vector<Word> all_words(const Text& text, const char* section, size_t count) {
    std::vector<Word> words;
    for (const Line& line : text.section(section))
        for (const std::string_view word : line.words) words.push_back({&line, word});
    if (words.size() != count)
        throw Error(words.empty() ? text.last_line : words.back().line->number,
                    std::string("[") + section + "] has " + std::to_string(words.size()) + " entries, not " + std::to_string(count));
    return words;
}

// ---------------------------------------------------------------- the files
struct File {
    Bytes bytes;

    void u8(int value) { bytes.push_back((uint8_t)value); }
    void u16(int value) { u8(value); u8(value >> 8); }   // or s16
    void u32(uint32_t value) { u16((int)(value & 0xFFFF)); u16((int)(value >> 16)); }
    void nothing(size_t count) { bytes.insert(bytes.end(), count, 0); }
    void add(const Bytes& others) { bytes.insert(bytes.end(), others.begin(), others.end()); }
};

int half_squares(int squares) { return squares * 2; }

// ---------------------------------------------------------------- the ground: <name>.PND
constexpr int CELL = 64;                               // pixels of the big picture that a square shows, across and down

struct Picture { int column, row, palette; };
struct Shown { Picture picture; int turn; };           // on a square

// How a square's picture lies: whether it begins at the far end of its cell, across and down, and how far from there the corners
// of the two sides are. The letters a to h
struct Turn { int far_across, far_down; std::array<int, 4> sides; };
constexpr Turn TURNS[] = {
    {0, 0, {63, 0, 0, 63}}, {0, 0, {0, 63, 63, 0}}, {1, 0, {0, 63, -63, 0}}, {1, 0, {-63, 0, 0, 63}},
    {0, 1, {63, 0, 0, -63}}, {0, 1, {0, -63, 63, 0}}, {1, 1, {-63, 0, 0, -63}}, {1, 1, {0, -63, -63, 0}}};

std::vector<Picture> read_pictures(const Text& text) {
    std::vector<Picture> pictures;
    for (const Line& line : text.section("pictures")) {
        line.expect(3);
        pictures.push_back({line.whole(0, 0, UINT16_MAX / CELL), line.whole(1, 0, UINT8_MAX / CELL), line.u8(2)});
    }
    return pictures;
}

// A picture's number and the letter of its turn, as 17c
Shown shown_by(const Word& entry, const std::vector<Picture>& pictures) {
    const int turn = entry.word.back() - 'a';
    if (turn < 0 || turn >= (int)std::size(TURNS)) entry.line->wrong("\"" + std::string(entry.word) + "\" does not end with a letter from a to h");
    return {pictures[(size_t)entry.line->whole(entry.word.substr(0, entry.word.size() - 1), 0, (int)pictures.size() - 1)], turn};
}

void add_shown(File& file, const Shown& shown) {
    const Turn& turn = TURNS[shown.turn];
    file.u16(shown.picture.column * CELL + turn.far_across * (CELL - 1));
    file.u8(shown.picture.row * CELL + turn.far_down * (CELL - 1));
    for (const int side : turn.sides) file.u8(side);
    file.u8(shown.picture.palette);
}

constexpr uint32_t PLAIN_COLOUR = 0x00808080;          // a picture's own colours, neither lighter nor darker

constexpr int FOLDED = 3;
int fold_nearer_to_level(const std::vector<int>& heights, int corner, int corners_in_a_row) {
    const int north_west = heights[(size_t)corner], north_east = heights[(size_t)corner + 1];
    const int south_west = heights[(size_t)(corner + corners_in_a_row)], south_east = heights[(size_t)(corner + corners_in_a_row) + 1];
    return std::abs(north_west - south_east) > std::abs(north_east - south_west) ? FOLDED : 0;
}

void add_models_and_things(File& file, const Text& text) {
    constexpr size_t NAME_BYTES = 32;
    constexpr int ALL_ROUND = UINT16_MAX;
    const Lines &models = text.section("models"), &things = text.section("things");
    if (models.size() > UINT16_MAX || things.size() > UINT16_MAX) throw Error(text.last_line, "the level has too many models or things");
    std::map<std::string_view, uint32_t> number_of;
    file.u16((int)models.size());
    file.u16((int)things.size());
    file.u16(text.wide + 1);
    file.u16(text.deep + 1);
    for (const Line& line : models) {
        line.expect(1);
        const std::string_view name = line.words[0];
        if (name.size() >= NAME_BYTES) line.wrong("the name is too long");
        if (!number_of.emplace(name, (uint32_t)number_of.size()).second) line.wrong("the model is there twice");
        file.bytes.insert(file.bytes.end(), name.begin(), name.end());
        file.nothing(NAME_BYTES - name.size());
    }
    for (const Line& line : things) {
        line.expect(7);
        const auto model = number_of.find(line.words[0]);
        if (model == number_of.end()) line.wrong("\"" + std::string(line.words[0]) + "\" is not among the models");
        file.u32(model->second);
        for (size_t word = 1; word <= 5; word++) file.u16(line.s16(word));   // x, height, z, type, tilt
        file.u16(line.whole(6, 0, ALL_ROUND));
        file.nothing(4);
    }
    const Lines& vehicles = text.section("vehicles");
    file.u16((int)vehicles.size());
    for (const Line& line : vehicles) {
        line.expect(5);
        file.nothing(4);
        for (size_t word = 0; word <= 3; word++) file.u16(line.s16(word));   // x, height, z, type
        file.nothing(2);
        file.u16(line.whole(4, 0, ALL_ROUND));
        file.nothing(4);
    }
}

void add_moving_squares(File& file, const Text& text, const std::vector<Picture>& pictures) {
    constexpr int TICKS_A_FRAME = 4;
    size_t frames = 0;
    for (const Line& line : text.section("frames")) frames += line.words.size();
    if (frames > INT16_MAX) throw Error(text.last_line, "the level has too many frames");
    file.u16((int)frames);
    for (const Word& entry : all_words(text, "frames", frames)) {
        add_shown(file, shown_by(entry, pictures));
        file.u32(PLAIN_COLOUR);
    }
    const Lines& moving = text.section("moving squares");
    file.u16((int)moving.size());
    for (const Line& line : moving) {
        line.expect(5);
        file.u16(line.whole(1, 0, text.deep - 1) * text.wide + line.whole(0, 0, text.wide - 1));
        file.u8(line.u8(2));
        file.nothing(3);
        file.u16(TICKS_A_FRAME);
        const int first = line.whole(3, 0, (int)frames - 1);
        file.u16(line.whole(4, 1, (int)frames - first));
        file.nothing(2);
        file.u32((uint32_t)first);
    }
}

Bytes ground_file(const Text& text) {
    const int corners_in_a_row = text.wide + 1;
    const size_t squares = (size_t)(text.wide * text.deep);
    File file;
    for (const char letter : {'P', 'S', 'M', '0'}) file.u8(letter);
    add_models_and_things(file, text);

    std::vector<int> heights;
    for (const Word& entry : all_words(text, "heights", (size_t)(corners_in_a_row * (text.deep + 1))))
        heights.push_back(entry.line->whole(entry.word, INT16_MIN, INT16_MAX));
    for (const int height : heights) file.u16(height);

    std::map<int, int> folds;                          // the squares that have one of their own
    for (const Line& line : text.section("folds")) {
        line.expect(3);
        const int fold = line.whole(2, 0, FOLDED);
        if (fold != 0 && fold != FOLDED) line.wrong("a fold is 0 or 3");
        folds[line.whole(1, 0, text.deep - 1) * text.wide + line.whole(0, 0, text.wide - 1)] = fold;
    }
    const std::vector<Picture> pictures = read_pictures(text);
    const std::vector<Word> shown = all_words(text, "squares", squares);
    for (int square = 0; square < (int)squares; square++) {
        constexpr int CORNERS = 4;
        add_shown(file, shown_by(shown[(size_t)square], pictures));
        for (int corner = 0; corner < CORNERS; corner++) file.u32(PLAIN_COLOUR);
        const auto own = folds.find(square);
        const int first_corner = square / text.wide * corners_in_a_row + square % text.wide;
        file.u32((uint32_t)(own != folds.end() ? own->second : fold_nearer_to_level(heights, first_corner, corners_in_a_row)));
    }
    file.nothing(squares * 4);                         // where the disc has the kinds of ground once more, for no one
    add_moving_squares(file, text, pictures);
    return file.bytes;
}

// ---------------------------------------------------------------- the kinds of ground: <name>.PTH
// A row of half squares a line, a character each: a digit in base 16, or . for 0
std::vector<int> read_grid(const Text& text, const char* section) {
    const size_t wide = (size_t)half_squares(text.wide), deep = (size_t)half_squares(text.deep);
    const Lines& lines = text.section(section);
    if (lines.empty()) return std::vector<int>(wide * deep, 0);
    if (lines.size() != deep) lines.back().wrong(std::string("[") + section + "] has " + std::to_string(lines.size()) + " rows, not " + std::to_string(deep));
    std::vector<int> cells;
    for (const Line& line : lines) {
        line.expect(1);
        if (line.words[0].size() != wide) line.wrong("the row has " + std::to_string(line.words[0].size()) + " characters, not " + std::to_string(wide));
        for (const char character : line.words[0]) {
            constexpr std::string_view DIGITS = "0123456789abcdef";
            const size_t digit = character == '.' ? 0 : DIGITS.find(character);
            if (digit == DIGITS.npos) line.wrong(std::string("'") + character + "' is not a digit");
            cells.push_back((int)digit);
        }
    }
    return cells;
}

Bytes kinds_file(const Text& text) {
    constexpr int AREAS = 8;
    File file;
    const std::vector<int> kinds = read_grid(text, "ground"), areas = read_grid(text, "areas");
    for (size_t cell = 0; cell < kinds.size(); cell++) file.u8(kinds[cell] | areas[cell] << 4);
    std::array<std::vector<const Line*>, AREAS> ways;
    for (const Line& line : text.section("ways")) {
        line.expect(3);
        ways[(size_t)line.whole(0, 0, AREAS - 1)].push_back(&line);
    }
    for (const auto& from_area : ways) {
        file.u16((int)from_area.size());
        file.nothing(2);
        for (const Line* line : from_area) {
            file.u16(line->u16(1));
            file.u16(line->u16(2));
        }
    }
    return file.bytes;
}

// ---------------------------------------------------------------- what the battle finds there: <name>.PLD
struct Point { int x, z, out_x, out_z; };
struct Way { bool closed; std::vector<Point> points; };

// The lines of an outline or a round: "closed" or "open", then its points
std::vector<Way> read_ways(const Text& text, const char* section) {
    std::vector<Way> ways;
    const Lines& lines = text.section(section);
    for (const Line& line : lines) {
        if (line.words[0] == "closed" || line.words[0] == "open") {
            line.expect(1);
            ways.push_back({line.words[0] == "closed", {}});
            continue;
        }
        if (ways.empty()) line.wrong("the points come after a line \"closed\" or \"open\"");
        line.expect(4);
        ways.back().points.push_back({line.s16(0), line.s16(1), line.s16(2), line.s16(3)});
    }
    for (const Way& way : ways) if (way.points.empty()) lines.back().wrong(std::string("[") + section + "] has a way without points");
    return ways;
}

// The whole part of the square root, in whole numbers: the same on every system
uint32_t root_of(uint64_t square) {
    uint32_t root = 0;
    for (uint32_t bit = 1u << 16; bit; bit >>= 1)
        if ((uint64_t)(root | bit) * (root | bit) <= square) root |= bit;
    return root;
}

void add_points(File& file, const Way& way) {
    constexpr uint32_t NO_WAY_ON = 46340;              // the distance after the last point of an open one
    const size_t count = way.points.size();
    file.u32((uint32_t)count);
    for (size_t i = 0; i < count; i++) {
        const Point &here = way.points[i], &next = way.points[(i + 1) % count];
        const int64_t across = next.x - here.x, down = next.z - here.z;
        for (const int number : {here.x, here.z, here.out_x, here.out_z}) file.u16(number);
        file.u32(!way.closed && i + 1 == count ? NO_WAY_ON : root_of((uint64_t)(across * across + down * down)));
    }
}

// A part that is a list of records, each made of a line's numbers
template <typename AddRecord>
Bytes list_part(const Text& text, const char* section, size_t words, AddRecord add_record) {
    File file;
    const Lines& lines = text.section(section);
    file.u32((uint32_t)lines.size());
    for (const Line& line : lines) {
        line.expect(words);
        add_record(file, line);
    }
    return file.bytes;
}

// x, nothing, z, and a number or nothing
void add_spot(File& file, const Line& line) {
    file.u16(line.s16(0));
    file.nothing(2);
    file.u16(line.s16(1));
    file.u16(line.words.size() > 2 ? line.u16(2) : 0);
}

void add_base(File& file, const Line& line) {
    constexpr int SQUARE = 512;                        // a pad is as large as a square of the ground
    for (const int number : {line.s16(0), line.s16(1), SQUARE, SQUARE}) file.u16(number);
}

void add_tunnel(File& file, const Line& line) {
    for (size_t word = 0; word < 6; word++) file.u16(line.u16(word));
}

void add_powerup(File& file, const Line& line) {
    file.u16(line.s16(0));
    file.u16(line.s16(1));
}

// A zone's half squares in the order they are drawn from by chance, those side by side as row:first column-last column
std::vector<int> read_zone(const Line& line, int wide, int deep) {
    std::vector<int> cells;
    for (const std::string_view word : line.words) {
        const size_t colon = word.find(':'), dash = word.find('-');
        if (colon == word.npos || dash == word.npos || dash < colon) line.wrong("\"" + std::string(word) + "\" is not row:first-last");
        const int row = line.whole(word.substr(0, colon), 0, deep - 1);
        const int first = line.whole(word.substr(colon + 1, dash - colon - 1), 0, wide - 1), last = line.whole(word.substr(dash + 1), first, wide - 1);
        for (int column = first; column <= last; column++) cells.push_back(row * wide + column);
    }
    return cells;
}

Bytes zones_part(const Text& text) {
    File file;
    const Lines& lines = text.section("crate zones");
    file.u32((uint32_t)lines.size());
    for (const Line& line : lines) {
        const std::vector<int> cells = read_zone(line, half_squares(text.wide), half_squares(text.deep));
        file.u32((uint32_t)cells.size());
        for (const int cell : cells) file.u16(cell);
        if (cells.size() % 2) file.nothing(2);         // the next number begins at a multiple of four
    }
    return file.bytes;
}

Bytes units_part(const Text& text) {
    File file;
    const Lines& lines = text.section("units");
    int sides = 1;
    for (const Line& line : lines) {
        line.expect(5);
        sides = std::max(sides, line.u8(1) + 1);
    }
    file.u16((int)lines.size());
    file.u16(sides);
    for (const Line& line : lines) {
        file.u16(line.u16(0));
        file.u8(line.u8(1));
        file.u8(line.u8(2));
        file.u16(line.s16(3));
        file.u16(line.s16(4));
    }
    return file.bytes;
}

Bytes outlines_part(const Text& text) {
    File file;
    const std::vector<Way> outlines = read_ways(text, "outlines");
    file.u32((uint32_t)outlines.size());
    for (const Way& outline : outlines) add_points(file, outline);
    return file.bytes;
}

Bytes rounds_part(const Text& text) {
    File file;
    const std::vector<Way> rounds = read_ways(text, "rounds");
    file.u32((uint32_t)rounds.size());
    for (const Way& round : rounds) {
        file.u32(round.closed ? 0 : 1);
        add_points(file, round);
    }
    return file.bytes;
}

Bytes places_file(const Text& text) {
    const Bytes none(4, 0);                            // a list without records
    const Bytes parts[] = {
        list_part(text, "bases", 2, add_base),
        list_part(text, "endings", 2, add_spot),
        list_part(text, "lying toys", 3, add_spot),
        zones_part(text),
        list_part(text, "litter", 2, add_spot),
        none,
        units_part(text),
        outlines_part(text),
        none,
        none,
        list_part(text, "tunnels", 6, add_tunnel),
        none,
        list_part(text, "powerups", 2, add_powerup),
        none,
        list_part(text, "posts ahead", 3, add_spot),
        list_part(text, "posts at home", 3, add_spot),
        rounds_part(text),
    };
    constexpr size_t BEFORE_THE_LIST = 8;              // the battles pass over them
    File file;
    file.nothing(BEFORE_THE_LIST);
    size_t begins = std::size(parts) * 4;              // counted from the list of where the parts begin
    for (const Bytes& part : parts) {
        file.u32((uint32_t)begins);
        begins += part.size();
    }
    for (const Bytes& part : parts) file.add(part);
    return file.bytes;
}

// ---------------------------------------------------------------- the edges of high land: <name>.CL2
struct Corner { int x, y, z, out_x, out_z, outline_from, outline_to; };   // all after z are of the edge to the next one
struct Sector { int number; std::vector<int> edges; };
struct Land { int outline; bool ended; std::vector<Corner> corners; std::vector<Sector> sectors; };

std::vector<Land> read_lands(const Text& text) {
    std::vector<Land> lands;
    const Lines& lines = text.section("edges");
    for (const Line& line : lines) {
        if (line.words[0] == "outline") {
            line.expect(2);
            lands.push_back({line.u8(1), false, {}, {}});
            continue;
        }
        if (lands.empty()) line.wrong("the corners come after a line \"outline\"");
        Land& land = lands.back();
        if (line.words[0] == "sector") {
            if (!land.ended || line.words.size() < 3) line.wrong("a sector comes after the last corner, and has a number and edges");
            Sector sector = {line.u8(1), {}};
            for (size_t word = 2; word < line.words.size(); word++) sector.edges.push_back(line.whole(word, 0, (int)land.corners.size() - 2));
            land.sectors.push_back(sector);
            continue;
        }
        if (land.ended) line.wrong("there is no corner after the last one");
        if (line.words[0] == "end") {
            line.expect(4);
            land.corners.push_back({line.s16(1), line.s16(2), line.s16(3), 0, 0, 0, 0});
            land.ended = true;
        } else {
            line.expect(7);
            land.corners.push_back({line.s16(0), line.s16(1), line.s16(2), line.s16(3), line.s16(4), line.u8(5), line.u8(6)});
        }
    }
    constexpr size_t MOST_CORNERS = 256;               // an edge names its two with a byte each
    for (const Land& land : lands)
        if (!land.ended || land.corners.size() < 2 || land.corners.size() > MOST_CORNERS || land.sectors.size() > UINT8_MAX)
            lines.back().wrong("[edges] has a land without an end, without edges or with too many");
    return lands;
}

Bytes edges_file(const Text& text) {
    File file;
    const std::vector<Land> lands = read_lands(text);
    file.u32((uint32_t)lands.size());
    for (const Land& land : lands) {
        file.u16((int)land.corners.size());
        file.u8((int)land.sectors.size());
        file.u8(land.outline);
        for (const Corner& corner : land.corners) for (const int number : {corner.x, corner.y, corner.z, 0}) file.u16(number);
        for (const Corner& corner : land.corners) for (const int number : {corner.out_x, 0, corner.out_z, 0}) file.u16(number);
        for (const Sector& sector : land.sectors) {
            file.nothing(4);                           // the battle's own, for its list of the sector's edges
            file.u8(sector.number);
            file.u8(land.outline);
            file.u16((int)sector.edges.size());
            for (const int edge : sector.edges) {
                const Corner& corner = land.corners[(size_t)edge];
                for (const int number : {edge, edge + 1, corner.outline_from, corner.outline_to}) file.u8(number);
            }
        }
    }
    return file.bytes;
}

} // namespace

std::vector<std::pair<std::string, std::vector<uint8_t>>> files_of(const std::string& all) {
    const Text text = read_text(all);
    return {{text.name + ".PLD", places_file(text)},
            {text.name + ".PND", ground_file(text)},
            {text.name + ".CL2", edges_file(text)},
            {text.name + ".PTH", kinds_file(text)}};
}

} // namespace level_text
