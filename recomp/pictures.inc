    // pictures.inc - the rhythm of a battle: a picture is finished, waits for its two vblanks and changes places with the other
    // (game/battle/match/pictures.cpp). Part of k_entry_hooks (region_pal.inc).
    {"SYS", 0x8003CC50u, "if (ours(OURS_TURN)) { picture_next(c); return; }"},
    {"SYS", 0x8003CB10u, "if (ours(OURS_TURN)) { picture_show(c); return; }"},
    {"SYS", 0x8003CC00u, "if (ours(OURS_TURN)) { picture_begin_list(c); return; }"},
    {"SYS", 0x8003CBC8u, "if (ours(OURS_TURN)) { picture_begin_commands(c); return; }"},
