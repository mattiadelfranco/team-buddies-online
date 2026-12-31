// disc_files.cpp - see disc_files.h.
#include "disc_files.h"
#include "animations.h"
#include "battle_values.h"
#include "level_shapes.h"
#include "level_texts.h"
#include "model_texts.h"
#include "numbers.h"
#include "own_sounds.h"
#include "sound_texts.h"
#include "table_files.h"
#include "values_folder.h"
#include "game/console/psx.h"
#include <map>

namespace {
std::map<u32, std::vector<u8>> s_replaced;       // what the game is given instead, by number
}

void disc_files_open() {
    level_texts::open();
    model_texts::open();
    own_sounds::open();
    values_folder::forget_hash();
    battle_values::open();
    numbers::open();
    sound_texts::open();
    table_files::open();
}

u64 disc_files_hash() {
    return level_texts::hash() ^ battle_values::hash() ^ values_folder::hash() ^ own_sounds::hash() ^ animations::hash() ^ model_texts::hash();
}

bool disc_file(u32 number, std::vector<u8>& bytes) {
    if (table_files::are_in(number)) bytes = table_files::file(number);
    else if (level_texts::are_in(number)) bytes = level_texts::whole_file(number);
    else if (model_texts::are_in(number)) bytes = model_texts::whole_file(number);
    else return false;
    return true;
}

void replace_disc_file(u32 number, std::vector<u8> bytes) { s_replaced[number] = level_shapes::measured(std::move(bytes)); }
void restore_disc_file(u32 number) { s_replaced.erase(number); }

u32 disc_file_size(u32 number) {
    if (const auto own = s_replaced.find(number); own != s_replaced.end()) return (u32)own->second.size();
    std::vector<u8> bytes;
    return disc_file(number, bytes) ? (u32)bytes.size() : 0;
}

std::vector<u8> game_file(u32 number) {
    if (const auto own = s_replaced.find(number); own != s_replaced.end()) return own->second;
    std::vector<u8> bytes;
    if (!disc_file(number, bytes)) fatal("A battle asks for the file %u, which the game does not have.", number);
    return bytes;
}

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
