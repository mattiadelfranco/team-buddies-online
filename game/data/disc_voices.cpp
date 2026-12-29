// disc_voices.cpp - see disc_voices.h.
#include "disc_voices.h"
#include "converter/game_data.h"
#include "game/console/psx.h"
#include "shared/files.h"
#include <cinttypes>
#include <map>

namespace disc_voices {
namespace {

struct File { u64 hash, bytes; };
std::map<std::string, File> s_listed;                // by name

std::string place_of(const std::string& name) { return g_base_dir + game_data::FOLDER + "/" + name; }

// FNV-1a, 64 bits, as converter/game_files.cpp has it in the list
u64 hash_of(const std::vector<u8>& bytes) {
    u64 hash = 14695981039346656037ull;
    for (const u8 byte : bytes) hash = (hash ^ byte) * 1099511628211ull;
    return hash;
}

std::vector<u8> read_whole(const std::string& path) {
    std::vector<u8> bytes;
    FILE* const file = fopen(path.c_str(), "rb");
    if (!file) return bytes;
    u8 part[65536];
    while (const size_t count = fread(part, 1, sizeof part, file)) bytes.insert(bytes.end(), part, part + count);
    fclose(file);
    return bytes;
}

} // namespace

void open() {
    s_listed.clear();
    const std::vector<u8> bytes = read_whole(place_of(game_data::LIST));
    const std::string list(bytes.begin(), bytes.end()), first = game_data::first_line_of_list();
    if (list.compare(0, first.size(), first) != 0) {   // of another version, or none
        plog("voices: there are none of the disc's\n");
        return;
    }
    for (size_t at = first.size(), end; (end = list.find('\n', at)) != std::string::npos; at = end + 1) {
        const std::string line = list.substr(at, end - at);
        File file;
        int name = 0;
        if (sscanf(line.c_str(), "%" SCNx64 " %" SCNu64 " %n", &file.hash, &file.bytes, &name) == 2 && name) s_listed[line.substr((size_t)name)] = file;
    }
    plog("voices: %zu files made of the disc\n", s_listed.size());
}

std::vector<u8> file(const std::string& name) {
    const auto listed = s_listed.find(name);
    if (listed == s_listed.end()) return {};
    std::vector<u8> bytes = read_whole(place_of(name));
    if (bytes.size() == listed->second.bytes && hash_of(bytes) == listed->second.hash) return bytes;
    plog("voices: %s is missing or damaged\n", place_of(name).c_str());
    return {};
}

std::string path_of(const std::string& name) { return s_listed.count(name) ? place_of(name) : std::string(); }

} // namespace disc_voices
