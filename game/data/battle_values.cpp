// battle_values.cpp - see battle_values.h.
#include "battle_values.h"
#include "battle_value_tables.h"
#include "disc_files.h"
#include "game/battle/memory/game_records.h"
#include "game/console/psx.h"
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>

namespace battle_values {
namespace {

using Record = std::map<std::string, s64>;        // its numbers by their names
struct Values {
    const Table* table;
    std::vector<Record> records;
};
std::vector<Values> s_values;                     // of the tables that have a file
u64 s_hash;

std::string path_of(const std::string& folder, const Table& table) { return folder + "/" + table.name + ".txt"; }

// From values/ or, in a release, from maker/, as the HD look's files (hd_look.cpp): older launchers install no package with other folders
bool read_text(const Table& table, std::string& text) {
    for (const std::string& path : {path_of(g_base_dir + "values", table), g_base_dir + "maker/values_" + table.name + ".txt"}) {
        std::ifstream in(std::filesystem::u8path(path), std::ios::binary);
        if (!in) continue;
        std::ostringstream all;
        all << in.rdbuf();
        text = all.str();
        return true;
    }
    return false;
}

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

// ---------------------------------------------------------------- a file of the disc
struct Span { size_t at, bytes; };

u32 word_at(const std::vector<u8>& file, size_t at) {
    if (at + 4 > file.size()) fatal("A file of the game with the numbers of its battles ends too soon.");
    u32 word;
    memcpy(&word, file.data() + at, 4);
    return word;
}

u32 parts_of(const std::vector<u8>& file) { return word_at(file, parted_file::count.offset); }

Span part_numbered(const std::vector<u8>& file, u32 number) {
    const size_t row = parted_file::ROWS + (size_t)number * parted_file::ROW_BYTES;
    return {word_at(file, row + parted_file::begins.offset), word_at(file, row + parted_file::bytes.offset)};
}

u32 number_of(const std::vector<u8>& file, const Part& part) {
    if (!part.name) return part.number;
    for (u32 number = 0; number < parts_of(file); number++) {
        const size_t row = parted_file::ROWS + (size_t)number * parted_file::ROW_BYTES;
        if (row + parted_file::NAME_BYTES <= file.size() && !strncmp((const char*)&file[row], part.name, parted_file::NAME_BYTES)) return number;
    }
    fatal("A file of the game has no part %s.", part.name);
}

// Where the numbers of a table are in the disc's file of them
class Places {
public:
    Places(const Table& table, const std::vector<u8>& file) : table_(table), file_(file), part_(number_of(file, table.part)) {
        first_ = part_numbered(file, part_).at;
        count_ = table.shape == Table::ROWS ? word_at(file, first_) : parts_of(file) - part_;
    }

    u32 count() const { return count_; }

    // look(column, where it is), for every number of a record
    template <class Look> void each(u32 record, Look look) const {
        const size_t begins = table_.shape == Table::ROWS ? rows() + (size_t)record * table_.record_bytes : part_numbered(file_, part_ + record).at;
        for (const Column& one : table_.columns) look(one, inside(begins + one.offset, one));
        const size_t behind = rows() + (size_t)count_ * table_.record_bytes;
        for (const Column& one : table_.after) look(one, inside(behind + (size_t)count_ * one.offset + (size_t)record * one.bytes, one));
    }

private:
    size_t rows() const { return first_ + 4; }    // after how many there are

    size_t inside(size_t at, const Column& column) const {
        if (at + column.bytes > file_.size()) fatal("The game's file of its %s ends too soon.", table_.name);
        return at;
    }

    const Table& table_;
    const std::vector<u8>& file_;
    u32 part_, count_;
    size_t first_;
};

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

// ---------------------------------------------------------------- writing one
void write_remarks(std::ostream& out, const Table& table) {
    out << "# " << table.about << "\n#\n";
    for (const auto* columns : {&table.columns, &table.after})
        for (const Column& one : *columns)
            if (one.about) out << "# " << one.name << ": " << one.about << "\n";
}

s32 number_at(const std::vector<u8>& file, size_t at, u32 bytes) {
    u32 number = 0;
    memcpy(&number, file.data() + at, bytes);
    return bytes == 2 ? (s16)number : (s32)number;
}

} // namespace

void open() {
    s_values.clear();
    s_hash = 0;
    for (const Table& table : tables()) {
        std::string text;
        if (!read_text(table, text)) continue;
        s_values.push_back({&table, Reader(table, text).records});
        add_to_hash(s_values.back());
        plog("values: %zu %s of ours\n", s_values.back().records.size(), table.name);
    }
}

u64 hash() { return s_hash; }

void put_in(u32 file_number, std::vector<u8>& file) {
    for (const Values& values : s_values) {
        if (values.table->file != file_number) continue;
        const Places places(*values.table, file);
        if (places.count() != values.records.size())
            fatal("values/%s.txt has %zu records, and the game has %u.", values.table->name, values.records.size(), places.count());
        for (u32 number = 0; number < places.count(); number++)
            places.each(number, [&](const Column& column, size_t at) {
                const u32 value = (u32)values.records[number].at(column.name);
                memcpy(&file[at], &value, column.bytes);
            });
    }
}

bool write(const std::string& folder) {
    for (const Table& table : tables()) {
        std::vector<u8> file;
        if (!disc_file(table.file, file)) return false;
        std::ofstream out(std::filesystem::u8path(path_of(folder, table)), std::ios::binary);
        write_remarks(out, table);
        const Places places(table, file);
        for (u32 number = 0; number < places.count(); number++) {
            out << "\n[" << number << "]\n";
            places.each(number, [&](const Column& column, size_t at) { out << column.name << " " << number_at(file, at, column.bytes) << "\n"; });
        }
        if (!out.flush()) return false;
    }
    return true;
}

} // namespace battle_values
