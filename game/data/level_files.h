// level_files.h - a custom level as the game gets it: the files of the archive that its package has its own of, made from the
// disc's (docs/TBMAP_FORMAT.md says what a package can change)
#pragma once
#include "game/recompiled/rec.h"
#include "shared/tbmap.h"
#include <string>
#include <vector>

struct CustomLevel {
    struct File { u32 number; std::vector<u8> bytes; };   // its number in the archive (archive.h)
    struct Rules { u32 mode; std::vector<u8> script; };   // for the battles of the type with this mode

    tbmap::Map map;                    // what the package says
    std::vector<File> files;           // its map, in the place of its base map's; the numbers of its units
    std::vector<u8> tables;            // the game's tables with its crate recipes; empty: it has none
    std::vector<u8> settings;          // the settings of all the maps with its crate zones and timed power-ups; empty: it has none
    std::vector<Rules> rules;
};

CustomLevel level_from_package(tbmap::Map&& map);
