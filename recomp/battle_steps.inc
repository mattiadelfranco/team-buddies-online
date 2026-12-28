    // battle_steps.inc - the rewrite's battle family: what a battle holds is made ready, and the round of it all once a step
    // (runtime/battle_steps.cpp; rec.h, "the rewrite"). Part of k_entry_hooks (region_pal.inc). With the family off the game's own code runs.
    {"ENG", 0x800722A4u, "if (ours(OURS_BATTLE) && battle_last_meeting(c)) return;"},
    {"ENG", 0x800A69D0u, "if (ours(OURS_BATTLE) && battle_make_ready(c)) return;"},
    {"ENG", 0x800A6A8Cu, "if (ours(OURS_BATTLE) && battle_step(c)) return;"},
    {"SYS", 0x8004054Cu, "if (ours(OURS_BATTLE) && battle_shuffle(c)) return;"},
    {"SYS", 0x800406ACu, "if (ours(OURS_BATTLE) && battle_chatter(c)) return;"},
