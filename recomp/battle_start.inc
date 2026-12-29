    // battle_start.inc - the rewrite's start family: how a battle begins (game/battle/match/battle_start.cpp), is played and left
    // (game/battle/match/match_turn.cpp; rec.h, "the rewrite"). Part of k_entry_hooks (region_pal.inc). The first three are
    // always ours: the films' and the menus' code is not in this game (recomp.cpp: k_left_out).
    {"SYS", 0x8003A3A0u, "c->r[2] = 1u; return;"},   // the logos before the menus: over
    {"SYS", 0x8003A404u, "c->r[2] = 1u; return;"},   // and the first film
    {"SYS", 0x8003A7E4u, "c->r[2] = battle_start(c); return;"},
    {"SYS", 0x8003A89Cu, "if (ours(OURS_START)) { c->r[2] = match_play(c); return; }"},
    // the pads the battle goes on with after a pause (game/battle/input/battle_pads.cpp)
    {"SYS", 0x80041BE4u, "if (ours(OURS_TURN)) { battle_pads_begin(c); return; }"},
