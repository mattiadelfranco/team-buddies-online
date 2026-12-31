// weapon_numbers.cpp - see weapon_numbers.h.
#include "weapon_numbers.h"

namespace {

WeaponNumbers read() {
    const numbers::SubjectFile file("weapons");
    WeaponNumbers all;
    file.read("sparks_from_boss", all.sparks_from_boss);
    file.read("sparks_to_boss", all.sparks_to_boss);
    file.read("mine_size", all.mine_size);
    file.read("mine_tread", all.mine_tread);
    file.read("mine_arming", all.mine_arming);
    file.read("mines_of_team", all.mines_of_team);
    return all;
}

} // namespace

const WeaponNumbers& weapon_numbers() {
    static const WeaponNumbers all = read();
    return all;
}
