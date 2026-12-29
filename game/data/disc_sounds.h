// disc_sounds.h - the sounds of the disc as the converter made them, a WAV file each (game_data/sounds). The battles take the voices of
// them; the effects are ours (own_sounds.h).
//
// The disc has them in files: a sound is known by its file's number there and by its place in it.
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

u32 disc_sounds_in(u32 file);                         // how many it has; 0 as well when the player has none of the disc's sounds
