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
    // the zones a unit, a vehicle or a shot is in: the third was written over the registers its caller had saved
    {"GAME", 0x800EC930u, "c->r[2] + c->r[5]", "zone_here_place(c->r[5], c->r[2])"},
    {"ENG", 0x80056934u, "c->r[19] + c->r[2]", "zone_here_place(c->r[19], c->r[2])"},
    {"ENG", 0x800762A0u, "c->r[3] - 4u", "zone_here_place(c->r[29] + 48u, c->r[5] << 2)"},
    {"GAME", 0x800CBDF0u, "c->r[19] + c->r[2]", "zone_here_place(c->r[19], c->r[2])"},
    {"GAME", 0x800CC1B4u, "c->r[8] + c->r[3]", "zone_here_place(c->r[8], c->r[3])"},
    {"GAME", 0x800EB0ECu, "c->r[19] + c->r[2]", "zone_here_place(c->r[19], c->r[2])"},
    {"GAME", 0x800EB134u, "c->r[19] + c->r[17]", "zone_here_place(c->r[19], c->r[17])"},
    {"GAME", 0x800EB144u, "c->r[19] + c->r[17]", "zone_here_place(c->r[19], c->r[17])"},
    {"GAME", 0x800F331Cu, "c->r[19] + c->r[2]", "zone_here_place(c->r[19], c->r[2])"},
    {"GAME", 0x801029A8u, "c->r[22] + c->r[2]", "zone_here_place(c->r[22], c->r[2])"},
    // the units a sensor counted: the 13th was written over the zone's strength, the 14th over whether it was taken. The
    // record keeps them from its byte 92 on, which these two add by themselves
    {"GAME", 0x800ECBF4u, "c->r[16] + c->r[2]", "counted_unit_place(c->r[16], c->r[2]) - 92u"},
    {"GAME", 0x800EF088u, "c->r[16] + c->r[2]", "counted_unit_place(c->r[16], c->r[2]) - 92u"},
    // a level's script is loaded: which of its records are parts of others
    {"ENG", 0x800701CCu, "c->r[17] + 26u", "script_loaded(c->r[17]) + 26u"},
    // the units that a rule sends, anywhere and at a place: with no place for one more it is left out, and which
    // group each one joins (runtime/sent_units.cpp)
    {"GAME", 0x800EEC24u, "c->r[4] =", "if (sent_unit_left_out(mem_read16(c->r[19]))) goto L_800EEC8C; c->r[4] ="},
    {"GAME", 0x800EEC58u, "(u32)mem_read16((c->r[2] + 166u))", "sent_unit_group(c->r[17], c->r[18])"},
    {"GAME", 0x800EED98u, "c->r[4] =", "if (sent_unit_left_out(mem_read16(c->r[20]))) goto L_800EEE78; c->r[4] ="},
    {"GAME", 0x800EEDD4u, "(u32)mem_read16((c->r[2] + 166u))", "sent_unit_group(c->r[17], c->r[18])"},
    // the types of unit that get moves, listed on the stack with room for nine (runtime/sent_units.cpp)
    {"ENG", 0x800958C4u, "c->r[29] + 16u", "types_with_moves_list(c->r[29] + 16u)"},
