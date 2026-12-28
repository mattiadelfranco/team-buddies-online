    // models.inc - the rewrite, family OURS_MODELS: the models, the moves and the animations of the ground that a battle reads from
    // the disc (game/battle/models/models_*.cpp, game/battle/map/ground_animations.cpp). Part of k_entry_hooks (region_pal.inc). Not here: the routines
    // that only find the pictures of what the original drawing shows (ENG 8009AFB0, 80096D48, 8009F6B4, 80094DEC), the
    // colours of its sky (ENG 80097090), and what runs only as the program ends (ENG 80096778, 80096D24).
#define MODELS_IN(space, address, mine) {"ENG", address, "if (ours_run(c, OURS_MODELS, " #address ", " #space "::" #mine ")) return;"}
#define MODELS(address, mine) MODELS_IN(models, address, mine)
    // the lists of clips and gaits (models_clips.cpp)
    MODELS(0x80096754u, forget_lists),
    MODELS(0x800960B4u, lay_out_lists),
    MODELS(0x800960ECu, make_room),
    MODELS(0x800961D4u, new_clip),
    MODELS(0x8009623Cu, new_gait),
    MODELS(0x80096284u, free_gait),
    // the moves (models_moves.cpp). ENG 80095848, 80095C74, 80095D64 and 80096018 are parts of the first
    MODELS(0x800958A4u, read_moves),
    MODELS(0x800962ACu, finish_moves),
    MODELS(0x80096638u, show_order),
    // the models (models_meshes.cpp). ENG 8009EE88 and 8009EC78 are parts of the first
    MODELS(0x8009EA9Cu, read_model),
    MODELS(0x8009F4ECu, set_picture_place),
    // the animations of the ground (ground_animations.cpp)
    MODELS_IN(terrain, 0x80096D00u, forget_animations),
    MODELS_IN(terrain, 0x80096C94u, lay_out_animations),
    MODELS_IN(terrain, 0x80096BE8u, make_room_for_animations),
    MODELS_IN(terrain, 0x80096AC8u, new_animation),
    MODELS_IN(terrain, 0x8009679Cu, empty_animation),
    MODELS_IN(terrain, 0x800967D4u, read_animation),
    MODELS_IN(terrain, 0x800969E8u, start_animation),
#undef MODELS
#undef MODELS_IN
