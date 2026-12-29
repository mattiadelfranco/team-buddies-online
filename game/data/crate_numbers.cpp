// crate_numbers.cpp - see crate_numbers.h.
#include "crate_numbers.h"

namespace {

CrateNumbers read() {
    const numbers::SubjectFile file("crates");
    CrateNumbers all;
    file.read("pile_of_sides", all.pile_of_sides);
    file.read("sides_of_item", all.sides_of_item);
    file.read("sides_of_black", all.sides_of_black);
    file.read("pile_of_black", all.pile_of_black);
    return all;
}

} // namespace

const CrateNumbers& crate_numbers() {
    static const CrateNumbers all = read();
    return all;
}
