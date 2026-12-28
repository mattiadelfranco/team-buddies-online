    // battle_storage.inc - the memory for what is loaded is the port's to give (game/battle/memory/battle_storage.cpp): what is left of the
    // game's routines asks here. Part of k_entry_hooks (region_pal.inc)
    {"SYS", 0x8003D3B4u, "storage_begin(c); return;"},
    {"SYS", 0x8003D44Cu, "storage_take(c); return;"},
    {"SYS", 0x8003D5C4u, "storage_give_back(c); return;"},
    {"SYS", 0x8003D68Cu, "storage_keep_of_last(c); return;"},
    {"SYS", 0x8003D6FCu, "storage_begin_last_at(c); return;"},
    {"SYS", 0x8003D754u, "storage_mark(c); return;"},
    {"SYS", 0x8003D7B4u, "storage_back_to_mark(c); return;"},
