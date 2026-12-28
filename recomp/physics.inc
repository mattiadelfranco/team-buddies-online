    // physics.inc - the rewrite, family OURS_PHYSICS: the routines of bodies and of what touches what that the port has its own
    // code for (runtime/physics_*.cpp). Part of k_entry_hooks (region_pal.inc).
#define PHYSICS(address, mine) {"ENG", address, "if (ours_run(c, OURS_PHYSICS, " #address ", physics::" #mine ")) return;"}
    // a body: its shape and its place (physics_body.cpp). ENG 800806FC, 8008073C, 80080868, 800809B0, 80080BC0, 80080C48 and
    // 8008100C are parts of these that nothing else calls: they are rewritten there and need no hook
    PHYSICS(0x8007CBACu, body_begin),
    PHYSICS(0x8007CBDCu, body_end),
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
    PHYSICS(0x80081508u, body_of_level),
    PHYSICS(0x80081598u, name_within),
    PHYSICS(0x80081BE0u, body_make_single),
    PHYSICS(0x80081BE8u, bodies_follow),
    PHYSICS(0x80081CDCu, bodies_follow_turned),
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
#undef PHYSICS
