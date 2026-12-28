    // physics.inc - the rewrite, family OURS_PHYSICS: the routines of bodies and of what touches what that the port has its own
    // code for (game/battle/physics/physics_*.cpp). Part of k_entry_hooks (region_pal.inc).
#define PHYSICS(address, mine) {"ENG", address, "if (ours_run(c, OURS_PHYSICS, " #address ", physics::" #mine ")) return;"}
    // a body: its shape and its place (physics_body.cpp). ENG 800806FC, 8008073C, 80080868, 800809B0, 80080BC0, 80080C48 and
    // 8008100C are parts of these that nothing else calls: they are rewritten there and need no hook
    PHYSICS(0x8007CBACu, body_begin),
    PHYSICS(0x8007CDA4u, direction),
    PHYSICS(0x800808ACu, body_holds),
    PHYSICS(0x80080EF4u, body_move),
    PHYSICS(0x80080F0Cu, body_set_offset),
    PHYSICS(0x80080F24u, body_edge_at),
    PHYSICS(0x80081124u, body_has_shape),
    PHYSICS(0x80081164u, body_set_box),
    PHYSICS(0x800811F4u, body_set_line),
    PHYSICS(0x80081318u, body_turn),
    PHYSICS(0x80081428u, body_radius),
    PHYSICS(0x80081BE0u, body_make_single),
    PHYSICS(0x80081BE8u, bodies_follow),
    PHYSICS(0x80081CDCu, bodies_follow_turned),
    // the bodies of the level's houses, made from their meshes (physics_level.cpp). ENG 80081568 and 8007CC04 are parts of these
    PHYSICS(0x80081480u, level_bodies_begin),
    PHYSICS(0x8008152Cu, level_bodies_shrink),
    PHYSICS(0x80081508u, body_of_level),
    PHYSICS(0x8007CBDCu, body_end),
    PHYSICS(0x80081598u, name_within),
    PHYSICS(0x800815E8u, body_of_mesh),
    // whether two bodies touch, by their shapes (physics_touch.cpp, physics_touch_boxes.cpp, physics_touch_line.cpp)
    PHYSICS(0x8007CC2Cu, ball_and_ball),
    PHYSICS(0x8007F7BCu, ball_and_pillar),
    PHYSICS(0x8007FA10u, ball_and_box),
    PHYSICS(0x8007D0C8u, ball_and_line),
    PHYSICS(0x8007CCD0u, pillar_and_pillar),
    PHYSICS(0x8007DFC0u, pillar_and_box),
    PHYSICS(0x8007FCB8u, pillar_and_line),
    PHYSICS(0x8007D318u, line_and_box),
    PHYSICS(0x8007E664u, box_and_box),
    PHYSICS(0x80080DE0u, line_meets_body),
    // the sectors of the map and what is in each (physics_sectors.cpp). ENG 8006E944, 8006EAE4, 8006EB80 and 8006F568 are parts of
    // these. ENG 8006E7A4 and what is between it and 8006E944 the compiler made: they empty the lists once, as the program starts
    PHYSICS(0x8006C32Cu, sectors_begin),
    PHYSICS(0x8006C3B8u, sector_of_place),
    PHYSICS(0x8006C434u, sector_nearest),
    PHYSICS(0x8006C4C8u, crate_at_place),
    PHYSICS(0x8006C708u, item_at_place),
    PHYSICS(0x8006C948u, sector_list_around),
    PHYSICS(0x8006DF48u, sector_ahead),
    PHYSICS(0x8006E5E8u, sector_list_within),
    PHYSICS(0x8006E73Cu, scenery_around),
    PHYSICS(0x8006E974u, sector_add_line),
    PHYSICS(0x8006E9D4u, sector_add),
    PHYSICS(0x8006EA2Cu, sector_remove),
    PHYSICS(0x8006EC58u, sector_count),
    PHYSICS(0x8006F38Cu, nearest_in_sector),
    PHYSICS(0x8006F454u, nearest_scenery_in_sector),
    PHYSICS(0x80075994u, thing_change_sector),
    PHYSICS(0x80075A48u, thing_change_to_nearest_sector),
    // which things a body or a place meets (physics_meet.cpp)
    PHYSICS(0x8006CA58u, things_touched),
    PHYSICS(0x8006CD34u, bodies_touched),
    PHYSICS(0x8006D21Cu, pairs_touched),
    PHYSICS(0x8006DAACu, things_at_place),
    // what is on the way from one place to another (physics_line.cpp). ENG 8006EE2C, 8006F124 and 800826CC are parts of these;
    // ENG 80091C64, which they ask too, never has anything to look at
    PHYSICS(0x8006E120u, thing_on_line),
    PHYSICS(0x8006E238u, first_on_way),
    PHYSICS(0x8006E4C4u, ground_ends_on_way),
    // and what is in the middle of the picture (physics_sight.cpp)
    PHYSICS(0x8006DBBCu, thing_in_sight),
#undef PHYSICS
