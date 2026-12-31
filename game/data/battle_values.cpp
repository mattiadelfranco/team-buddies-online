// battle_values.cpp - see battle_values.h.
#include "battle_values.h"
#include "battle_value_tables.h"
#include "values_folder.h"
#include <algorithm>
#include <cstring>
#include <map>
#include <sstream>

namespace battle_values {
namespace {

using Record = std::map<std::string, s64>;        // its numbers by their names
struct Values {
    const Table* table;
    std::vector<Record> records;
};
std::vector<Values> s_values;
u64 s_hash;

// The numbers count and not how the text is written: two files that say the same are the same
void add_to_hash(const Values& values) {
    const auto add = [](const std::string& word) {
        for (const char letter : word + '\n') s_hash = (s_hash ^ (u8)letter) * 1099511628211ull;   // as FNV-1a
    };
    add(values.table->name);
    for (const Record& record : values.records)
        for (const auto& [name, number] : record) add(name + " " + std::to_string(number));
}

const Column* column_named(const Table& table, const std::string& name) {
    for (const auto* columns : {&table.columns, &table.after})
        for (const Column& one : *columns)
            if (name == one.name) return &one;
    return nullptr;
}

// ---------------------------------------------------------------- a file of values/
class Reader {
public:
    Reader(const Table& table, const std::string& text) : table_(table) {
        std::istringstream lines(text);
        for (std::string line; std::getline(lines, line);) {
            line_++;
            read_line(line.substr(0, line.find('#')));
        }
        check_last();
    }

    std::vector<Record> records;

private:
    void read_line(const std::string& line) {
        std::istringstream words(line);
        std::string name, number, more;
        if (!(words >> name)) return;
        if (name == "[" + std::to_string(records.size()) + "]" && !(words >> more)) {
            check_last();
            records.emplace_back();
            return;
        }
        if (name[0] == '[') refuse("the records have to come in order, this one is " + std::to_string(records.size()));
        const Column* column = column_named(table_, name);
        if (!column) refuse("there is no number called " + name);
        if (records.empty()) refuse("a number before the first record");
        if (!(words >> number) || words >> more) refuse(name + " takes one number");
        if (!records.back().emplace(name, value_of(*column, number)).second) refuse(name + " is there twice");
    }

    // In the disc's bytes a number is with or without a sign, whichever way who reads it takes it: both are welcome,
    // and are the same number from here on
    s64 value_of(const Column& column, const std::string& number) const {
        size_t read = 0;
        s64 value = 0;
        try { value = std::stoll(number, &read); } catch (const std::exception&) { read = 0; }
        const s64 values = 1ll << 8 * column.bytes;
        if (read != number.size() || value < -values / 2 || value >= values) refuse(number + " is not a number for " + column.name);
        return value & (values - 1);
    }

    void check_last() const {
        if (records.empty()) return;
        for (const auto* columns : {&table_.columns, &table_.after})
            for (const Column& one : *columns)
                if (!records.back().count(one.name)) refuse("the record before has no " + std::string(one.name));
    }

    [[noreturn]] void refuse(const std::string& why) const { fatal("values/%s.txt, line %d: %s.", table_.name, line_, why.c_str()); }

    const Table& table_;
    int line_ = 0;
};

const Values& values_of(const std::string& table) {
    return *std::find_if(s_values.begin(), s_values.end(), [&](const Values& values) { return values.table->name == table; });
}

void put(std::vector<u8>& bytes, size_t at, const Column& column, const Record& record) {
    const u32 value = (u32)record.at(column.name);
    memcpy(&bytes[at], &value, column.bytes);
}

} // namespace

void open() {
    s_values.clear();
    s_hash = 0;
    for (const Table& table : tables()) {
        s_values.push_back({&table, Reader(table, values_folder::text_of(std::string(table.name) + ".txt")).records});
        add_to_hash(s_values.back());
    }
}

u64 hash() { return s_hash; }
size_t count(const std::string& table) { return values_of(table).records.size(); }

std::vector<u8> record(const std::string& table, size_t number) {
    const Values& values = values_of(table);
    std::vector<u8> bytes(values.table->record_bytes);
    for (const Column& one : values.table->columns) put(bytes, one.offset, one, values.records[number]);
    return bytes;
}

std::vector<u8> records(const std::string& table) {
    const Values& values = values_of(table);
    std::vector<u8> bytes;
    for (size_t number = 0; number < values.records.size(); number++) {
        const std::vector<u8> one = record(table, number);
        bytes.insert(bytes.end(), one.begin(), one.end());
    }
    for (const Column& one : values.table->after)
        for (const Record& record : values.records) {
            bytes.resize(bytes.size() + one.bytes);
            put(bytes, bytes.size() - one.bytes, one, record);
        }
    return bytes;
}

} // namespace battle_values
