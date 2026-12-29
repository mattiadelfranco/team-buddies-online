// converted_sound_check.cpp - converter/sound_samples.* and wav.* on made-up sounds (test_converted_sound.py).
// A sample is right when it gives what the sound chip would play, value for value and through many rounds of a repeated
// part. The chip is written here a second time, the plain way: block after block, following its marks.
#include "../../converter/sound_samples.h"
#include "../../converter/wav.h"
#include <cstdio>
#include <cstring>
#include <random>

namespace {

using Bytes = std::vector<uint8_t>;
using Values = std::vector<int16_t>;

int s_wrong = 0;
void expect(bool right, const char* what) {
    if (right) return;
    printf("wrong: %s\n", what);
    s_wrong++;
}

std::mt19937 s_chance(2986);
uint8_t any_byte() { return (uint8_t)s_chance(); }

constexpr int K0[] = {0, 60, 115, 98, 122}, K1[] = {0, 0, -52, -55, -60};
struct Two { int old = 0, older = 0; };

int16_t decoded(int four_bits, int header, int ways, Two& two) {
    int shift = header & 15, way = header >> 4;
    if (shift > 12) shift = 9;
    if (way >= ways) way = ways - 1;
    int value = ((int16_t)(four_bits << 12) >> shift) + ((two.old * K0[way] + two.older * K1[way] + 32) >> 6);
    value = value > 32767 ? 32767 : value < -32768 ? -32768 : value;
    two = {value, two.old};
    return (int16_t)value;
}

// ---------------------------------------------------------------- sound effects

Bytes made_up_sample(size_t blocks, int repeated_from) {
    Bytes bytes(blocks * 16);
    for (uint8_t& byte : bytes) byte = any_byte();
    for (size_t block = 0; block < blocks; block++) {
        bytes[block * 16] &= 0x7F;
        bytes[block * 16 + 1] = (int)block == repeated_from ? 4 : 0;
    }
    bytes[(blocks - 1) * 16 + 1] |= repeated_from >= 0 ? 3 : 1;
    return bytes;
}

Values played_by_chip(const Bytes& bytes, size_t count) {
    Values values;
    Two two;
    for (size_t block = 0, repeat = 0; values.size() < count;) {
        const uint8_t* at = &bytes[block * 16];
        if (at[1] & 4) repeat = block;
        for (int i = 0; i < 28; i++) values.push_back(decoded(at[2 + i / 2] >> (i % 2 * 4) & 15, at[0], 5, two));
        if ((at[1] & 1) && !(at[1] & 2)) break;
        block = at[1] & 1 ? repeat : block + 1;
    }
    return values;
}

int16_t value_at(const converter::SoundSample& sample, size_t at) {
    if (at < sample.values.size()) return sample.values[at];
    const size_t round = sample.values.size() - sample.repeats_from;
    return sample.values[sample.repeats_from + (at - sample.repeats_from) % round];
}

void check_samples() {
    for (int number = 0; number < 400; number++) {
        const int blocks = 1 + (int)(s_chance() % 40), repeated_from = number % 2 ? (int)(s_chance() % blocks) : -1;
        const Bytes bytes = made_up_sample(blocks, repeated_from);
        const converter::SoundSample sample = converter::read_sound_sample(bytes.data(), bytes.size());
        if (repeated_from < 0) {
            expect(sample.repeats_from == converter::NO_REPEAT, "a sample that ends does not repeat");
            expect(sample.values == played_by_chip(bytes, SIZE_MAX), "a sample that ends");
            continue;
        }
        expect(sample.repeats_from < sample.values.size(), "a sample that repeats has a part to repeat");
        const Values played = played_by_chip(bytes, sample.values.size() * 5);
        bool same = true;
        for (size_t at = 0; at < played.size() && same; at++) same = played[at] == value_at(sample, at);
        expect(same, "a sample that repeats, five times over");
    }
    const Bytes endless(16 * 3);                     // no block says that it is the last
    expect(converter::read_sound_sample(endless.data(), endless.size()).values.size() == 28 * 3, "a sample without an end");
    expect(converter::read_sound_sample(endless.data(), 0).values.empty(), "a sample of nothing");
}

// ---------------------------------------------------------------- files

void check_wav_file() {
    const uint8_t WANTED[] = {'R', 'I', 'F', 'F', 0x2C, 0, 0, 0, 'W', 'A', 'V', 'E', 'f', 'm', 't', ' ', 16, 0, 0, 0, 1, 0, 2, 0,
                              0xA8, 0x93, 0, 0, 0xA0, 0x4E, 2, 0, 4, 0, 16, 0, 'd', 'a', 't', 'a', 8, 0, 0, 0,
                              1, 0, 0xFE, 0xFF, 3, 0, 0xFC, 0xFF};
    const std::vector<uint8_t> file = converter::wav_file({1, -2, 3, -4}, {2, 37800});
    expect(file.size() == sizeof WANTED && !std::memcmp(file.data(), WANTED, sizeof WANTED), "a WAV file");
}

}  // namespace

int main() {
    check_samples();
    check_wav_file();
    return s_wrong != 0;
}
