// vehicle_numbers.h - the numbers of single kinds of vehicle, and of the legs of the walker and of the boss, that the disc has inside its programs (numbers.h).
// What a set of vehicles can change is not here: it is in the files of the vehicles themselves.
#pragma once
#include "numbers.h"

struct VehicleNumbers {
    static constexpr u32 MOVES = 11;              // of legs: walker::STANDS and those after it
    u16 frames_of_move[2 * MOVES];                // two for each move: its first and its last
    u16 walker_parts[MOVES];                      // which parts of the walker's legs each move is of, a bit each
    u32 boss_parts[MOVES];                        // the same for the boss
    s16 leg_points[4 * 4];                        // a place in each of four parts of a walker's legs: x, y, z and one of no use
    s16 thrown_from[3];                           // the way from the boss to whom it throws, before it is turned
    s16 thrown_by[3];                             // how fast that one goes, and where to
    s16 middle_of_aeroplane[3];                   // the way from its place to the middle of its body
    s16 middle_of_walker[3];
    s16 middle_of_boss[3];
    u16 unshielded_sides[3];                      // the turret that is a mission's goal, once without its shield: how wide, high and long,
    s16 unshielded_middle[3];                     // and the way to its middle
};
const VehicleNumbers& vehicle_numbers();
