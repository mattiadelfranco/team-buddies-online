    // disc_files.inc - the game's files come from game_data/ (game/data/disc_files.cpp), never from the disc. Part of k_entry_hooks
    // (region_pal.inc). There is no switch: the disc has no custom levels.
    {"SYS", 0x8003CFC0u, "game_file_size(c); return;"},
    {"SYS", 0x8003D234u, "game_file_load(c); return;"},
    {"SYS", 0x8003D0CCu, "game_file_load(c); return;"},
