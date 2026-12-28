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
#undef VEHICLE
