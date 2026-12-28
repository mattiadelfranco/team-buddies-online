    // sound_steps.inc - the sounds being played, kept by the port (game/battle/sounds/sound_steps.cpp). Part of k_entry_hooks
    // (region_pal.inc). These are all the routines that know the list of them; with the switch off the game's own run.
    {"SYS", 0x8003E204u, "if (ours(OURS_TURN)) { sounds_clear(c); return; }"},
    {"SYS", 0x8003E238u, "if (ours(OURS_TURN)) { sounds_prepare(c); return; }"},
    {"SYS", 0x8003E2F8u, "if (ours(OURS_TURN)) { sound_start(c); return; }"},
    {"SYS", 0x8003E494u, "if (ours(OURS_TURN)) { sound_move(c); return; }"},
    {"SYS", 0x8003E4B4u, "if (ours(OURS_TURN)) { sound_stop(c); return; }"},
    {"SYS", 0x8003DEC4u, "if (ours(OURS_TURN)) { sounds_step(c); return; }"},
    {"SYS", 0x8003F35Cu, "if (ours(OURS_TURN)) { sounds_mute(c); return; }"},
    {"SYS", 0x8003F3B4u, "if (ours(OURS_TURN)) { sounds_unmute(c); return; }"},
