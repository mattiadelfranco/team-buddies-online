// match_numbers.cpp - see match_numbers.h.
#include "match_numbers.h"

namespace {

MatchNumbers read() {
    const numbers::SubjectFile file("match");
    MatchNumbers all;
    file.read("seconds_of_silence", all.seconds_of_silence);
    file.read("phrases", all.phrases);
    file.read("beside_meeting", all.beside_meeting);
    return all;
}

} // namespace

const MatchNumbers& match_numbers() {
    static const MatchNumbers all = read();
    return all;
}
