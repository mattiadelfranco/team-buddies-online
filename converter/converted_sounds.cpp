// converted_sounds.cpp - the Buddies' voices: each sample of the disc becomes a WAV file, in whose own terms it says how fast it is
// played and from where it repeats.
//
// A bank is an entry of BUDDIES.DAT: u32 how many samples, a row of 20 bytes for each, then their blocks.
#include "game_data.h"
#include "parts.h"
#include "sound_samples.h"
#include "wav.h"

namespace converter {
namespace {

struct SampleRow { uint32_t first_byte, bytes; int rate; };
constexpr uint32_t COUNT_BYTES = 4, ROW_BYTES = 20;

SampleRow row_at(const std::vector<uint8_t>& bank, uint32_t number) {
    const uint8_t* row = &bank[COUNT_BYTES + number * ROW_BYTES];
    return {little_endian_32(row), little_endian_32(row + 4), little_endian_16(row + 8)};
}

uint32_t samples_in(const std::vector<uint8_t>& bank) {
    if (bank.size() < COUNT_BYTES) return 0;
    const uint32_t count = little_endian_32(bank.data());
    if (count > (bank.size() - COUNT_BYTES) / ROW_BYTES) throw DiscError("a bank of sounds is damaged");
    return count;
}

// `list` gets a line for each: the console had room for so many bytes of them in a battle, and that decides which voices it has
void convert_bank(uint32_t entry, const std::vector<uint8_t>& bank, GameFiles& files, std::string& list) {
    const uint32_t count = samples_in(bank);
    for (uint32_t number = 0; number < count; number++) {
        const SampleRow row = row_at(bank, number);
        if ((uint64_t)row.first_byte + row.bytes > bank.size() || !row.rate) throw DiscError("a sound of the disc is damaged");
        const SoundSample sample = read_sound_sample(&bank[0] + row.first_byte, row.bytes);
        files.add(game_data::sound_name(entry, number), wav_file(sample.values, {1, row.rate}, sample.repeats_from));
        list += std::to_string(entry) + " " + std::to_string(number) + " " + std::to_string(row.bytes) + "\n";
    }
}

}  // namespace

void convert_voices(BuddiesDat& archive, GameFiles& files) {
    std::string list;
    for (const uint32_t entry : game_data::VOICES_OF_LANGUAGES) files.add(game_data::entry_name(entry), archive.entry(entry));
    for (uint32_t entry = game_data::FIRST_VOICES; entry <= game_data::LAST_VOICES; entry++) convert_bank(entry, archive.entry(entry), files, list);
    files.add(game_data::SOUND_LIST, std::vector<uint8_t>(list.begin(), list.end()));
}

}  // namespace converter
