// sound_numbers.cpp - see sound_numbers.h.
#include "sound_numbers.h"

namespace {

SoundNumbers read() {
    const numbers::SubjectFile file("sounds");
    SoundNumbers all;
    file.read("group_of_weapon", all.group_of_weapon);
    file.read("people_of_colour", all.people_of_colour);
    return all;
}

} // namespace

const SoundNumbers& sound_numbers() {
    static const SoundNumbers all = read();
    return all;
}
