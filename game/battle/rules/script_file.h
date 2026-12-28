// script_file.h - a battle's mission script as its file has it, for what must be known of its rules before the game loads
// it: which toys they drop, which units they send. docs/TBMAP_FORMAT.md, "rules/<type>.bin"; mode_rules.cpp runs it.
#pragma once
#include "game/recompiled/rec.h"
#include <functional>

std::vector<u8> pack_script(u32 mission);   // cdrom.cpp: a mission's script, the picked level's own or the disc's

class ScriptFile {
public:
    explicit ScriptFile(std::vector<u8> bytes) : bytes_(std::move(bytes)) {}
    u32 word(size_t at) const;               // 0 past the end of the file, as byte
    u32 byte(size_t at) const;
    bool has(size_t at, size_t size) const { return at <= bytes_.size() && size <= bytes_.size() - at; }
    // Calls `rule` with where each rule's record starts. False when the file does not read as a script
    bool each_rule(const std::function<void(size_t record)>& rule) const;

    // A rule's lists come one after the other behind its head. Where these start, and how many items they have:
    struct List { size_t at; u32 count; };
    List units_anywhere(size_t record) const;   // 8 bytes each: the type, how many
    List units_at_place(size_t record) const;   // 16 bytes each: the type, how many, x, z
    List crates(size_t record) const;           // 16 bytes each: x, z, 0, the toy's pick
    List vehicles_brought(size_t record) const; // 16 bytes each: the number, how many, x, z

private:
    u32 short_count(size_t at) const;        // a list's length, in a byte or in a word: the highest number means none
    u32 long_count(size_t at) const;
    u64 record_size(size_t record) const;    // in bytes; 0 for a kind of record that is not known
    std::vector<u8> bytes_;
};
