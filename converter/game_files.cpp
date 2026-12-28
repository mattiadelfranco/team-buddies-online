// game_files.cpp - see game_files.h.
#include "game_files.h"
#include "game_data.h"
#include <cinttypes>
#include <cstdio>

namespace converter {
namespace fs = std::filesystem;
namespace {

// FNV-1a, 64 bits
constexpr uint64_t HASH_OF_NOTHING = 14695981039346656037ull;
uint64_t hash_on(uint64_t hash, const uint8_t* bytes, size_t count) {
    for (size_t i = 0; i < count; i++) hash = (hash ^ bytes[i]) * 1099511628211ull;
    return hash;
}

} // namespace

FileBeingWritten::FileBeingWritten(GameFiles& files, const std::string& name) : files_(files), name_(name), hash_(HASH_OF_NOTHING) {
    const fs::path path = files.unfinished_ / fs::path(name);
    fs::create_directories(path.parent_path());
    out_.open(path, std::ios::binary);
    if (!out_) throw WriteError("can't write " + name);
}

void FileBeingWritten::write(const uint8_t* bytes, size_t count) {
    out_.write(reinterpret_cast<const char*>(bytes), (std::streamsize)count);
    if (!out_) throw WriteError("can't write " + name_);
    hash_ = hash_on(hash_, bytes, count);
    bytes_ += count;
}

void FileBeingWritten::finish() {
    out_.close();
    if (!out_) throw WriteError("can't write " + name_);
    if (!files_.list_.insert({name_, {hash_, bytes_}}).second) throw std::logic_error("two data files are called " + name_);
}

GameFiles::GameFiles(const fs::path& folder) : folder_(folder), unfinished_(folder) {
    unfinished_ += ".new";
    fs::remove_all(unfinished_);                  // left by a run that was stopped
    fs::create_directories(unfinished_);
}

FileBeingWritten GameFiles::begin(const std::string& name) { return FileBeingWritten(*this, name); }

void GameFiles::add(const std::string& name, const std::vector<uint8_t>& bytes) {
    FileBeingWritten file = begin(name);
    file.write(bytes.data(), bytes.size());
    file.finish();
}

void GameFiles::put_in_place() {
    std::string text = game_data::first_line_of_list();
    for (const auto& [name, file] : list_) {
        char numbers[64];
        std::snprintf(numbers, sizeof numbers, "%016" PRIx64 " %" PRIu64 " ", file.hash, file.bytes);
        text += numbers + name + "\n";
    }
    std::ofstream list(unfinished_ / game_data::LIST, std::ios::binary);
    list << text;
    list.close();
    if (!list) throw WriteError("can't write the list of the data files");
    fs::remove_all(folder_);                      // the data of another version
    fs::rename(unfinished_, folder_);
}

} // namespace converter
