// numbers.cpp - see numbers.h.
#include "numbers.h"
#include "disc_files.h"
#include "converter/game_data.h"
#include "game/console/psx.h"
#include <sstream>

namespace numbers {

SubjectFile::SubjectFile(const std::string& subject) : subject_(subject) {
    const std::vector<u8> bytes = converted_file(game_data::numbers_name(subject));
    std::istringstream text(std::string(bytes.begin(), bytes.end()));
    for (std::string line; std::getline(text, line);) {
        std::istringstream words(line);
        std::string table;
        words >> table;
        std::vector<s64>& row = tables_[table];
        for (s64 value; words >> value;) row.push_back(value);
    }
}

const std::vector<s64>& SubjectFile::table_of(const char* table, size_t count) const {
    const auto found = tables_.find(table);
    if (found == tables_.end() || found->second.size() != count) not_as_expected(table);
    return found->second;
}

void SubjectFile::not_as_expected(const char* table) const {
    fatal("The game's numbers %s, %s, are not as this version needs them.", subject_.c_str(), table);
}

} // namespace numbers
