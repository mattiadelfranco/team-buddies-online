// toy_sets.h - the player's own sets: what each pile of crates builds in a battle, of the game's toys and the player's own
// weapons. A set is a .tbset file in weapons/, beside the weapons it names (docs/TBWEAPONS_FORMAT.md).
#pragma once
#include <array>
#include <string>
#include <vector>

struct ToySet {
    std::wstring file;      // in weapons/; empty: not saved yet
    std::string name;
    // the six piles, each from red crates and with a mega one among them: a toy of the game's by its number ("38"), or
    // one of a weapon file's, "FILE#TOY"
    std::array<std::string, 12> toys;
};
const wchar_t* const kSetEnding = L".tbset";
const size_t kSetName = 28;   // letters
std::vector<ToySet> sets_read(const std::wstring& dir);   // those that can be read, by name
bool set_write(const std::wstring& dir, ToySet& set);     // a new one gets a file name, from its name
