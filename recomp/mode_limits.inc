    // Lists of a match's rules with room for four, which go on elsewhere from the fifth on (runtime/rec.h, match_list_place).
    // The actions a level does as it starts: the loader keeps their numbers on its stack, and reads the level's file there
    {"ENG", 0x8006FFFCu, "c->r[7] + c->r[4]", "start_action_place(c->r[7], c->r[4], c->r[17])"},
    {"ENG", 0x800701E8u, "c->r[18] + c->r[2]", "start_action_place(c->r[18], c->r[2], c->r[17])"},
    // the teams an ending makes win: GAME 800F0BA4 keeps their numbers on its stack, over its caller's registers from the
    // fifth on, and 800F0F40 reads them
    {"GAME", 0x800F0CD8u, "c->r[29] + c->r[4]", "winner_place(c->r[29] + 16u, c->r[4]) - 16u"},
    {"GAME", 0x800F0D94u, "c->r[29] + c->r[2]", "winner_place(c->r[29] + 16u, c->r[2]) - 16u"},
    {"GAME", 0x800F0EA0u, "c->r[3] + c->r[2]", "winner_place(c->r[3], c->r[2])"},
    {"GAME", 0x800F0ED4u, "c->r[3] + 4u", "winner_place(c->r[29] + 16u, (c->r[21] + 1u) << 2)"},
    {"GAME", 0x800F0FB0u, "c->r[2] + c->r[3]", "winner_place(c->r[3], c->r[2])"},
    // the winners the end of the match shows: written by the first two, over the end's own flags from the fifth on (the match
    // then never ended), and looked through by the others
    {"GAME", 0x800F03B0u, "c->r[3] + c->r[5]", "shown_winner_place(c->r[5], c->r[3])"},
    {"GAME", 0x800F10FCu, "c->r[2] + c->r[5]", "shown_winner_place(c->r[5], c->r[2])"},
    {"GAME", 0x800F15B8u, "c->r[7] + c->r[2]", "shown_winner_place(c->r[7], c->r[2])"},
    {"GAME", 0x800F1AD8u, "c->r[6] + c->r[2]", "shown_winner_place(c->r[6], c->r[2])"},
    {"GAME", 0x800F21DCu, "c->r[4] + c->r[2]", "shown_winner_place(c->r[4], c->r[2])"},
    {"ENG", 0x800A5028u, "c->r[6] + c->r[2]", "shown_winner_place(c->r[6], c->r[2])"},
    {"ENG", 0x800A5428u, "c->r[6] + c->r[2]", "shown_winner_place(c->r[6], c->r[2])"},
    {"ENG", 0x800A54B8u, "c->r[7] + c->r[2]", "shown_winner_place(c->r[7], c->r[2])"},
    {"ENG", 0x80063EACu, "c->r[7] + c->r[2]", "shown_winner_place(c->r[7], c->r[2])"},
    {"ENG", 0x80063FA0u, "c->r[7] + c->r[2]", "shown_winner_place(c->r[7], c->r[2])"},
