// buddy_numbers.cpp - see buddy_numbers.h.
#include "buddy_numbers.h"

namespace {

BuddyNumbers read() {
    const numbers::SubjectFile file("buddies");
    BuddyNumbers all;
    file.read("middle_of_body", all.middle_of_body);
    file.read("feet_down", all.feet_down);
    file.read("colour_of_debris", all.colour_of_debris);
    file.read("footings", all.footings);
    file.read("surprises", all.surprises);
    return all;
}

} // namespace

const BuddyNumbers& buddy_numbers() {
    static const BuddyNumbers all = read();
    return all;
}
