// music_tracks.cpp - see music_tracks.h.
//
// A sector of sound holds 18 groups of 128 bytes: 16 that say how the values are foretold, then 28 rows of four bytes. A
// column of the rows, 4 bits wide or 8, is a unit of 28 values; of two ears, the units belong to left and right in turn.
#include "music_tracks.h"

namespace converter {
namespace {

constexpr size_t SUBHEADER = 16, DATA = 24;          // in a raw sector
constexpr uint8_t SOUND_IN_FORM_2 = 0x24;            // in the subheader's third byte: both bits
constexpr int GROUPS = 18, GROUP_BYTES = 128, HEADERS = 4, ROWS = 16, ROW_BYTES = 4;

bool has_wide_values(const uint8_t* raw) { return (raw[SUBHEADER + 3] >> 4 & 3) == 1; }

int16_t held_value(const uint8_t* row, int unit, bool wide) {
    if (wide) return (int16_t)(row[unit] << 8);
    return (int16_t)((row[unit / 2] >> (unit % 2 * 4) & 0xF) << 12);
}

}  // namespace

SectorOfMusic look_at_sector(const uint8_t* raw) {
    const uint8_t* about = raw + SUBHEADER;
    const uint8_t coding = about[3];
    return {(about[2] & SOUND_IN_FORM_2) == SOUND_IN_FORM_2, about[0], about[1], (coding & 3) == 1, (coding >> 2 & 3) == 1 ? 18900 : 37800};
}

void SongReader::read(const uint8_t* raw, std::vector<int16_t>& values) {
    const bool two_ears = look_at_sector(raw).two_ears, wide = has_wide_values(raw);
    const int units = wide ? 4 : 8, ears = two_ears ? 2 : 1;
    for (int number = 0; number < GROUPS; number++) {
        const uint8_t* group = raw + DATA + number * GROUP_BYTES;
        for (int unit = 0; unit < units; unit += ears) {
            const size_t first = values.size();
            values.resize(first + adpcm::VALUES_OF_UNIT * 2);
            for (int ear = 0; ear < ears; ear++) {
                const uint8_t header = group[HEADERS + unit + ear];
                const int shift = adpcm::shift_of(header);
                const adpcm::Weights& weights = adpcm::WEIGHTS[header >> 4 & 3];
                for (int i = 0; i < adpcm::VALUES_OF_UNIT; i++) {
                    const int16_t held = held_value(group + ROWS + i * ROW_BYTES, unit + ear, wide);
                    const int16_t value = adpcm::next_value(held, shift, weights, ears_[ear]);
                    values[first + i * 2 + ear] = value;
                    if (!two_ears) values[first + i * 2 + 1] = value;
                }
            }
        }
    }
}

}  // namespace converter
