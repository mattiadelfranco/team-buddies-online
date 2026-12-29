// voice_recordings.cpp - see voice_recordings.h.
#include "voice_recordings.h"
#include "game/battle/sounds/sound_steps.h"
#include "game/console/psx.h"
#include "game/data/disc_voices.h"
#include "converter/game_data.h"
#include <algorithm>
#include <iterator>

namespace {

struct Recording { u32 file, place; };
using Ways = std::vector<Recording>;                 // in which one thing is said

// The disc has a list of the voices in each language: for each speaker the first of its files, two bytes, and then how many ways it
// has of saying each thing. The files of a speaker follow each other and have them all in that order. The peoples come after the units
class Language {
public:
    Language(u32 list, u32 first_file) {
        const std::vector<u8> bytes = disc_voices::file(game_data::entry_name(list));
        if (bytes.size() < WAYS + SPEAKERS * sound_texts::VOICES) return;
        for (u32 people = 0; people < sounds::PEOPLES; people++) {
            const u32 speaker = FIRST_PEOPLE + people;
            Recording next = {first_file + bytes[2 * speaker] + (bytes[2 * speaker + 1] << 8), 0};
            for (u32 which = 0; which < sound_texts::VOICES; which++)
                for (u32 way = bytes[WAYS + speaker * sound_texts::VOICES + which]; way; way--) add(said_[people][which], next);
        }
    }

    const Ways& ways(u32 people, u32 which) const { return said_[people][which]; }

private:
    static constexpr u32 SPEAKERS = 70, FIRST_PEOPLE = 62, WAYS = 2 * SPEAKERS;

    static void add(Ways& ways, Recording& next) {
        if (next.place == disc_sounds_in(next.file)) next = {next.file + 1, 0};
        if (next.place < disc_sounds_in(next.file)) ways.push_back(next);
        next.place++;
    }

    Ways said_[sounds::PEOPLES][sound_texts::VOICES];
};

const Language& spoken_language() {
    static const Language LANGUAGES[] = {{game_data::VOICES_OF_LANGUAGES[0], 23}, {game_data::VOICES_OF_LANGUAGES[1], 136}, {game_data::VOICES_OF_LANGUAGES[2], 282}};   // as settings.h has them
    return LANGUAGES[std::clamp(g_settings.language, 0, (int)std::size(LANGUAGES) - 1)];
}

} // namespace

std::shared_ptr<const DiscSound> voice_recordings::one_of(u32 people, u32 which, u16 serial) {
    const Ways& ways = spoken_language().ways(people, which);
    if (ways.empty()) return nullptr;
    const Recording& chosen = ways[serial % ways.size()];
    return disc_sound(chosen.file, chosen.place);
}
