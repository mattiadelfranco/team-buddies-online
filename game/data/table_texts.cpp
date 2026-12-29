// table_texts.cpp - see table_texts.h
#include "table_texts.h"
#include <algorithm>
#include <climits>

namespace table_texts {
namespace {

using text_file::File;
using text_file::Line;
using text_file::Lines;

int number(const Line& line, size_t word) { return line.whole(word, INT_MIN, INT_MAX); }

// "3/-1/7" -> its numbers, which have to be `count`
std::vector<int> joined(const Line& line, size_t word, size_t count) {
    std::vector<int> numbers;
    const std::string_view all = line.words.at(word);
    for (size_t at = 0; at <= all.size();) {
        const size_t end = std::min(all.find('/', at), all.size());
        numbers.push_back(line.whole(all.substr(at, end - at), INT_MIN, INT_MAX));
        at = end + 1;
    }
    if (numbers.size() != count) line.wrong("\"" + std::string(all) + "\" is not " + std::to_string(count) + " numbers");
    return numbers;
}

void at_least(const Line& line, size_t words) {
    if (line.words.size() < words) line.wrong("ends too soon");
}

Lines lines_of(const std::string& text, const char* mark) {
    Lines lines = text_file::read(text, mark, {}).heading;
    lines.erase(lines.begin());                        // the mark
    return lines;
}

[[noreturn]] void unknown(const Line& line) { line.wrong("there is no line that begins with " + std::string(line.words[0])); }

// How many rows, how much their lists hold, the lists, the rows: the game has its tables of the computer's Buddies so
struct Table {
    uint32_t rows_count = 0;
    File lists, rows;
};

Bytes put_together(const Table& table, std::initializer_list<uint32_t> in_lists) {
    File file;
    file.u32(table.rows_count);
    for (const uint32_t count : in_lists) file.u32(count);
    file.add(table.lists.bytes);
    file.add(table.rows.bytes);
    return std::move(file.bytes);
}

void name(File& file, std::string_view called) {
    constexpr size_t BYTES = 32;
    for (const char letter : called.substr(0, BYTES - 1)) file.u8(letter);
    file.nothing(BYTES - std::min(called.size(), BYTES - 1));
}

} // namespace

// "asks 45 0/0 50/100": question 45, and what an answer of 0 and one of 50 are worth. "joins 1001 3 7": what senses 3 and 7 say together
Bytes senses(const std::string& text) {
    Table table;
    File points, parts;                                // the lists: first all the points, then all the parts
    uint32_t point_count = 0, part_count = 0;
    for (const Line& line : lines_of(text, "TBSENSES")) {
        constexpr size_t FIRST = 3;
        at_least(line, FIRST);
        const bool joins = line.words[1] == "joins";
        if (!joins && line.words[1] != "asks") line.wrong("a sense either asks or joins");
        if (number(line, 0) != (int)table.rows_count) line.wrong("the senses have to come in order, this one is " + std::to_string(table.rows_count));
        const uint32_t count = (uint32_t)(line.words.size() - FIRST);
        for (size_t word = FIRST; word < line.words.size(); word++) {
            if (joins) parts.u32((uint32_t)number(line, word));
            else for (const int one : joined(line, word, 2)) points.u32((uint32_t)one);
        }
        (joins ? part_count : point_count) += count;
        for (const uint32_t one : {table.rows_count, (uint32_t)number(line, 2), count}) table.rows.u32(one);
        table.rows_count++;
    }
    table.lists.add(points.bytes);
    table.lists.add(parts.bytes);
    return put_together(table, {point_count, part_count});
}

// Its number, its sort, how long it may take, how much it weighs, then the orders it is made of
Bytes orders(const std::string& text) {
    Table table;
    uint32_t part_count = 0;
    for (const Line& line : lines_of(text, "TBORDERS")) {
        constexpr size_t FIRST_PART = 5;
        at_least(line, FIRST_PART);
        const uint32_t parts = (uint32_t)(line.words.size() - FIRST_PART);
        for (size_t word = FIRST_PART; word < line.words.size(); word++) table.lists.u32((uint32_t)number(line, word));
        part_count += parts;
        const auto word = [&](size_t which) { return (uint32_t)number(line, which); };
        for (const uint32_t one : {word(0), word(1), parts, word(2), word(3), word(4)}) table.rows.u32(one);
        table.rows_count++;
    }
    return put_together(table, {part_count});
}

namespace {

// The states of one mind while they are read: "3 12/3/1 5/4/2" is state 3, which sense 12 leads to order 3 and state 1
struct Mind {
    Table table;
    uint32_t ways = 0;

