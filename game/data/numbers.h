// numbers.h - numbers of the battles that are no record's: how much, how far, how often. A text of ours for each subject of them
// (values/numbers_*.txt), read here into a structure. Nothing changes them while the game runs.
#pragma once
#include "game/recompiled/rec.h"
#include <map>
#include <string>
#include <type_traits>
#include <vector>

namespace numbers {

void open();                                          // reads all the texts; one that is missing or wrong ends the program

// A subject's file while it is read. A table that is not there, or not as long as its place in the structure, ends the game:
// the text and the structure don't agree.
class SubjectFile {
public:
    explicit SubjectFile(const std::string& subject);

    template <typename Number, size_t COUNT> void read(const char* table, Number (&into)[COUNT]) const {
        const std::vector<s64>& row = table_of(table, COUNT);
        for (size_t i = 0; i < COUNT; i++) into[i] = as<Number>(table, row[i]);
    }
    template <typename Number> void read(const char* table, Number& into) const { into = as<Number>(table, table_of(table, 1)[0]); }

private:
    const std::vector<s64>& table_of(const char* table, size_t count) const;
    [[noreturn]] void not_as_expected(const char* table) const;

    template <typename Number> Number as(const char* table, s64 value) const {
        static_assert(std::is_integral<Number>::value, "the texts have whole numbers only");
        if ((s64)(Number)value != value) not_as_expected(table);
        return (Number)value;
    }

    std::string subject_;
    std::map<std::string, std::vector<s64>> tables_;
};

} // namespace numbers
