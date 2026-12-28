    // battle_steps.inc - the rewrite's battle family: what a battle holds is made ready, and the round of it all once a step
    // (runtime/battle_steps.cpp, battle_toy_out.cpp, battle_ball.cpp, placed_tank.cpp; rec.h, "the rewrite"). Part of k_entry_hooks (region_pal.inc). With the family off the game's own code runs.
    {"ENG", 0x800722A4u, "if (ours(OURS_BATTLE) && battle_last_meeting(c)) return;"},
    {"ENG", 0x80073640u, "if (ours(OURS_BATTLE) && battle_toy_out(c)) return;"},
    {"ENG", 0x800A4568u, "if (ours(OURS_BATTLE) && battle_load(c)) return;"},
    {"ENG", 0x800A69D0u, "if (ours(OURS_BATTLE) && battle_make_ready(c)) return;"},
    {"ENG", 0x800A6A8Cu, "if (ours(OURS_BATTLE) && battle_step(c)) return;"},
    {"ENG", 0x800A8780u, "if (ours(OURS_BATTLE) && battle_place_vehicles(c)) return;"},
    {"GAME", 0x800EAA9Cu, "if (ours(OURS_BATTLE) && battle_ball_step(c)) return;"},
    {"GAME", 0x800ECD10u, "if (ours(OURS_BATTLE) && battle_ball_in_goal(c)) return;"},
    {"SYS", 0x8004054Cu, "if (ours(OURS_BATTLE) && battle_shuffle(c)) return;"},
    {"SYS", 0x800406ACu, "if (ours(OURS_BATTLE) && battle_chatter(c)) return;"},
