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
    // what a level says of the ways on its map (runtime/level_ways.cpp). ENG 800821A4 and 80082D08 are parts of these that nothing
    // else calls. ENG 80082140 and 80082180 the compiler made, for the start of the program; 80083100 nothing calls
#define RULES(module, address, mine) {module, address, "if (ours_run(c, OURS_RULES, " #address ", " #mine ")) return;"}
    RULES("ENG", 0x80081DDCu, level_outlines_read),
    RULES("ENG", 0x80081ED0u, level_rounds_read),
    RULES("ENG", 0x80081F60u, level_lands_read),
    RULES("ENG", 0x80082054u, level_round_numbered),
    RULES("ENG", 0x80082088u, level_round_nearest),
    RULES("ENG", 0x800826CCu, level_land_crossed),
    RULES("ENG", 0x80082AB4u, level_tunnels_read),
    RULES("ENG", 0x80082B88u, level_tunnel_at),
    RULES("ENG", 0x80082C28u, level_tunnel_between),
    RULES("ENG", 0x80082FB8u, level_tunnel_mouth),
    RULES("ENG", 0x800830C4u, level_tunnel_middle),
    // the levels' common file (runtime/level_start.cpp)
    RULES("ENG", 0x80083304u, level_common_read),
    RULES("ENG", 0x800834BCu, level_minds_read),
    RULES("ENG", 0x800835C0u, level_powerups_read),
    RULES("ENG", 0x8008364Cu, level_worn_models_read),
    // the power-ups that come by themselves (runtime/timed_powerups.cpp). ENG 80083798, 80083818 and 800838BC are parts of these
    RULES("ENG", 0x80083C14u, timed_powerups_begin),
    RULES("ENG", 0x8008397Cu, timed_powerups_read),
    RULES("ENG", 0x80083C40u, timed_powerups_step),
    // the special crates, one of them the ball of Bomb Ball (runtime/special_crates.cpp). GAME 800EB08C, 800EB188, 800EB3A0 and
    // 800EB544 are parts of the step
    RULES("GAME", 0x800EA678u, special_crate_record),
    RULES("GAME", 0x800EA6ACu, special_crate_begin),
    RULES("GAME", 0x800EA7A0u, special_crate_end),
    RULES("GAME", 0x800EA830u, special_crates_begin),
    RULES("GAME", 0x800EA898u, special_crates_wait),
    RULES("GAME", 0x800EA8A8u, special_crate_first),
    RULES("GAME", 0x800EA940u, special_crate_take),
    RULES("GAME", 0x800EA980u, special_crate_free),
    RULES("GAME", 0x800EA9A8u, special_crate_put),
    RULES("GAME", 0x800EAEA8u, special_crate_step),
    RULES("GAME", 0x800EB270u, special_crate_time),
    RULES("GAME", 0x800EB2ACu, special_crate_team),
    RULES("GAME", 0x800EB2B8u, special_crate_throw),
    RULES("GAME", 0x800EB2E4u, special_crate_set_holder),
    RULES("GAME", 0x800EB754u, special_crate_tell_minds),
#undef RULES
