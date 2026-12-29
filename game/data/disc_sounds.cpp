// disc_sounds.cpp - see disc_sounds.h. Of a WAV file only what converter/wav.cpp writes is read.
#include "disc_sounds.h"
#include "disc_files.h"
#include "own_sounds.h"
#include "converter/game_data.h"
#include "game/console/psx.h"
#include <map>
#include <sstream>

namespace {

std::map<std::pair<u32, u32>, std::shared_ptr<const DiscSound>> s_kept;   // by file and place

u32 number_at(const std::vector<u8>& bytes, size_t at) {
    return bytes[at] | (u32)bytes[at + 1] << 8 | (u32)bytes[at + 2] << 16 | (u32)bytes[at + 3] << 24;
}

// A WAV file is a row of chunks after its first 12 bytes: four letters, how many bytes, then those
}  // namespace

DiscSound read_sound(const std::vector<u8>& bytes) {
    constexpr size_t FIRST_CHUNK = 12, CHUNK_HEAD = 8, RATE = 4, LOOP_BEGINS = 44;
    DiscSound sound{};
    for (size_t at = FIRST_CHUNK; at + CHUNK_HEAD <= bytes.size();) {
        const std::string name(bytes.begin() + (std::ptrdiff_t)at, bytes.begin() + (std::ptrdiff_t)at + 4);
        const size_t size = number_at(bytes, at + 4), chunk = at + CHUNK_HEAD;
        if (name == "fmt ") sound.rate = number_at(bytes, chunk + RATE);
        if (name == "smpl") sound.repeats_from = number_at(bytes, chunk + LOOP_BEGINS);
        if (name == "data") {
            sound.values.resize(size / sizeof(s16));
            for (size_t i = 0; i < sound.values.size(); i++) sound.values[i] = (s16)(bytes[chunk + 2 * i] | bytes[chunk + 2 * i + 1] << 8);
        }
        at = chunk + size;
    }
    return sound;
}

namespace {

// The list has a line for each sound: its file, its place there, its bytes
std::map<u32, std::vector<u32>> read_list() {
    const std::vector<u8> bytes = converted_file(game_data::SOUND_LIST);
    std::istringstream lines(std::string(bytes.begin(), bytes.end()));
    std::map<u32, std::vector<u32>> list;
    for (u32 file, place, size; lines >> file >> place >> size;) list[file].push_back(size);   // in the order of their places
    return list;
}

}  // namespace

std::shared_ptr<const DiscSound> disc_sound(u32 file, u32 place) {
    if (std::shared_ptr<const DiscSound> own = own_sounds::in_place_of(file, place)) return own;
    std::shared_ptr<const DiscSound>& kept = s_kept[{file, place}];
    if (!kept) kept = std::make_shared<const DiscSound>(read_sound(converted_file(game_data::sound_name(file, place))));
    return kept;
}

void forget_disc_sounds() { s_kept.clear(); }

const std::vector<u32>& console_bytes_of_sounds(u32 file) {
    static std::map<u32, std::vector<u32>> list = read_list();
    return list[file];
}
