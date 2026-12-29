// sound_samples.cpp - see sound_samples.h.
//
// The sound chip reads a sample in blocks of 16 bytes: how its values are foretold, what the block is, then 28 values of
// four bits. A sample that repeats jumps from its last block back to one marked before.
//
// The values after that jump are foretold from the end of the sample, not from what stood before the marked block, so the
// second time round differs a little from the first, and the third from the second, until two rounds are the same. An
// ordinary audio file knows only one round. So the rounds are written out here until one begins as an earlier one did:
// from there on everything repeats exactly, and what is heard is what the console played.
#include "sound_samples.h"
#include "adpcm.h"

namespace converter {
namespace {

constexpr size_t BLOCK_BYTES = 16, FIRST_VALUE = 2;
constexpr uint8_t IS_LAST = 1, REPEATS = 2, IS_REPEATED_FROM = 4;   // in a block's second byte
constexpr int WAYS = 5;                              // of foretelling; the console takes a higher number for the last one
constexpr size_t MOST_ROUNDS = 256;                  // of a repeated part, if no two are ever the same

void read_block(const uint8_t* block, adpcm::Before& before, std::vector<int16_t>& values) {
    const int shift = adpcm::shift_of(block[0]);
    const adpcm::Weights& weights = adpcm::WEIGHTS[std::min((block[0] >> 4) & 7, WAYS - 1)];
    for (int i = 0; i < adpcm::VALUES_OF_UNIT; i++) {
        const int four_bits = block[FIRST_VALUE + i / 2] >> (i % 2 * 4) & 0xF;
        values.push_back(adpcm::next_value((int16_t)(four_bits << 12), shift, weights, before));
    }
}

struct Blocks {
    size_t count = 0;                                // to the last one, which is counted
    size_t repeated_from = 0;
    bool repeats = false;
};

Blocks look_through(const uint8_t* blocks, size_t bytes) {
    Blocks found;
    while (found.count < bytes / BLOCK_BYTES) {
        const uint8_t what = blocks[found.count * BLOCK_BYTES + 1];
        if (what & IS_REPEATED_FROM) found.repeated_from = found.count;
        found.count++;
        if (what & IS_LAST) {
            found.repeats = what & REPEATS;
            break;
        }
    }
    return found;
}

// How a time round begins: what stood before it, and where its values are
struct Round { adpcm::Before before; size_t first_value; };

}  // namespace

SoundSample read_sound_sample(const uint8_t* blocks, size_t bytes) {
    const Blocks found = look_through(blocks, bytes);
    SoundSample sample;
    adpcm::Before before;
    std::vector<Round> rounds;
    const auto read_from = [&](size_t block) {
        for (; block < found.count; block++) {
            const bool begins_round = found.repeats && block == found.repeated_from;
            if (begins_round) rounds.push_back({before, sample.values.size()});
            read_block(blocks + block * BLOCK_BYTES, before, sample.values);
        }
    };
    read_from(0);
    while (found.repeats) {
        const auto same = std::find_if(rounds.begin(), rounds.end(), [&](const Round& round) { return round.before == before; });
        if (same != rounds.end() || rounds.size() == MOST_ROUNDS) {
            sample.repeats_from = (uint32_t)(same != rounds.end() ? same : rounds.end() - 1)->first_value;
            break;
        }
        read_from(found.repeated_from);
    }
    return sample;
}

}  // namespace converter
