// numbers.cpp - see numbers.h.
#include "numbers.h"
#include "values_folder.h"
#include <charconv>

namespace numbers {

namespace {

s64 number(const text_file::Line& line, std::string_view word) {
    s64 value = 0;
    const char* const end = word.data() + word.size();
    const auto read = std::from_chars(word.data(), end, value);
    if (read.ec != std::errc() || read.ptr != end) line.wrong("\"" + std::string(word) + "\" is not a whole number");
    return value;
}

using Tables = std::map<std::string, std::vector<s64>>;
std::map<std::string, Tables> s_subjects;

// A line for each table: its name and its numbers
Tables tables_of(const std::string& text) {
    Tables tables;
    const text_file::Lines lines = text_file::read(text, "TBNUMBERS", {}).heading;
    for (size_t at = 1; at < lines.size(); at++) {
        const text_file::Line& line = lines[at];
        std::vector<s64>& row = tables[std::string(line.words[0])];
        if (!row.empty()) line.wrong("this table is there twice");
        for (size_t word = 1; word < line.words.size(); word++) row.push_back(number(line, line.words[word]));
    }
    return tables;
}

} // namespace

void open() {
    for (const char* subject : {"buddies", "crates", "effects", "map", "match", "minds", "models", "sounds", "teams", "vehicles", "weapons"})
        s_subjects[subject] = values_folder::made_of(std::string("numbers_") + subject + ".txt", tables_of);
}

SubjectFile::SubjectFile(const std::string& subject) : subject_(subject), tables_(s_subjects.at(subject)) {}

const std::vector<s64>& SubjectFile::table_of(const char* table, size_t count) const {
    const auto found = tables_.find(table);
    if (found == tables_.end() || found->second.size() != count) not_as_expected(table);
    return found->second;
}

void SubjectFile::not_as_expected(const char* table) const {
    fatal("The game's numbers %s, %s, are not as this version needs them.", subject_.c_str(), table);
}

} // namespace numbers
