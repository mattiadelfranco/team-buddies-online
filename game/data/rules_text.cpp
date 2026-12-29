// rules_text.cpp - see rules_text.h. A record of the script is made of each sensor, rule and ending. What a rule asks and what it does are
// records of their own there, which rules name by number: here they get their numbers, in the order of the text. The level editor's
// docs/FORMATS.md, "Mission script", describes the script; what nothing reads of it stays 0.
#include "rules_text.h"
#include <algorithm>
#include <array>
#include <functional>
#include <map>

namespace rules_text {
namespace {

using text_file::Bytes;
using text_file::File;
using text_file::Line;
using text_file::Lines;

constexpr int NONE = -1;
constexpr int LAST_CORNER = 239;                       // of the half squares of the widest map there can be, 120 squares

// The records by the number that each begins with
enum Sort { RULE = 1, UNITS_BACK, SENSOR, CONDITION, WON, LOST, BURNT, TEAM, TURNED, ANIMATION, SCENERY, STEAM, BONUS, MOST_POINTS, FEWEST_POINTS };

// ---------------------------------------------------------------- a line of words and numbers
// Whether a line goes as a pattern does, from its word `first` on. A letter of the pattern stands for a number, which is put in
// `values` under it, or for a place in a list: A and B are sensors, S is a sensor too but never "none"
using Values = std::map<char, int>;

struct Known { int sensors = 0, rules = 0, animations = 0; };   // how many of each the text has

std::vector<std::string> split(const std::string& pattern) {
    std::vector<std::string> words(1);
    for (const char letter : pattern) {
        if (letter == ' ') words.emplace_back();
        else words.back() += letter;
    }
    return words;
}

bool stands_for_number(const std::string& word) { return word.size() == 1 && word[0] >= 'A' && word[0] <= 'Z'; }

bool goes_as(const Line& line, size_t first, const std::string& pattern) {
    const std::vector<std::string> words = split(pattern);
    if (line.words.size() != first + words.size()) return false;
    for (size_t i = 0; i < words.size(); i++)
        if (!stands_for_number(words[i]) && line.words[first + i] != words[i]) return false;
    return true;
}

Values values_of(const Line& line, size_t first, const std::string& pattern, const Known& known) {
    Values values;
    const std::vector<std::string> words = split(pattern);
    for (size_t i = 0; i < words.size(); i++) {
        if (!stands_for_number(words[i])) continue;
        const char letter = words[i][0];
        const std::string_view word = line.words[first + i];
        if (letter == 'A' || letter == 'B') values[letter] = word == "none" ? NONE : line.whole(word, 0, known.sensors - 1);
        else if (letter == 'S') values[letter] = line.whole(word, 0, known.sensors - 1);
        else values[letter] = line.whole(word, INT32_MIN, INT32_MAX);
    }
    return values;
}

// ---------------------------------------------------------------- what is asked and what is done
struct Step { const char* pattern; int operation; int value; };   // value: when the pattern has no V

constexpr Step TESTS[] = {
    {"A is V", 0, 0}, {"A below V", 1, 0}, {"A above V", 2, 0},
    {"A is sensor B", 7, NONE}, {"A is switch B", 8, NONE}, {"A below sensor B", 9, NONE}, {"A below switch B", 10, NONE},
    {"A above sensor B", 11, NONE}, {"A above switch B", 12, NONE},
    {"A just taken", 13, 1}, {"A just left", 13, 0}, {"A belongs to V", 14, 0}};
constexpr Step ACTIONS[] = {
    {"take V from A", 3, 0}, {"add V to A", 4, 0}, {"lower A by V", 5, 0}, {"raise A by V", 6, 0},
    {"start A", 15, NONE}, {"stop A", 16, NONE}, {"mark V", 19, 0}, {"message V", 20, 0}};

class Conditions {
public:
    explicit Conditions(const Known& known) : known_(known) {}

