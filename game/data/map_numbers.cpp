// map_numbers.cpp - see map_numbers.h.
#include "map_numbers.h"

namespace {

MapNumbers read() {
    const numbers::SubjectFile file("map");
    MapNumbers all;
    file.read("sides_of_parted_body", all.sides_of_parted_body);
    file.read("middle_of_hidden_crate", all.middle_of_hidden_crate);
    return all;
}

} // namespace

const MapNumbers& map_numbers() {
    static const MapNumbers all = read();
    return all;
}
