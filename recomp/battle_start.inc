    // battle_start.inc - the rewrite's start family: how a battle begins (runtime/battle_start.cpp), is played and left
    // (runtime/match_turn.cpp; rec.h, "the rewrite"). Part of k_entry_hooks (region_pal.inc). With the family off the game's own code runs.
    {"SYS", 0x8003A7E4u, "if (ours(OURS_START)) { battle_start(c); return; }"},
    {"SYS", 0x8003A89Cu, "if (ours(OURS_START) && match_play(c)) return;"},
