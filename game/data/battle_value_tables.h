// battle_value_tables.h - what the files of values/ (battle_values.h) have in them, and where the disc has the same.
#pragma once
#include "game/recompiled/rec.h"
#include <vector>

namespace battle_values {

struct Column {
    const char* name;
    u32 offset, bytes;                            // in the record, 2 or 4 bytes
    const char* about;                            // for who reads the file, nullptr: nobody knows what it does
};

// A part of one of the disc's parted files: the one of that name or, with nullptr, the one of that number
struct Part {
    const char* name;
    u32 number;
};

// Records of one kind, which the disc has together
struct Table {
    const char* name;                             // of the file in values/, without its ending
    const char* about;
    u32 file;                                     // the disc's file
    Part part;
    enum Shape {
        ROWS,                                     // how many there are, then the records one after the other
        A_PART_EACH,                              // `part` is the first record, and every part after it is another
    } shape;
    u32 record_bytes;
    std::vector<Column> columns;
    std::vector<Column> after;                    // of a record too, but the disc has them behind all the records, a row for each column
};

const std::vector<Table>& tables();

} // namespace battle_values
