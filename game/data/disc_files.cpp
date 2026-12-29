// disc_files.cpp - see disc_files.h. The two routines at the end take the place of the game's own, which read the disc.
#include "disc_files.h"
#include "animations.h"
#include "battle_values.h"
#include "file_routines.h"
#include "level_shapes.h"
#include "level_texts.h"
#include "model_texts.h"
#include "own_sounds.h"
#include "converter/game_data.h"
#include "shared/files.h"
#include "game/console/psx.h"
#include <cinttypes>
#include <map>

namespace {

struct File { u64 hash, bytes; };
std::map<std::string, File> s_listed;            // all of them, by name
std::vector<File> s_files;                       // the archive's, by number
std::map<u32, std::vector<u8>> s_replaced;       // what the game is given instead, by number
u64 s_hash;

std::string path_of(const std::string& name) { return g_base_dir + game_data::FOLDER + "/" + name; }

// FNV-1a, 64 bits, as converter/game_files.cpp has it in the list
u64 hash_of(const u8* bytes, size_t count) {
    u64 hash = 14695981039346656037ull;
    for (size_t i = 0; i < count; i++) hash = (hash ^ bytes[i]) * 1099511628211ull;
    return hash;
}

bool read_whole(const std::string& path, std::vector<u8>& bytes) {
    FILE* file = fopen(path.c_str(), "rb");
    if (!file) return false;
    bytes.clear();
    u8 part[65536];
    while (const size_t count = fread(part, 1, sizeof part, file)) bytes.insert(bytes.end(), part, part + count);
    const bool whole = !ferror(file);
    fclose(file);
    return whole;
}

[[noreturn]] void damaged(const std::string& name) {
    fatal("A file of the game is missing or damaged:\n%s\nDelete the folder %s next to the game and open the launcher: it makes it again from your disc.",
          path_of(name).c_str(), game_data::FOLDER);
}

// One that is not as the list says would be a battle that goes its own way, alone among the players'
std::vector<u8> read_checked(const std::string& name, const File& file) {
    std::vector<u8> bytes;
    if (!read_whole(path_of(name), bytes) || bytes.size() != file.bytes || hash_of(bytes.data(), bytes.size()) != file.hash) damaged(name);
    return bytes;
}

} // namespace

bool disc_files_open() {
    std::vector<u8> bytes;
    if (!read_whole(path_of(game_data::LIST), bytes)) return false;
    const std::string list(bytes.begin(), bytes.end()), first = game_data::first_line_of_list();
    if (list.compare(0, first.size(), first) != 0) return false;

    std::map<std::string, File> listed;
    for (size_t at = first.size(), end; (end = list.find('\n', at)) != std::string::npos; at = end + 1) {
        const std::string line = list.substr(at, end - at);
        File file;
        int name = 0;
        if (sscanf(line.c_str(), "%" SCNx64 " %" SCNu64 " %n", &file.hash, &file.bytes, &name) != 2 || !name) return false;
        listed[line.substr((size_t)name)] = file;
    }
    s_files.clear();
    for (auto found = listed.find(game_data::entry_name(0)); found != listed.end(); found = listed.find(game_data::entry_name((unsigned)s_files.size())))
        s_files.push_back(found->second);
    s_listed = std::move(listed);
    level_texts::open();
    model_texts::open();
    own_sounds::open();
    s_hash = hash_of(bytes.data(), bytes.size());
    plog("game data: %zu files, fnv %016llx\n", s_files.size(), (unsigned long long)s_hash);
    return !s_files.empty();
}

u64 disc_files_hash() { return s_hash ^ level_texts::hash() ^ battle_values::hash() ^ own_sounds::hash() ^ animations::hash() ^ model_texts::hash(); }

bool disc_file(u32 number, std::vector<u8>& bytes) {
    if (number >= s_files.size()) return false;
    bytes = read_checked(game_data::entry_name(number), s_files[number]);
    if (model_texts::are_in(number)) bytes = model_texts::whole_file(number, bytes);
    if (level_texts::are_in(number)) bytes = level_texts::whole_file(number, bytes);
    battle_values::put_in(number, bytes);
    return true;
}

std::vector<u8> converted_file(const std::string& name) {
    const auto file = s_listed.find(name);
    if (file == s_listed.end()) damaged(name);
    return read_checked(name, file->second);
}

std::string path_of_converted(const std::string& name) { return s_listed.count(name) ? path_of(name) : std::string(); }

void replace_disc_file(u32 number, std::vector<u8> bytes) { s_replaced[number] = level_shapes::measured(std::move(bytes)); }
void restore_disc_file(u32 number) { s_replaced.erase(number); }

u32 disc_file_size(u32 number) {
    if (const auto own = s_replaced.find(number); own != s_replaced.end()) return (u32)own->second.size();
    if (number >= s_files.size()) return 0;
    return level_texts::are_in(number) || model_texts::are_in(number) ? (u32)game_file(number).size() : (u32)s_files[number].bytes;
}

std::vector<u8> game_file(u32 number) {
    if (const auto own = s_replaced.find(number); own != s_replaced.end()) return own->second;
    std::vector<u8> bytes;
    if (!disc_file(number, bytes)) damaged(game_data::entry_name(number));   // the list was cut short
    return bytes;
}

// ---------------------------------------------------------------- the game asks

// SYS 8003CFC0 (a0: a file's number) -> its bytes
void game_file_size(CPU* c) { c->r[2] = disc_file_size((u32)(s32)(s16)c->r[4]); }

u32 load_disc_file(u32 number, battle_storage::End end) {
    const std::vector<u8> file = game_file(number);
    const u32 room = ((u32)file.size() + 3) & ~3u, address = battle_storage::take(room, end), at = address & RAM_MASK;
    if (!file.empty()) {
        if (!at || at + room > RAM_BYTES) fatal("There is no room in the game's memory for its file %u (%u bytes).", number, room);
        memcpy(g_ram + at, file.data(), file.size());
        memset(g_ram + at + file.size(), 0, room - file.size());
    }
    return address;
}

// SYS 8003D234 and 8003D0CC (a0: a file's number, a1: which end of the memory it goes to, and whether the answer has the highest bit
// of a game's address) -> where it is. The game's own came back while the drive was still reading, and another routine (8003D084)
// waited for the end: here the file is there at once, so that one finds nothing to wait for.
void game_file_load(CPU* c) {
    constexpr u32 FROM_ABOVE = 1, WHOLE_ADDRESS = 2;
    const u32 how = c->r[5], address = load_disc_file((u32)(s32)(s16)c->r[4], how & FROM_ABOVE ? battle_storage::ABOVE : battle_storage::BELOW);
    c->r[2] = address && how & WHOLE_ADDRESS ? address | 0x80000000u : address;
}
