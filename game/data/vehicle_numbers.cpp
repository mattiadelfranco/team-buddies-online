// vehicle_numbers.cpp - see vehicle_numbers.h.
#include "vehicle_numbers.h"

namespace {

VehicleNumbers read() {
    const numbers::SubjectFile file("vehicles");
    VehicleNumbers all;
    file.read("frames_of_move", all.frames_of_move);
    file.read("walker_parts", all.walker_parts);
    file.read("boss_parts", all.boss_parts);
    file.read("leg_points", all.leg_points);
    file.read("thrown_from", all.thrown_from);
    file.read("thrown_by", all.thrown_by);
    file.read("middle_of_aeroplane", all.middle_of_aeroplane);
    file.read("middle_of_walker", all.middle_of_walker);
    file.read("middle_of_boss", all.middle_of_boss);
    file.read("unshielded_sides", all.unshielded_sides);
    file.read("unshielded_middle", all.unshielded_middle);
    return all;
}

} // namespace

const VehicleNumbers& vehicle_numbers() {
    static const VehicleNumbers all = read();
    return all;
}
