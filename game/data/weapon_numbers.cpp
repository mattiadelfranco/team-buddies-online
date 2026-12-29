// weapon_numbers.cpp - see weapon_numbers.h.
#include "weapon_numbers.h"

namespace {

WeaponNumbers read() {
    const numbers::SubjectFile file("weapons");
    WeaponNumbers all;
    file.read("sparks_from_boss", all.sparks_from_boss);
    file.read("sparks_to_boss", all.sparks_to_boss);
    return all;
}

} // namespace

const WeaponNumbers& weapon_numbers() {
    static const WeaponNumbers all = read();
    return all;
}
