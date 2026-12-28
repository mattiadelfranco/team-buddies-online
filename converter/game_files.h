// game_files.h - the folder of the game's data files as it is made (game_data.h says what it is). Everything goes into a folder
// beside it, which takes its name only when it is complete: a run that was stopped never leaves half of the data in place.
#pragma once
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

namespace converter {

// A file can't be written: the disk is full, or the folder is not the player's to write in
struct WriteError : std::runtime_error {
    using std::runtime_error::runtime_error;
};

class GameFiles;

// A file too large to be in memory at once: write() its parts in order, then finish(). It joins the list only then.
class FileBeingWritten {
public:
    void write(const uint8_t* bytes, size_t count);
    void finish();

private:
    friend class GameFiles;
    FileBeingWritten(GameFiles& files, const std::string& name);

    GameFiles& files_;
    std::string name_;
    std::ofstream out_;
    uint64_t bytes_ = 0;
    uint64_t hash_;
};

class GameFiles {
public:
    explicit GameFiles(const std::filesystem::path& folder);

    void add(const std::string& name, const std::vector<uint8_t>& bytes);   // name: with '/' between folders
    FileBeingWritten begin(const std::string& name);
    void put_in_place();                          // all is there: the list is written and the folder gets its name

private:
    friend class FileBeingWritten;
    struct Listed { uint64_t hash, bytes; };

    std::filesystem::path folder_, unfinished_;
    std::map<std::string, Listed> list_;          // by name, so that the list is the same whatever is written first
};

} // namespace converter
