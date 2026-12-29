    // battle_steps.inc - the rewrite's battle family: what a battle holds is made ready, and the round of it all once a step
    // (game/battle/match/battle_steps.cpp, battle_items.cpp, battle_toy_out.cpp, battle_ball.cpp, placed_tank.cpp; rec.h, "the rewrite"). Part of k_entry_hooks (region_pal.inc). With the family off the game's own code runs.
    {"ENG", 0x800722A4u, "if (ours_run(c, OURS_BATTLE, 0x800722A4u, battle_last_meeting)) return;"},
    {"ENG", 0x80073640u, "if (ours_run(c, OURS_BATTLE, 0x80073640u, battle_toy_out)) return;"},
    {"ENG", 0x800A4568u, "if (ours_run(c, OURS_BATTLE, 0x800A4568u, battle_load)) return;"},
    {"ENG", 0x800A69D0u, "if (ours_run(c, OURS_BATTLE, 0x800A69D0u, battle_make_ready)) return;"},
    {"ENG", 0x800A6A8Cu, "if (ours_run(c, OURS_BATTLE, 0x800A6A8Cu, battle_step)) return;"},
    {"ENG", 0x800A8780u, "if (ours_run(c, OURS_BATTLE, 0x800A8780u, battle_place_vehicles)) return;"},
    {"GAME", 0x800EAA9Cu, "if (ours_run(c, OURS_BATTLE, 0x800EAA9Cu, battle_ball_step)) return;"},
    {"GAME", 0x800ECD10u, "if (ours_run(c, OURS_BATTLE, 0x800ECD10u, battle_ball_in_goal)) return;"},
    {"SYS", 0x8004054Cu, "if (ours_run(c, OURS_BATTLE, 0x8004054Cu, battle_shuffle)) return;"},
    {"SYS", 0x800406ACu, "if (ours_run(c, OURS_BATTLE, 0x800406ACu, battle_chatter)) return;"},
#define BATTLE(address, mine) {"ENG", address, "if (ours_run(c, OURS_BATTLE, " #address ", " #mine ")) return;"}
    // the items (game/battle/items/battle_items.cpp). ENG 80072B84, 80072BAC, 80073528, 800734E0, 800733D8, 80073558, 8007359C, 80073D08 and
    // 80073FBC are parts of these; 800734BC is for the program's end, which never comes
    BATTLE(0x80071650u, items::lay_down_the_levels),
    BATTLE(0x800729B0u, items::lay_out_list),
    BATTLE(0x800729E0u, items::put),
    BATTLE(0x80072AC4u, items::step_all),
    BATTLE(0x80072C18u, items::nearest_between),
    BATTLE(0x80072D5Cu, items::nearest_of_sorts),
    BATTLE(0x800731E8u, battle_hidden_toys_out),
    BATTLE(0x80073498u, items::prepare),
    BATTLE(0x800735E4u, items::end),
    BATTLE(0x80073BDCu, items::hit),
    // the text in the middle of the screen (game/battle/match/battle_steps.cpp)
    BATTLE(0x800A71DCu, message_begin),
    BATTLE(0x800B0E0Cu, message_step),
    // the pictures and models of a battle (battle_pictures.cpp, battle_models.cpp), and its players and first units (battle_load.cpp)
    BATTLE(0x800A35ECu, battle_files::read_pictures),
    BATTLE(0x800A401Cu, battle_files::read_models),
    BATTLE(0x800A4CECu, battle_people),
    // the words and the pause menu (game/battle/match/battle_load.cpp)
    BATTLE(0x800AE10Cu, words_make_ready),
    // what the levels' settings say of the map (game/battle/map/level_layout.cpp)
    BATTLE(0x800702F4u, level_lay_out),
    BATTLE(0x8007057Cu, crate_zone_rows_read),
    BATTLE(0x800713B4u, level_hidden_toys_read),
    BATTLE(0x800717A0u, level_places_choose),
    BATTLE(0x80097090u, level_backdrop_begin),    // ENG 80096FC0 is a part of it
    // what an item on the ground answers (game/battle/items/battle_items.cpp)
    BATTLE(0x80073548u, items::tell_kind),
    BATTLE(0x80073550u, items::tell_sort),
    BATTLE(0x80073FDCu, items::tell_warmth_kept),
#undef BATTLE