    // The line from its word `first` on -> the number of its record
    template <size_t COUNT> int add(const Line& line, size_t first, const Step (&steps)[COUNT]) {
        for (const Step& step : steps) {
            if (!goes_as(line, first, step.pattern)) continue;
            Values values = values_of(line, first, step.pattern, known_);
            const auto number = [&](char letter, int otherwise) { return values.count(letter) ? values[letter] : otherwise; };
            file_.u32(CONDITION);
            for (const int word : {number('A', NONE), step.operation, number('V', step.value), number('B', NONE)}) file_.u32((uint32_t)word);
            return count_++;
        }
        line.wrong("is not something that can be asked or done here");
    }
    // A line of a rule or an ending: "when" and what is asked, "do" and what is done
    bool take(const Line& line, std::vector<int>& numbers) {
        if (line.words[0] == "when") numbers.push_back(add(line, 1, TESTS));
        else if (line.words[0] == "do") numbers.push_back(add(line, 1, ACTIONS));
        else return false;
        return true;
    }
    int count() const { return count_; }
    const File& file() const { return file_; }

private:
    const Known& known_;
    File file_;
    int count_ = 0;
};

void add_words(File& file, const std::vector<int>& words) {
    for (const int word : words) file.u32((uint32_t)word);
}

// The numbers behind a line's first `skipped` words, no more of them than the game has room for
std::vector<int> numbers_after(const Line& line, size_t skipped, size_t most) {
    std::vector<int> numbers;
    for (size_t i = skipped; i < line.words.size(); i++) numbers.push_back(line.whole(i, 0, UINT8_MAX));
    if (numbers.empty() || numbers.size() > most) line.wrong("has to name 1 to " + std::to_string(most));
    return numbers;
}

// ---------------------------------------------------------------- the sensors
constexpr const char* MEASURES[] = {"alive", "inside", "health", "temperature", "taken", "clock", "goal", "items", "riding"};
constexpr const char* WHO[] = {"everybody", "teams", "animals", "players"};

// A line's words one after the other
class Words {
public:
    explicit Words(const Line& line) : line_(line) {}
    bool left() const { return at_ < line_.words.size(); }
    std::string_view next() {
        if (!left()) line_.wrong("ends too early");
        return line_.words[at_++];
    }
    int number(int least, int most) { return line_.whole(next(), least, most); }
    bool number_follows() const { return left() && line_.words[at_].find_first_not_of("-0123456789a") == std::string_view::npos; }
    template <size_t COUNT> int one_of(const char* const (&names)[COUNT]) {
        const std::string_view word = next();
        const auto found = std::find(std::begin(names), std::end(names), word);
        if (found == std::end(names)) line_.wrong("\"" + std::string(word) + "\" is not known here");
        return (int)(found - std::begin(names));
    }

private:
    const Line& line_;
    size_t at_ = 0;
};

// How much the game has room for in the list of a sensor. The disc has one with six teams, which is as far as they can go on
constexpr size_t MOST_TYPES = 4, MOST_TEAMS = 6, MOST_VEHICLES = 2, MOST_ITEMS = 2, MOST_ZONES = 4;

void add_sensor(File& file, const Line& line, int number) {
    enum List { TYPES, TEAMS, VEHICLES, ITEMS, ZONES, LISTS };
    static constexpr const char* OPTIONS[] = {"types", "teams", "vehicles", "items", "zone", "of", "by", "owner", "switch"};
    constexpr size_t MOST[LISTS] = {MOST_TYPES, MOST_TEAMS, MOST_VEHICLES, MOST_ITEMS, MOST_ZONES};
    enum { OF = LISTS, BY, OWNER, SWITCH };

    Words words(line);
    if (words.number(0, INT16_MAX) != number) line.wrong("the sensors are not numbered in their order: this one is " + std::to_string(number));
    const bool counter = line.words.size() > 1 && line.words[1] == "counter";
    const int measures = counter ? (words.next(), 0) : words.one_of(MEASURES);
    int who = 0, strength = 0, owner = NONE, on = NONE;
    std::array<std::vector<std::vector<int>>, LISTS> lists;
    while (words.left()) {
        const int option = words.one_of(OPTIONS);
        switch (option) {
        case OF: who = words.one_of(WHO); break;
        case BY: strength = words.number(INT16_MIN, INT16_MAX); break;
        case OWNER: owner = words.number(0, UINT8_MAX); break;
        case SWITCH: on = words.number(0, INT16_MAX); break;
        case ZONES: {
            std::vector<int> zone;
            for (int i = 0; i < 4; i++) zone.push_back(words.number(0, LAST_CORNER));
            lists[ZONES].push_back(zone);
            break;
        }
        default:
            while (words.number_follows()) {
                std::string_view word = words.next();
                const bool animals = option == TEAMS && word.back() == 'a';     // of a team, not its units
                if (animals) word.remove_suffix(1);
                std::vector<int> one = {line.whole(word, 0, UINT8_MAX)};
                if (option != ITEMS) one.push_back(animals);
                lists[(size_t)option].push_back(one);
            }
        }
    }
    for (size_t i = 0; i < LISTS; i++)
        if (lists[i].size() > MOST[i]) line.wrong(std::string("has more than ") + std::to_string(MOST[i]) + " " + OPTIONS[i]);
    if (measures == 0 && counter != std::all_of(lists.begin(), lists.end(), [](const auto& list) { return list.empty(); }))
        line.wrong("a counter has nothing listed, and what counts who is alive has something");

    const auto size = [&](List list) { return (int)lists[(size_t)list].size(); };
    add_words(file, {SENSOR, number, measures, who, size(TYPES), size(TEAMS), size(ZONES), on, strength, size(VEHICLES), owner, size(ITEMS)});
    for (const List list : {TYPES, TEAMS, VEHICLES, ITEMS, ZONES})
        for (const std::vector<int>& one : lists[list]) add_words(file, one);
}

// ---------------------------------------------------------------- the rules
constexpr const char* WHAT_A_RULE_DOES[] = {"start crates", "stop crates", "send units", "take units", "switch on", "switch off", "paint", "send vehicles"};

// A list of a rule: how a line of it is written, which numbers of that go into the script (0 for a word that nothing reads), and
// how many the game has room for. In the order they have there; the conditions come after the units
enum RuleList { CRATE_ZONES, UNITS, PLACED_UNITS, OBJECTS, VEHICLES, BLACK_CRATES, ANIMATIONS, READY, STRENGTHS, SENT_VEHICLES, RULE_LISTS };
struct ListOfRule { const char* pattern; const char* words; size_t most; };
constexpr ListOfRule LISTS_OF_RULE[RULE_LISTS] = {
    {"crate zone X Z", "XZ", 2}, {"units N of T", "TN", 2}, {"units N of T at X Z", "TNXZ", 2}, {"object X Z", "XZ", 2}, {"vehicle X Z", "XZ", 2},
    {"black crate T at X Z", "XZ0T", 2}, {"animation G", "G", 4}, {"ready R", "R", 4}, {"strength of S is V", "SV", 4},
    {"vehicles N of T at X Z", "TNXZ", 2}};
constexpr size_t MOST_CONDITIONS_OF_RULE = 6;

struct Rule {
    int does = NONE;
    std::vector<int> conditions;
    std::array<std::vector<int>, RULE_LISTS> lists;    // the words of each, all in a row
    std::array<int, RULE_LISTS> counts = {};
    int owner_points = 0, other_points = 0;
};

int what_it_does(const Line& line) {
    if (line.words.size() == 2) return NONE;
    for (size_t i = 0; i < std::size(WHAT_A_RULE_DOES); i++)
        if (goes_as(line, 2, WHAT_A_RULE_DOES[i])) return (int)i;
    line.wrong("is not something that a rule does");
}

void read_line_of_rule(Rule& rule, const Line& line, const Known& known) {
    constexpr const char* POINTS = "points V others N";
    if (goes_as(line, 0, POINTS)) {
        Values values = values_of(line, 0, POINTS, known);
        rule.owner_points = line.whole(line.words[1], INT16_MIN, INT16_MAX);
        rule.other_points = line.whole(line.words[3], INT16_MIN, INT16_MAX);
        return;
    }
    for (size_t i = 0; i < RULE_LISTS; i++) {
        const ListOfRule& list = LISTS_OF_RULE[i];
        if (!goes_as(line, 0, list.pattern)) continue;
        if ((size_t)++rule.counts[i] > list.most) line.wrong("the game has room for " + std::to_string(list.most) + " of these in a rule");
        Values values = values_of(line, 0, list.pattern, known);
        if (values.count('G') && (values['G'] < 0 || values['G'] >= known.animations)) line.wrong("there is no such animation");
        if (values.count('R') && (values['R'] < 0 || values['R'] >= known.rules)) line.wrong("there is no such rule");
        for (const char* word = list.words; *word; word++) rule.lists[i].push_back(*word == '0' ? 0 : values[*word]);
        return;
    }
    line.wrong("is not a line of a rule");
}

void add_rule(File& file, const Rule& rule) {
    file.u32(RULE);
    file.u32((uint32_t)rule.does);
    file.u8(rule.counts[CRATE_ZONES]);
    file.nothing(1);
    file.u8(rule.counts[PLACED_UNITS]);
    file.u8(rule.counts[UNITS]);
    file.u8((int)rule.conditions.size());
    for (const RuleList list : {OBJECTS, VEHICLES, BLACK_CRATES, ANIMATIONS, READY, STRENGTHS}) file.u8(rule.counts[list]);
    file.nothing(1);
    file.u16(rule.owner_points);
    file.u16(rule.other_points);
    file.u32((uint32_t)rule.counts[SENT_VEHICLES]);
    for (size_t list = 0; list < RULE_LISTS; list++) {
        if (list == OBJECTS) add_words(file, rule.conditions);
        add_words(file, rule.lists[list]);
    }
}

bool begins_rule(const Line& line) { return line.words[0] == "rule"; }

File rules_of(const Lines& lines, const Known& known, Conditions& conditions) {
    File file;
    for (size_t i = 0, number = 0; i < lines.size(); number++) {
        if (!begins_rule(lines[i]) || lines[i].words.size() < 2) lines[i].wrong("the lines of a rule come after \"rule\" and its number");
        if (lines[i].whole(1, 0, INT16_MAX) != (int)number) lines[i].wrong("the rules are not numbered in their order: this one is " + std::to_string(number));
        Rule rule;
        rule.does = what_it_does(lines[i]);
        for (i++; i < lines.size() && !begins_rule(lines[i]); i++) {
            if (!conditions.take(lines[i], rule.conditions)) read_line_of_rule(rule, lines[i], known);
            if (rule.conditions.size() > MOST_CONDITIONS_OF_RULE) lines[i].wrong("the game has room for 6 of \"when\" and \"do\" in a rule");
        }
        add_rule(file, rule);
    }
    return file;
}

// ---------------------------------------------------------------- the endings
struct Ending {
    int sort = 0;
    std::vector<int> conditions, teams, opens, missions;
    int text_when_lost = UINT8_MAX, text_when_won = UINT8_MAX, text_of_prize = UINT8_MAX;   // the highest: the usual one
};

// -> which ending the line begins, 0 none
int sort_of_ending(const Line& line) {
    static const std::pair<const char*, int> NAMES[] = {
        {"won", WON}, {"lost", LOST}, {"bonus", BONUS}, {"most points", MOST_POINTS}, {"fewest points", FEWEST_POINTS}};
    for (const auto& [name, sort] : NAMES)
        if (goes_as(line, 0, name)) return sort;
    return 0;
}

void read_line_of_ending(Ending& ending, const Line& line) {
    constexpr size_t MOST_TEAMS_OF_ENDING = 8, MOST_OPENS = 4, MOST_MISSIONS = 7;
    if (line.words[0] == "teams") ending.teams = numbers_after(line, 1, MOST_TEAMS_OF_ENDING);
    else if (line.words[0] == "opens") ending.opens = numbers_after(line, 1, MOST_OPENS);
    else if (line.words[0] == "missions") ending.missions = numbers_after(line, 1, MOST_MISSIONS);
    else if (goes_as(line, 0, "text when lost T")) ending.text_when_lost = line.u8(3);
    else if (goes_as(line, 0, "text when won T")) ending.text_when_won = line.u8(3);
    else if (goes_as(line, 0, "text of the prize T")) ending.text_of_prize = line.u8(4);
    else line.wrong("is not a line of an ending");
    constexpr size_t TEAMS_BEFORE_OPENS = 4;           // more go on into the room of what it opens
    if (!ending.opens.empty() && ending.teams.size() > TEAMS_BEFORE_OPENS) line.wrong("an ending that opens something has room for 4 teams");
}

void add_ending(File& file, const Ending& ending) {
    file.u32((uint32_t)ending.sort);
    file.u8((int)ending.conditions.size());
    file.u8(ending.teams.empty() ? NONE : (int)ending.teams.size());
    file.u8((int)ending.opens.size());
    file.u8(ending.text_when_lost);
    file.u8(ending.text_of_prize);
    file.nothing(1);
    file.u8(ending.text_when_won);
    file.nothing(1);
    file.u32((uint32_t)ending.missions.size());
    for (const std::vector<int>* words : {&ending.conditions, &ending.teams, &ending.opens, &ending.missions}) add_words(file, *words);
}

struct Endings {
    File file;
    int won = 0, lost = 0;                             // how many are of a sort that says who wins, and how many who loses
};

Endings endings_of(const Lines& lines, Conditions& conditions) {
    constexpr size_t MOST_CONDITIONS = 10;
    Endings endings;
    for (size_t i = 0; i < lines.size();) {
        Ending ending;
        ending.sort = sort_of_ending(lines[i]);
        if (!ending.sort) lines[i].wrong("an ending begins with won, lost, bonus, most points or fewest points");
        for (i++; i < lines.size() && !sort_of_ending(lines[i]); i++) {
            if (!conditions.take(lines[i], ending.conditions)) read_line_of_ending(ending, lines[i]);
            if (ending.conditions.size() > MOST_CONDITIONS) lines[i].wrong("the game has room for 10 of \"when\" in an ending");
        }
        add_ending(endings.file, ending);
        (ending.sort == LOST ? endings.lost : endings.won)++;
    }
    return endings;
}

// ---------------------------------------------------------------- the teams
void add_team(File& file, const Line& line) {
    static constexpr const char* OPTIONS[] = {"looks", "builds", "pile", "enemies", "allies"};
    enum { LOOKS, BUILDS, PILE, ENEMIES, ALLIES };
    constexpr int AS_IT_IS = -360;                     // the camera's angle
    constexpr size_t MOST = 24;                        // twelve teams and their animals
    Words words(line);
    const int team = words.number(0, UINT8_MAX);
    std::array<int, ENEMIES> numbers = {AS_IT_IS, 0, 0};
    std::array<std::vector<int>, 2> others;
    while (words.left()) {
        const int option = words.one_of(OPTIONS);
        if (option < ENEMIES) numbers[(size_t)option] = words.number(0, UINT16_MAX);
        else while (words.number_follows()) others[(size_t)(option - ENEMIES)].push_back(words.number(0, UINT8_MAX));
    }
    if (others[0].size() > MOST || others[1].size() > MOST) line.wrong("names more teams than there can be");
    add_words(file, {TEAM, (int)others[0].size(), (int)others[1].size(), team, numbers[LOOKS], numbers[BUILDS], numbers[PILE]});
    for (const std::vector<int>& teams : others) add_words(file, teams);
}

// ---------------------------------------------------------------- the rest: lines of numbers alone
void add_plain(File& file, const Lines& lines, int sort, const std::vector<int>& before, size_t count, size_t unread) {
    for (const Line& line : lines) {
        line.expect(count);
        file.u32((uint32_t)sort);
        add_words(file, before);
        for (size_t i = 0; i < count; i++) file.u32((uint32_t)line.whole(i, NONE, INT32_MAX));
        file.nothing(unread * 4);
    }
}

void add_burnt(File& file, const Lines& lines) {
    if (lines.empty()) return;
    add_words(file, {BURNT, (int)lines.size()});
    for (const Line& line : lines) {
        line.expect(4);
        for (size_t i = 0; i < 4; i++) file.u32((uint32_t)line.whole(i, 0, UINT8_MAX));
    }
}

// ---------------------------------------------------------------- the whole
struct Heading {
    int time = -1000;                                  // milliseconds, below 0 without an end
    int shown = NONE, shown_of = NONE;                 // the sensor whose count is on the screen
    bool powerups = true;                              // whether they come by themselves
};

Heading read_heading(const Lines& lines, const Known& known) {
    Heading heading;
    for (const Line& line : lines) {
        if (goes_as(line, 0, "TBRULES V") && line.number == 1) line.whole(1, 1, 1);
        else if (goes_as(line, 0, "time V")) heading.time = line.whole(1, 1, INT32_MAX);
        else if (goes_as(line, 0, "shown S of N")) {
            heading.shown = values_of(line, 0, "shown S of N", known)['S'];
            heading.shown_of = line.whole(3, 0, INT16_MAX);
        }
        else if (goes_as(line, 0, "powerups off")) heading.powerups = false;
        else line.wrong("\"" + std::string(line.words[0]) + "\" is not known here");
    }
    return heading;
}

} // namespace

std::vector<uint8_t> script_of(const std::string& written) {
    const text_file::Sections text = text_file::read(written, "TBRULES",
        {"start", "sensors", "rules", "endings", "teams", "units back", "animations", "scenery", "steam", "vehicles", "burnt"});
    const auto lines = [&](const char* section) -> const Lines& { return text.section(section); };
    const auto count = [&](const char* section) { return (int)lines(section).size(); };
    constexpr size_t MOST_START_ACTIONS = 4;           // the game has room for

    const Known known = {count("sensors"), (int)std::count_if(lines("rules").begin(), lines("rules").end(), begins_rule), count("animations")};
    const Heading heading = read_heading(text.heading, known);
    Conditions conditions(known);
    std::vector<int> start;
    for (const Line& line : lines("start")) start.push_back(conditions.add(line, 0, ACTIONS));
    if (start.size() > MOST_START_ACTIONS) lines("start").back().wrong("the game has room for 4 of these");
    const File rules = rules_of(lines("rules"), known, conditions);
    const Endings endings = endings_of(lines("endings"), conditions);

    const int burnt = count("burnt") ? 1 : 0;          // all in one record
    const int counts[] = {known.rules, count("units back"), known.sensors, conditions.count(), endings.won, endings.lost, burnt, count("teams"),
                          count("vehicles"), known.animations, count("scenery"), count("steam")};
    int records = 0;
    for (const int one : counts) records += one;
    if (records > INT16_MAX) throw Error(text.last_line, "the rules have too many lines");

    File file;
    file.nothing(16);
    for (const int one : counts) file.u16(one);
    file.u16(records);
    file.u16((int)start.size());
    file.u32((uint32_t)heading.time);
    file.u16(heading.shown);
    file.u16(heading.shown_of);
    file.u32(heading.powerups);
    add_words(file, start);
    file.add(conditions.file().bytes);
    add_plain(file, lines("units back"), UNITS_BACK, {}, 2, 1);
    for (const Line& line : lines("teams")) add_team(file, line);
    add_plain(file, lines("animations"), ANIMATION, {}, 8, 0);
    for (size_t i = 0; i < lines("sensors").size(); i++) add_sensor(file, lines("sensors")[i], (int)i);
    file.add(rules.bytes);
    file.add(endings.file.bytes);
    add_plain(file, lines("scenery"), SCENERY, {}, 4, 0);
    constexpr int STEAM_PAIRS = 2 << 16, STEAM_WORDS = 2;   // how long the record is: two places, and two numbers
    add_plain(file, lines("steam"), STEAM, {STEAM_PAIRS, STEAM_WORDS}, 6, 0);
    add_plain(file, lines("vehicles"), TURNED, {}, 3, 0);
    add_burnt(file, lines("burnt"));
    return std::move(file.bytes);
}

} // namespace rules_text
