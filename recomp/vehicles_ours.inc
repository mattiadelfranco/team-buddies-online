    // vehicles_ours.inc - the rewrite, family OURS_VEHICLES: the routines of vehicles and turrets that the port has its own
    // code for (runtime/vehicles_*.cpp). Part of k_entry_hooks (region_pal.inc). The types of vehicles are vehicles.inc's.
#define VEHICLE(address, mine) {"GAME", address, "if (ours_run(c, OURS_VEHICLES, " #address ", vehicles_ours::" #mine ")) return;"}
    // how a vehicle begins and ends, and what the game asks about it (vehicles_life.cpp)
    VEHICLE(0x800F23F4u, create),
    VEHICLE(0x800F2768u, take_place),
    VEHICLE(0x800F2B34u, make),
    VEHICLE(0x800F2740u, give_place_back),
    VEHICLE(0x800F2F80u, end),
    VEHICLE(0x800F31A8u, leave_battle),
    VEHICLE(0x800F30F8u, forget),
    VEHICLE(0x800F25ECu, step_all),
    VEHICLE(0x800F27D0u, nearest),
    VEHICLE(0x800F28A8u, nearest_of_species),
    VEHICLE(0x800F29ECu, is_there_one),
    VEHICLE(0x800F3170u, which_seat),
    VEHICLE(0x800F57C4u, which_crate),
    VEHICLE(0x800F5A38u, taken_seats),
    VEHICLE(0x800F5B70u, empty_seats),
    VEHICLE(0x800F5A84u, hidden_from),
    VEHICLE(0x800F5B5Cu, friction),
    // who and what is on board (vehicles_seats.cpp)
    VEHICLE(0x800F3914u, seat_taken),
    VEHICLE(0x800F3AF4u, seat_left),
    VEHICLE(0x800F3BC8u, place_seats),
    VEHICLE(0x800F41ECu, place_riders),
    VEHICLE(0x800F49A8u, half_round),
    VEHICLE(0x800F4A18u, can_look),
    VEHICLE(0x800F56C0u, pick_up),
    VEHICLE(0x800F5808u, drop_crates),
    // its guns, and the sounds it makes (vehicles_guns.cpp)
    VEHICLE(0x800F4A90u, step_gun),
    VEHICLE(0x800F4D78u, begin_to_shoot),
    VEHICLE(0x800F4DDCu, stop_shooting),
    VEHICLE(0x800F4E28u, step_weapons),
    VEHICLE(0x800F5880u, step_sounds),
    VEHICLE(0x800F59E4u, sound_of_turning),
#undef VEHICLE
