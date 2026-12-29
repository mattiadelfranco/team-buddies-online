    // sound_steps.inc - the sounds of a battle, kept by the port. Part of k_entry_hooks (region_pal.inc). First the routines
    // that know the list of the sounds being played (game/battle/sounds/sound_steps.cpp); with the switch off the game's own run.
    {"SYS", 0x8003E204u, "if (ours(OURS_SOUNDS)) { sounds_clear(c); return; }"},
    {"SYS", 0x8003E454u, "if (ours(OURS_SOUNDS)) { sounds_end(c); return; }"},
    {"SYS", 0x8003E238u, "if (ours(OURS_SOUNDS)) { sounds_prepare(c); return; }"},
    {"SYS", 0x8003DEC4u, "if (ours(OURS_SOUNDS)) { sounds_step(c); return; }"},
    {"SYS", 0x8003F35Cu, "if (ours(OURS_SOUNDS)) { sounds_mute(c); return; }"},
    {"SYS", 0x8003F3B4u, "if (ours(OURS_SOUNDS)) { sounds_unmute(c); return; }"},
    {"SYS", 0x8003E2F8u, "if (ours(OURS_SOUNDS)) { sound_start(c); return; }"},
    {"SYS", 0x8003E494u, "if (ours(OURS_SOUNDS)) { sound_move(c); return; }"},
    {"SYS", 0x8003E4B4u, "if (ours(OURS_SOUNDS)) { sound_stop(c); return; }"},
    // the music of battles; what the CD plays, the menus' songs, is the game's own code's still (game/audio/battle_music.cpp)
    {"SYS", 0x8003EA50u, "if (ours(OURS_SOUNDS) && music_goes_on(c)) return;"},
    {"SYS", 0x8003E9CCu, "if (ours(OURS_SOUNDS)) music_stops(c);"},
    // then, family OURS_SOUNDS, those that choose which sound is meant (game/battle/sounds/battle_sounds.cpp). The port's own code calls
    // battle_sounds.h; these lines are for the routines of the game's own that still ask, those of the menus among them
#define SOUNDS(address, mine) {"SYS", address, "if (ours_run(c, OURS_SOUNDS, " #address ", " #mine ")) return;"}
    SOUNDS(0x800402E0u, sound_of_battle),
    SOUNDS(0x800401ECu, sound_of_vehicle),
    SOUNDS(0x8004033Cu, sound_of_weapon),
    SOUNDS(0x8003FEF4u, sound_of_voice),
    SOUNDS(0x80040278u, sound_of_menu),
    SOUNDS(0x8003EBF0u, sound_people),
    SOUNDS(0x8003F408u, sound_voice_of_shot),
    // and those that load them (game/battle/sounds/battle_sounds_load.cpp)
    SOUNDS(0x8003DA74u, sounds_load),
    SOUNDS(0x8003DC24u, sounds_load_menus),
    SOUNDS(0x8003DB44u, sounds_unload),
#undef SOUNDS
