    // units.inc - the rewrite's units family: how a unit on foot moves (runtime/units.cpp; rec.h, "the rewrite"). Part
    // of k_entry_hooks (region_pal.inc). With the family off the game's own code runs.
    {"ENG", 0x800546F8u, "if (ours(OURS_UNITS) && unit_carries(c)) return;"},
    {"ENG", 0x80054704u, "if (ours(OURS_UNITS) && unit_top_speed(c)) return;"},
    {"ENG", 0x800574C4u, "if (ours(OURS_UNITS) && unit_footing_on_ground(c)) return;"},
    {"ENG", 0x800575D8u, "if (ours(OURS_UNITS) && unit_footing_in_air(c)) return;"},
    {"ENG", 0x8005AD74u, "if (ours(OURS_UNITS) && unit_steer(c)) return;"},
    {"ENG", 0x8005AEC0u, "if (ours(OURS_UNITS) && unit_sidestep(c)) return;"},
    {"ENG", 0x8005AFACu, "if (ours(OURS_UNITS) && unit_no_push(c)) return;"},
    {"ENG", 0x8005AFB4u, "if (ours(OURS_UNITS) && unit_jump(c)) return;"},
    {"ENG", 0x8005B074u, "if (ours(OURS_UNITS) && unit_swing_kept(c)) return;"},
    {"ENG", 0x8005B088u, "if (ours(OURS_UNITS) && unit_type_push(c)) return;"},
