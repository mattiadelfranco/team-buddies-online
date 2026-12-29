// battle_value_tables.h - what the files of values/ that battle_values.h reads have in them, and where the game reads each number.
#pragma once
#include "game/recompiled/rec.h"
#include <vector>

namespace battle_values {

struct Column {
    const char* name;
    u32 offset, bytes;                            // in the record, 2 or 4 bytes
};

// Records of one kind
struct Table {
    const char* name;                             // of the file in values/, without its ending
    u32 record_bytes;
    std::vector<Column> columns;
    std::vector<Column> after;                    // of a record too, but behind all the records, a row for each column
};

const std::vector<Table>& tables();

} // namespace battle_values
