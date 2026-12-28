    // Lists the game fills without looking whether they are full: more places on a custom level (runtime/battle_lists.cpp).
    // --- a unit's pose (figure): how many, and where they are in the one routine that gives one
    {"ENG", 0x800ADF80u, "0x2Cu", "figure_places()"},
    {"ENG", 0x800ADFB4u, "c->r[4] + 2692u", "figures_at()"},
    {"ENG", 0x800AE044u, "c->r[24] + 2692u", "figures_at()"},
    // --- the placed animals, and the placed units that wait to come back
    {"GAME", 0x800E3434u, "0x8u", "animal_places()"},
    {"GAME", 0x800E3510u, "0x7u", "animals_now() - 1u"},   // a colour table (CLUT) for each
    {"ENG", 0x8008BBD0u, "c->r[2] - 6364u", "animals_at()"},
    {"ENG", 0x8008C374u, "c->r[2] - 6364u", "animals_at()"},
    {"GAME", 0x800E3518u, "c->r[2] - 6364u", "animals_at()"},
    {"GAME", 0x800E36C4u, "c->r[3] - 6364u", "animals_at()"},
    {"GAME", 0x800E3954u, "c->r[2] - 6364u", "animals_at()"},
    {"GAME", 0x800E3C0Cu, "c->r[2] - 6364u", "animals_at()"},
    {"GAME", 0x800E3E3Cu, "c->r[2] - 6364u", "animals_at()"},
    {"GAME", 0x800E3444u, "0x11u", "unit_return_places()"},
    {"GAME", 0x800E3754u, "c->r[3] + 24364u", "unit_returns_at()"},
    {"GAME", 0x800E3D18u, "c->r[2] + 24364u", "unit_returns_at()"},
    // --- who watches what: the heads (8 bytes) and the links (20)
    {"ENG", 0x80074E94u, "c->r[5] - 23980u", "link_heads_at()"},
    {"ENG", 0x80074F58u, "c->r[5] - 23980u", "link_heads_at()"},
    {"ENG", 0x800750F4u, "c->r[3] - 23980u", "link_heads_at()"},
    {"ENG", 0x80075124u, "c->r[3] - 23980u", "link_heads_at()"},
    {"ENG", 0x800751F4u, "c->r[4] + 31956u", "links_at()"},
    {"ENG", 0x80075250u, "c->r[19] + 31956u", "links_at()"},
    {"ENG", 0x80075454u, "c->r[2] + 31956u", "links_at()"},
    {"ENG", 0x80075518u, "c->r[2] + 31956u", "links_at()"},
    // --- what the units' minds have in hand: how many, and the bytes of them all
    {"GAME", 0x800CECA8u, "0x3C0u", "mind_places()"},
    {"GAME", 0x800CED18u, "c->r[4] << 6", "mind_bytes(c->r[4] / 15u)"},
    // --- a group of placed units with more than the six its list holds
    {"ENG", 0x80078D50u, "c->r[4] = c->r[16] + 80u;", "if (group_full(c->r[16])) goto L_80078D64; c->r[4] = c->r[16] + 80u;"},
    {"ENG", 0x80078DECu, "c->r[2] = mem_read32((c->r[16] + 4u));", "c->r[2] = group_count(c->r[18]);"},
