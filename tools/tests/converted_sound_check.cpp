// converted_sound_check.cpp - converter/sound_samples.*, music_tracks.* and wav.* on made-up sounds (test_converted_sound.py).
// A sample is right when it gives what the sound chip would play, value for value and through many rounds of a repeated
// part. The chip is written here a second time, the plain way: block after block, following its marks.
#include "../../converter/music_tracks.h"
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

// ---------------------------------------------------------------- music

Bytes made_up_sector(uint8_t coding) {
    Bytes raw(converter::RAW_SECTOR_BYTES);
    for (uint8_t& byte : raw) byte = any_byte();
    raw[16] = 1;
    raw[17] = 5;
    raw[18] = 0x64;
    raw[19] = coding;
    return raw;
}

// Every second value of four bits belongs to the other ear when there are two
void check_music() {
    for (const bool two_ears : {true, false}) {
        converter::SongReader reader;
        Values values, wanted;
        Two before[2];
        for (int sector = 0; sector < 5; sector++) {
            const Bytes raw = made_up_sector(two_ears ? 1 : 4);
            const converter::SectorOfMusic about = converter::look_at_sector(raw.data());
            expect(about.is_sound && about.file == 1 && about.channel == 5, "a sector's channel");
            expect(about.two_ears == two_ears && about.rate == (two_ears ? 37800 : 18900), "a sector's rate and ears");
            reader.read(raw.data(), values);
            for (int group = 0; group < 18; group++) {
                const uint8_t* at = &raw[24 + group * 128];
                Values ears[2];
                for (int unit = 0; unit < 8; unit++) {
                    const int ear = two_ears ? unit % 2 : 0;
                    for (int i = 0; i < 28; i++)
                        ears[ear].push_back(decoded(at[16 + i * 4 + unit / 2] >> (unit % 2 * 4) & 15, at[4 + unit] & 0x3F, 4, before[ear]));
                }
                for (size_t i = 0; i < ears[0].size(); i++) {
                    wanted.push_back(ears[0][i]);
                    if (two_ears) wanted.push_back(ears[1][i]);
                }
            }
        }
        expect(values == wanted, two_ears ? "music for two ears" : "music for one ear");
    }
}

void check_header() {
    const uint8_t WANTED[] = {'R', 'I', 'F', 'F', 0x2C, 0, 0, 0, 'W', 'A', 'V', 'E', 'f', 'm', 't', ' ', 16, 0, 0, 0, 1, 0, 2, 0,
                              0xA8, 0x93, 0, 0, 0xA0, 0x4E, 2, 0, 4, 0, 16, 0, 'd', 'a', 't', 'a', 8, 0, 0, 0};
    const std::vector<uint8_t> header = converter::wav_header(4, {2, 37800});
    expect(header.size() == sizeof WANTED && !std::memcmp(header.data(), WANTED, sizeof WANTED), "the header of a WAV file");
}

}  // namespace

int main() {
    check_samples();
    check_music();
    check_header();
    return s_wrong != 0;
}