    void read_state(const Line& line) {
        for (size_t word = 2; word < line.words.size(); word++)
            for (const int one : joined(line, word, 3)) table.lists.u32((uint32_t)one);
        const uint32_t its_ways = (uint32_t)line.words.size() - 2;
        table.rows.u32((uint32_t)number(line, 1));
        table.rows.u32(its_ways);
        ways += its_ways;
        table.rows_count++;
    }
    Bytes bytes() const { return put_together(table, {ways}); }
};

} // namespace

Minds minds(const std::string& text) {
    std::vector<Mind> known;
    Minds all;
    Bundle* of = nullptr;
    for (const Line& line : lines_of(text, "TBMINDS")) {
        const std::string_view what = line.words[0];
        at_least(line, what == "ball" ? 1 : 2);
        if (what == "mind") {
            if (number(line, 1) != (int)known.size()) line.wrong("the minds have to come in order, this one is " + std::to_string(known.size()));
            known.emplace_back();
        } else if (what == "state") {
            if (known.empty()) line.wrong("a state before the first mind");
            known.back().read_state(line);
        } else if (what == "ball") {
            of = &all.ball;
        } else if (what == "map") {
            of = &all.of_maps[(uint32_t)line.whole(1, 0, INT_MAX)];
        } else if (what == "type") {
            line.expect(3);
            if (!of || known.empty()) line.wrong("a type of unit before its map");
            of->emplace_back(std::string(line.words[1]), known[(size_t)line.whole(2, 0, (int)known.size() - 1)].bytes());
        } else unknown(line);
    }
    return all;
}

// The model's name, its numbers, then what it can leave behind: a toy and how many
Bytes scenery(const std::string& text) {
    constexpr size_t FIRST_GIFT = 7;
    File rows, gifts;
    uint32_t types = 0, gift_count = 0;
    for (const Line& line : lines_of(text, "TBSCENERY")) {
        at_least(line, FIRST_GIFT);
        const uint32_t its_gifts = (uint32_t)(line.words.size() - FIRST_GIFT);
        const auto word = [&](size_t which) { return (uint32_t)number(line, which); };
        name(rows, line.words[0]);
        for (const uint32_t one : {word(1), word(2), word(3), its_gifts, gift_count, word(4), word(5), word(6)}) rows.u32(one);
        for (size_t gift = FIRST_GIFT; gift < line.words.size(); gift++)
            for (const int one : joined(line, gift, 2)) gifts.u32((uint32_t)one);
        gift_count += its_gifts;
        types++;
    }
    File file;
    for (const uint32_t one : {0u, types, gift_count}) file.u32(one);
    file.add(rows.bytes);
    file.add(gifts.bytes);
    return std::move(file.bytes);
}

// "row" begins a way to start, "team" one of its teams: for each of its units the type, the weapon, the vehicle and whether it has a crate
Bytes first_units(const std::string& text) {
    File rows, teams, units;
    uint32_t row_count = 0, team_count = 0, unit_count = 0, teams_of_row = 0;
    const auto end_row = [&] {
        if (!row_count) return;
        rows.u32(teams_of_row);
        rows.u32(team_count - teams_of_row);
        teams_of_row = 0;
    };
    for (const Line& line : lines_of(text, "TBFIRSTUNITS")) {
        if (line.words[0] == "row") {
            end_row();
            row_count++;
        } else if (line.words[0] == "team") {
            if (!row_count) line.wrong("a team before the first row");
            const uint32_t its_units = (uint32_t)line.words.size() - 1;
            teams.u32(its_units);
            teams.u32(unit_count);
            for (size_t word = 1; word < line.words.size(); word++)
                for (const int one : joined(line, word, 4)) units.u32((uint32_t)one);
            unit_count += its_units;
            teams_of_row++;
            team_count++;
        } else unknown(line);
    }
    end_row();
    File file;
    file.u32(row_count);
    file.u32(team_count);
    file.add(rows.bytes);
    file.add(teams.bytes);
    file.add(units.bytes);
    return std::move(file.bytes);
}

// A map, then its battles: the type, for how many teams at most, the mission whose rules it has
Battles battles(const std::string& text) {
    Battles all;
    for (const Line& line : lines_of(text, "TBBATTLES")) {
        std::vector<Battle>& of_map = all[(uint32_t)line.whole((size_t)0, 0, INT_MAX)];
        for (size_t word = 1; word < line.words.size(); word++) {
            const std::vector<int> its = joined(line, word, 3);
            of_map.push_back({(uint32_t)its[1], (uint32_t)its[0], (uint32_t)its[2]});
        }
    }
    return all;
}

} // namespace table_texts
