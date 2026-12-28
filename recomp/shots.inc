    // shots.inc - the rewrite, family OURS_SHOTS: the routines of what flies out of a weapon that the port has its own code
    // for (runtime/shots_*.cpp). Part of k_entry_hooks (region_pal.inc).
#define SHOT(address, mine) {"GAME", address, "if (ours_run(c, OURS_SHOTS, " #address ", shots::" #mine ")) return;"}
    // how a shot moves (shots_motion.cpp)
    SHOT(0x80108500u, damage),
    SHOT(0x80108BE8u, grow_when_clear),
    SHOT(0x80109938u, direction),
    SHOT(0x80109CC0u, slow_by_drag),
    SHOT(0x8010A050u, gain_speed),
    SHOT(0x8010A140u, lose_speed),
    SHOT(0x8010A1D4u, follow_velocity),
    SHOT(0x8010A6D8u, stop),
    SHOT(0x8010A73Cu, angles_to_look_along),
    SHOT(0x8010A8CCu, bend_path),
    SHOT(0x8010AB3Cu, square_to_both),
    SHOT(0x8010C12Cu, send_off),
    SHOT(0x8010C194u, add_push),
#undef SHOT
