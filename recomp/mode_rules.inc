    // the engine of a match's rules (runtime/mode_rules.cpp): conditions and actions, sensors, rules, endings. The other
    // routines of the engine are called by these alone, so they need no hook.
    {"ENG", 0x80072528u, "if (rules_are_ours() || is_new_operation(c->r[4])) { mode_condition(c); return; }"},
    {"ENG", 0x80072788u, "if (rules_are_ours() || is_new_operation(c->r[4])) { mode_action(c); return; }"},
    {"GAME", 0x800EBEB0u, "if (rules_are_ours()) { mode_sensors(c); return; }"},
    {"GAME", 0x800EC2E0u, "if (rules_are_ours()) { mode_map_sensor(c); return; }"},
    {"GAME", 0x800EC4F4u, "if (rules_are_ours()) { mode_count_vehicles(c); return; }"},
    {"GAME", 0x800EC59Cu, "if (rules_are_ours()) { mode_count_items(c); return; }"},
    {"GAME", 0x800EC824u, "if (mem_read32(SCRIPT_HAS_PARTS)) { mode_zones_at(c); return; }"},
    {"GAME", 0x800EC964u, "if (rules_are_ours()) { mode_count_unit(c); return; }"},
    {"GAME", 0x800ECC2Cu, "if (rules_are_ours()) { mode_count_vehicle(c); return; }"},
    {"GAME", 0x800ECCACu, "if (rules_are_ours()) { mode_count_item(c); return; }"},
    // always the port's own: the game's goes through the units counted without looking at their numbers (mode_limits.inc)
    {"GAME", 0x800ECFB8u, "mode_team_alone(c); return;"},
    {"GAME", 0x800ED134u, "if (rules_are_ours()) { mode_zone_sensor(c); return; }"},
    {"GAME", 0x800ED5D8u, "if (rules_are_ours()) { mode_rules(c); return; }"},
    {"GAME", 0x800EE834u, "if (rules_are_ours()) { mode_run_rule(c); return; }"},
    {"GAME", 0x800EF4F8u, "if (rules_are_ours()) { mode_switch_objects(c); return; }"},
    {"GAME", 0x800EF848u, "if (rules_are_ours()) { mode_turn_objects(c); return; }"},
    {"GAME", 0x800F0038u, "if (rules_are_ours()) { mode_endings(c); return; }"},
    {"GAME", 0x800F09E0u, "if (rules_are_ours()) { mode_ending(c); return; }"},
    // the units a match's rules send need their models, as those the level places (sent_units.cpp)
    {"GAME", 0x800E3EE4u, "sent_units_models();"},
    // a turn of the match, which the rules are a part of (runtime/match_turn.cpp)
    {"ENG", 0x800A512Cu, "if (ours(OURS_RULES)) { match_turn(c); return; }"},
