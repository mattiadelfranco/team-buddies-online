// values_folder.h - the folder values/, our texts with the numbers of the battles (values/README.md): beside the program in a build from
// the sources, or in maker/, where a release has them: the launchers take no package with a folder that they do not know.
#pragma once
#include "game/console/psx.h"
#include "text_file.h"
#include <string>

namespace values_folder {

std::string text_of(const std::string& name);         // a file's; one that is missing ends the program

// Of the files that were made something of, since the last forget_hash: online, every player has to have the same
void forget_hash();
void add_to_hash(const std::string& text);
u64 hash();

// What `make` makes of a file's text; one that is wrong ends the program, saying where
template <class Make> auto made_of(const std::string& name, Make make) {
    const std::string text = text_of(name);
    add_to_hash(text);
    try {
        return make(text);
    } catch (const text_file::Error& error) {
        fatal("values/%s, %s.", name.c_str(), error.what());
    }
}

} // namespace values_folder
