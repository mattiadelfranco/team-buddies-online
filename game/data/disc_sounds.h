// disc_sounds.h - the sounds and voices of the disc, as the converter made them: a WAV file each (game_data/sounds), or a sound of
// ours in its place (own_sounds.h).
//
// The disc has them in files, of which each is loaded as a whole or in part: a sound is known by its file's number there and
// by its place in it.
#pragma once
#include "game/recompiled/rec.h"
#include <memory>
#include <vector>

struct DiscSound {
    static constexpr u32 NO_REPEAT = ~0u;
    std::vector<s16> values;
    u32 rate;                                         // so many of them a second
    u32 repeats_from = NO_REPEAT;                     // after the last one it goes on from this one
    u32 values_for_one = 1;                           // so many of them go by where a sound of the disc has one

    bool repeats() const { return repeats_from != NO_REPEAT; }
    // The value heard after `place` others, 0 before the first and after the last
    s32 value_at(s64 place) const {
        const s64 count = (s64)values.size();
        if (place >= count && repeats()) place = repeats_from + (place - count) % (count - repeats_from);
        return place >= 0 && place < count ? values[(size_t)place] : 0;
    }
};

DiscSound read_sound(const std::vector<u8>& wav);

// Read once and kept until none of them is wanted any more
std::shared_ptr<const DiscSound> disc_sound(u32 file, u32 place);
void forget_disc_sounds();

// For each sound of a file the bytes it took in the console's sound memory: that decides which of them a battle has
const std::vector<u32>& console_bytes_of_sounds(u32 file);
