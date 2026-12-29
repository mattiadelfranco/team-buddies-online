    // ground.inc - the rewrite, family OURS_GROUND: the routines of the ground, and of the sums with angles, that the port has its
    // own code for (game/battle/map/ground_*.cpp). Part of k_entry_hooks (region_pal.inc).
#define GROUND(address, mine) {"ENG", address, "if (ours_run(c, OURS_GROUND, " #address ", terrain::" #mine ")) return;"}
    // what is asked of it (ground_squares.cpp). ENG 800A7478 and 800A7530 are parts of the first
    GROUND(0x800A9794u, direction_at),
    GROUND(0x800A9858u, is_too_steep),
    GROUND(0x800AC6C4u, kind_of_ground),
    GROUND(0x800ABE48u, keep_on_map),
    GROUND(0x800AB26Cu, set_part_in_use),
    GROUND(0x800AB83Cu, place_beside),
    GROUND(0x800ABD04u, part_of_level_at),
    GROUND(0x800ABD20u, nearest_scenery),
    GROUND(0x800A79F4u, keep_square),
    // explosions (ground_craters.cpp). ENG 800ABEA0 and 800AA07C are parts of it
    GROUND(0x800AC1F0u, make_crater),
    // what moves (ground_moving.cpp)
    GROUND(0x800A921Cu, step_moving_squares),
    GROUND(0x800A7AB0u, colour_pad),
    GROUND(0x800A9034u, step_lava),
    GROUND(0x800A7BA4u, drop_gravestone),
    // angles and matrices (ground_angles.cpp)
    GROUND(0x800B1000u, matrix_of_angles),
    GROUND(0x800B1190u, matrix_of_angles_y_last),
    GROUND(0x800B0E84u, matrix_of_angles_z_last),
    GROUND(0x800B1778u, unpack_bone),
    GROUND(0x800B130Cu, stretch_matrix),
    GROUND(0x800B13D4u, take_away_along),
    // a level is loaded (ground_level.cpp, ground_load.cpp, ground_shape.cpp)
    GROUND(0x800A7CECu, read_level),
    GROUND(0x800A7FBCu, read_terrain),
    GROUND(0x800A8AB0u, read_kinds),
    GROUND(0x800A8B6Cu, area_between),
    GROUND(0x800AA4B0u, measure_blocks),
    GROUND(0x800A96A0u, fold_squares),
    GROUND(0x800A99B4u, direct_squares),
    GROUND(0x800A8BE0u, light_corners),
#undef GROUND
