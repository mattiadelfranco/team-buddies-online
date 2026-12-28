    // types.inc - the rewrite, family OURS_TYPES: the routines that make the types of the vehicles, weapons and shots of a
    // battle ready, for which the port has its own code (game/battle/models/types_*.cpp). Part of k_entry_hooks (region_pal.inc).
#define TYPES(address, mine) {"GAME", address, "if (ours_run(c, OURS_TYPES, " #address ", types::" #mine ")) return;"}
    // which ones the battle needs, and room for them (types_needed.cpp)
    TYPES(0x800F5D58u, find_vehicle_type),
    TYPES(0x800F6B44u, list_vehicles),
    TYPES(0x80103DF0u, list_weapons),
    TYPES(0x80107214u, list_shots),
    // each from its row of numbers on the disc (types_rows.cpp)
    TYPES(0x800F6E58u, vehicle_from_row),
    TYPES(0x801044B4u, weapon_from_row),
    TYPES(0x80107588u, shot_from_row),
    // what a vehicle's model says (types_models.cpp)
    TYPES(0x800F5D78u, finish_vehicles),
    TYPES(0x800F6870u, find_propellers),
    // the moves and the colours of a weapon (types_poses.cpp)
    TYPES(0x801031C4u, set_weapon_colours),
    TYPES(0x8010341Cu, set_weapon_moves),
    // room for the weapons and the shots (types_places.cpp)
    TYPES(0x800F2AA4u, begin_vehicle_list),
    TYPES(0x80103D50u, begin_weapon_list),
    TYPES(0x801071CCu, begin_shot_list),
    TYPES(0x800F2AC8u, end_list),
    TYPES(0x80103D74u, end_list),
    TYPES(0x801071F0u, end_list),
    TYPES(0x80102FD4u, weapons_list),
    TYPES(0x80102FFCu, weapons_memory),
    TYPES(0x80106D84u, shots_list),
    TYPES(0x80106DACu, shots_memory),
#undef TYPES
