    // the engine of a match's rules (runtime/mode_rules.cpp): conditions and actions, sensors, rules, endings. The other
    // routines of the engine are called by these alone, so they need no hook.
    {"ENG", 0x80072528u, "if (ours(OURS_RULES)) { mode_condition(c); return; }"},
    {"ENG", 0x80072788u, "if (ours(OURS_RULES)) { mode_action(c); return; }"},
    {"GAME", 0x800EBEB0u, "if (ours(OURS_RULES)) { mode_sensors(c); return; }"},
    {"GAME", 0x800EC2E0u, "if (ours(OURS_RULES)) { mode_map_sensor(c); return; }"},
    {"GAME", 0x800EC4F4u, "if (ours(OURS_RULES)) { mode_count_vehicles(c); return; }"},
    {"GAME", 0x800EC59Cu, "if (ours(OURS_RULES)) { mode_count_items(c); return; }"},
    {"GAME", 0x800EC964u, "if (ours(OURS_RULES)) { mode_count_unit(c); return; }"},
    {"GAME", 0x800ECC2Cu, "if (ours(OURS_RULES)) { mode_count_vehicle(c); return; }"},
    {"GAME", 0x800ECCACu, "if (ours(OURS_RULES)) { mode_count_item(c); return; }"},
    // always the port's own: the game's goes through the units counted without looking at their numbers (mode_limits.inc)
    {"GAME", 0x800ECFB8u, "mode_team_alone(c); return;"},
    {"GAME", 0x800ED134u, "if (ours(OURS_RULES)) { mode_zone_sensor(c); return; }"},
    {"GAME", 0x800ED5D8u, "if (ours(OURS_RULES)) { mode_rules(c); return; }"},
    {"GAME", 0x800EE834u, "if (ours(OURS_RULES)) { mode_run_rule(c); return; }"},
    {"GAME", 0x800F0038u, "if (ours(OURS_RULES)) { mode_endings(c); return; }"},
    {"GAME", 0x800F09E0u, "if (ours(OURS_RULES)) { mode_ending(c); return; }"},
