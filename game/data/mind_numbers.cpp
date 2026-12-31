// mind_numbers.cpp - see mind_numbers.h.
#include "mind_numbers.h"

namespace {

MindNumbers read() {
    const numbers::SubjectFile file("minds");
    MindNumbers all;
    file.read("senses_of_time", all.senses_of_time);
    file.read("item_after", all.item_after);
    file.read("sounds_to_say", all.sounds_to_say);
    return all;
}

} // namespace

const MindNumbers& mind_numbers() {
    static const MindNumbers all = read();
    return all;
}
