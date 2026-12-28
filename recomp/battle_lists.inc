    // Lists with more places on a custom level or with the extended limits (runtime/battle_lists.cpp).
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
    // --- the crates: how many, where they are, and with how many on the map no more come
    {"GAME", 0x800E44B0u, "0x2Du", "crate_places()"},   // also in runtime/crates_setup.cpp, crate_list_begin
    {"GAME", 0x800D5F88u, "c->r[2] + 24660u", "crates_at()"},
    {"GAME", 0x800E477Cu, "c->r[4] + 24660u", "crates_at()"},   // also in runtime/crates_step.cpp, crate_at
    {"GAME", 0x800E4808u, "c->r[2] + 24660u", "crates_at()"},   // also in runtime/crates_step.cpp, crate_at
    {"GAME", 0x800E4948u, "c->r[2] + 24660u", "crates_at()"},   // also in runtime/crates_step.cpp, crate_at
    {"GAME", 0x800E4CDCu, "c->r[2] + 24660u", "crates_at()"},   // also in runtime/crates_step.cpp, crate_at
    {"GAME", 0x800E4F30u, "c->r[2] + 24660u", "crates_at()"},
    {"GAME", 0x800E475Cu, "0x2Du", "crates_most()"},   // also in runtime/crates_step.cpp, take_place
    {"GAME", 0x800E4A10u, "0x2Du", "crates_most()"},   // also in runtime/crates_step.cpp, step_of_the_sky
    {"GAME", 0x800E4A84u, "0x2Du", "crates_most()"},   // also in runtime/crates_step.cpp, step_of_the_sky
    {"GAME", 0x800EF2E0u, "0x2Du", "crates_most()"},
    {"ENG", 0x80070DD4u, "0x28u", "crates_dropped_most()"},
    {"ENG", 0x80091ED0u, "0x28u", "crates_dropped_most()"},
    {"GAME", 0x800E51A0u, "0x28u", "crates_dropped_most()"},   // also in runtime/crates_step.cpp, crate_over_pad
    {"GAME", 0x800E8D84u, "0x28u", "crates_dropped_most()"},   // also in runtime/crates_open.cpp, one_more_crate
    {"GAME", 0x800E9F20u, "0x28u", "crates_dropped_most()"},
    // --- vehicles, the guns mounted on them, shots, things on the ground and effects: more of each with the extended limits
    // how many places each list gets, and the memory for them
    {"GAME", 0x800F2310u, "0x12u", "vehicle_places()"},
    {"GAME", 0x800F23C8u, "c->r[4] + c->r[2]", "c->r[2] * (vehicle_places() / 2u)"},   // the next line doubles it
    {"GAME", 0x80102FE8u, "0x1Cu", "gun_places()"},
    {"GAME", 0x80103000u, "0x1CE8u", "gun_places() * 264u + 8u"},
    {"GAME", 0x8010302Cu, "0x1Cu", "gun_places()"},
    {"GAME", 0x80103034u, "0x1Bu", "gun_places() - 1u"},
    {"GAME", 0x80106D98u, "0x46u", "shot_places()"},
    {"GAME", 0x80106DB0u, "0x4090u", "shot_places() * 236u + 8u"},
    {"GAME", 0x80106DE4u, "0x46u", "shot_places()"},
    {"GAME", 0x80106DECu, "0x45u", "shot_places() - 1u"},
    {"ENG", 0x800729C4u, "0x30u", "item_places()"},
    {"ENG", 0x800841F0u, "0x78u", "effect_places()"},
    {"ENG", 0x8008428Cu, "c->r[4] - c->r[2]", "c->r[2] * (effect_places() / 8u)"},   // the next line multiplies it by 8
    {"ENG", 0x80084200u, "0x32u", "small_effect_places()"},
    // where the two lists at a fixed address are
    {"ENG", 0x80072AF8u, "c->r[2] + 22668u", "items_at()"},
    {"ENG", 0x80072BE4u, "c->r[4] + 22668u", "items_at()"},
    {"ENG", 0x80072C50u, "c->r[2] + 22668u", "items_at()"},
    {"ENG", 0x80072D88u, "c->r[2] + 22668u", "items_at()"},
    {"GAME", 0x800EC5D8u, "c->r[2] + 22668u", "items_at()"},
    {"TUTO", 0x8011B564u, "c->r[2] + 22668u", "items_at()"},
    {"ENG", 0x8008441Cu, "c->r[4] - 15736u", "small_effects_at()"},
    {"ENG", 0x80084638u, "c->r[2] - 15736u", "small_effects_at()"},
    {"ENG", 0x800847FCu, "c->r[2] - 15736u", "small_effects_at()"},
    // full: no more of them
    {"ENG", 0x800736D4u, "0x12u", "vehicles_most()"},
    {"GAME", 0x800F2780u, "0x12u", "vehicles_most()"},
    {"ENG", 0x800736ECu, "0x1Cu", "guns_most()"},
    {"ENG", 0x80072A08u, "0x30u", "items_most()"},
    {"ENG", 0x80072BC4u, "0x30u", "items_most()"},
    {"ENG", 0x8008432Cu, "0x78u", "effects_most()"},
    {"ENG", 0x800843FCu, "0x32u", "small_effects_most()"},
    {"ENG", 0x8005D14Cu, "0x46u", "shots_most()"},
    {"ENG", 0x80062934u, "0x46u", "shots_most()"},
    {"ENG", 0x8006296Cu, "0x46u", "shots_most()"},
    {"ENG", 0x800629A4u, "0x46u", "shots_most()"},
    {"ENG", 0x800629DCu, "0x46u", "shots_most()"},
    {"ENG", 0x800647C8u, "0x46u", "shots_most()"},
    // ours of these, from here to ENG 8006C2A0: throw_blow, runtime/unit_strike.cpp
    {"ENG", 0x80065BA8u, "0x46u", "shots_most()"},
    {"ENG", 0x800691C4u, "0x46u", "shots_most()"},
    {"ENG", 0x800695ACu, "0x46u", "shots_most()"},
    {"ENG", 0x80069608u, "0x46u", "shots_most()"},
    {"ENG", 0x8006966Cu, "0x46u", "shots_most()"},
    {"ENG", 0x800696D8u, "0x46u", "shots_most()"},
    {"ENG", 0x8006973Cu, "0x46u", "shots_most()"},
    {"ENG", 0x80069AB0u, "0x46u", "shots_most()"},
    {"ENG", 0x80069B14u, "0x46u", "shots_most()"},
    {"ENG", 0x80069C84u, "0x46u", "shots_most()"},
    {"ENG", 0x80069CE8u, "0x46u", "shots_most()"},
    {"ENG", 0x8006A0B4u, "0x46u", "shots_most()"},
    {"ENG", 0x8006A118u, "0x46u", "shots_most()"},
    {"ENG", 0x8006C23Cu, "0x46u", "shots_most()"},
    {"ENG", 0x8006C2A0u, "0x46u", "shots_most()"},
    {"GAME", 0x80106E4Cu, "0x46u", "shots_most()"},
    {"GAME", 0x80106ED0u, "0x46u", "shots_most()"},
    {"GAME", 0x80108330u, "0x46u", "shots_most()"},
    {"GAME", 0x8010CA88u, "0x46u", "shots_most()"},
    {"GAME", 0x8010CE14u, "0x46u", "shots_most()"},
    {"GAME", 0x8010CE44u, "0x46u", "shots_most()"},
    // --- the memory for the drawing commands of a picture
    {"ENG", 0x800A45C4u, "c->r[4] | 0x38C0u", "picture_bytes(c->r[4] | 0x38C0u)"},
    // --- what a body touches: four routines list it on their caller's stack, and stop when its room is used up
    {"ENG", 0x8006CCACu, "c->r[19] << 2;", "c->r[19] << 2; if (c->r[19] >= TOUCHES_MOST) goto L_8006CD00;"},
    {"ENG", 0x8006CFECu, "c->r[20] << 2;", "c->r[20] << 2; if (c->r[20] >= TOUCHES_MOST) goto L_8006D1E8;"},
    {"ENG", 0x8006D198u, "c->r[20] << 2;", "c->r[20] << 2; if (c->r[20] >= TOUCHES_MOST) goto L_8006D1E8;"},
    {"ENG", 0x8006D4C0u, "c->r[21] << 2;", "c->r[21] << 2; if (c->r[21] >= TOUCHES_MOST) goto L_8006DA78;"},
    {"ENG", 0x8006D670u, "c->r[21] << 2;", "c->r[21] << 2; if (c->r[21] >= TOUCHES_MOST) goto L_8006DA78;"},
    {"ENG", 0x8006D844u, "c->r[21] << 2;", "c->r[21] << 2; if (c->r[21] >= TOUCHES_MOST) goto L_8006DA78;"},
    {"ENG", 0x8006DA0Cu, "c->r[21] << 2;", "c->r[21] << 2; if (c->r[21] >= TOUCHES_MOST) goto L_8006DA78;"},
    {"ENG", 0x8006DB68u, nullptr, "if (c->r[18] >= TOUCHES_MOST) goto L_8006DB88;"},
