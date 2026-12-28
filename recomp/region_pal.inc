// region_pal.inc - the recompiler's patch tables for SCES-02986: the addresses of the code they change and the immediates they
// look for are this disc's. First made from the USA build's tables by matching the two builds' functions, now edited by
// hand (recomp --dis shows the code). Lines marked CHECK were not confirmed instruction by instruction.

// Runtime hooks called when a game function returns (declared in runtime/rec.h), for port options that change
// what the game computes. ENG 800AAA14 builds the view frustum's planes; the widescreen hack opens the side ones.
static const RetHook k_return_hooks[] = {
    {"ENG", 0x800ACF08u, "rt_hook_frustum_planes"},
    {"ENG", 0x80055600u, "mouse_aim_unit_end"},   // a unit's update (battle_mouse.cpp)
    // the HD look: a view, a part of a model, what lies beyond the rim (hd_source.cpp); the HUD, the words and the marks the
    // port draws (hd_words.cpp, hd_over.cpp). A routine has one hook: hd_all_* run the ends of both
    {"ENG", 0x800A59B8u, "hd_all_view_end"},
    {"ENG", 0x80096D90u, "hd_src_part_end"},
    {"ENG", 0x8009B0F0u, "hd_src_part_end"},
    {"ENG", 0x8009B988u, "hd_src_part_end"},
    {"ENG", 0x800AA5D0u, "hd_src_far_end"},
    {"ENG", 0x80097458u, "hd_src_far_end"},
    {"ENG", 0x8009725Cu, "hd_src_far_end"},
    {"ENG", 0x800891CCu, "hd_src_rim_wave_end"},
    {"ENG", 0x8008CC70u, "hd_over_say_end"},
    {"ROT", 0x800C6964u, "hd_fx_chosen_end"},
    {"ENG", 0x8008E858u, "hd_all_puff_end"},
    {"ENG", 0x8009F798u, "hd_all_sight_end"},
    {"ENG", 0x80094E9Cu, "hd_over_bar_end"},
    // and the effects (hd_effect.cpp): sprite, ring, wave, beam, what flies
    {"GAME", 0x801044B4u, "weapon_set_weapon_end"},
    {"ENG", 0x800742E8u, "weapon_set_names_end"},   // the toys' names: a weapon set's   // a weapon made for a battle: the marks a weapon set gives it
    {"ENG", 0x800A2EF0u, "hd_word_screen_end"},
    {"TUTO", 0x8011C468u, "hd_word_screen_end"},
    {"ENG", 0x800B04D0u, "hd_word_box_end"},
    {"ENG", 0x80097690u, "hd_word_world_end"},
    {"ENG", 0x80097720u, "hd_word_world_end"},
    {"ENG", 0x8008F188u, "hd_fx_sprite_end"},
    {"ENG", 0x80088398u, "hd_fx_ring_end"},
    {"ENG", 0x800889C4u, "hd_fx_wave_end"},
    {"ENG", 0x800892E0u, "hd_fx_beam_end"},
    {"ENG", 0x8009A620u, "hd_fx_shots_end"},
    {"ENG", 0x8008A570u, "hd_fx_piece_end"},
    {"ENG", 0x8009A238u, "hd_fx_piece_end"},
    {"ENG", 0x8009A820u, "hd_fx_piece_end"},
};

// More than four players (runtime/six.cpp, switch g_six). The game's tables hold four, so its code is patched
// here: with g_six off every patched statement computes what the game's own code does (offline: also the two
// bases_online lines, which act only online and on custom levels with fixed starts).
// A patch changes the C emitted for one instruction: `from` (once in it) becomes `to`; without `from`, `to` runs
// after the instruction.
static Patch k_patches[] = {
    // the HD trial: a square of the ground written, the loops over each kind of object (hd_source.cpp)
    {"ENG", 0x800B1F30u, nullptr, "hd_src_square(c->r[6], c->r[7]);"},
    {"ENG", 0x800991B8u, nullptr, "hd_src_object(c->r[17]);"},
    {"ENG", 0x800997D0u, nullptr, "hd_src_object(c->r[17]);"},
    {"ENG", 0x80099B74u, nullptr, "hd_src_object(c->r[16]); hd_fx_item(c->r[16]);"},
    {"ENG", 0x80099ED4u, nullptr, "hd_fx_item_end();"},
    {"ENG", 0x80099F48u, nullptr, "hd_src_object(c->r[16]);"},
    {"ENG", 0x8009A654u, nullptr, "hd_src_object(c->r[16]);"},
    {"ENG", 0x8009AB4Cu, nullptr, "hd_src_object(c->r[16]);"},
    // the pause menu's secret word that fulfils the goals gives points to the first team, which the port keeps elsewhere
    {"ENG", 0x800AE3BCu, nullptr, "c->r[4] = team_first();"},
    // neutral teams start at 6 instead of 4
    {"ENG", 0x8006F634u, "+ 4u", "+ (g_six ? 6u : 4u)"},
    {"ENG", 0x8006F7BCu, "+ 4u", "+ (g_six ? 6u : 4u)"},
    {"ENG", 0x8006FA40u, "+ 4u", "+ (g_six ? 6u : 4u)"},
    {"ENG", 0x8006FA80u, "+ 4u", "+ (g_six ? 6u : 4u)"},
    {"ENG", 0x8006F7E8u, "- 11044u", "- (g_six ? 10588u : 11044u)"},
    {"ENG", 0x8006F874u, "- 11044u", "- (g_six ? 10588u : 11044u)"},
    {"ENG", 0x8006F7ECu, "- 912u", "- (g_six ? 1368u : 912u)"},
    // CAPTURE: two neutral groups (six.cpp six_groups): the count the teams are set up with, the loop over the groups,
    // the units of the level kept (groups below this number), and the other kinds' entries of the groups left out
    {"ENG", 0x8006F62Cu, "(u32)mem_read16(c->r[22])", "(g_six ? six_groups(mem_read16(c->r[22])) : (u32)mem_read16(c->r[22]))"},
    {"ENG", 0x8006F844u, "(u32)mem_read16(c->r[22])", "(g_six ? six_groups(mem_read16(c->r[22])) : (u32)mem_read16(c->r[22]))"},
    {"ENG", 0x8006F8D4u, "mem_read32((c->r[2] - 6124u))", "(g_six ? six_groups(mem_read32((c->r[2] - 6124u))) : mem_read32((c->r[2] - 6124u)))"},
    {"ENG", 0x8006FA2Cu, nullptr, "if (g_six && six_dropped(mem_read8(c->r[17] + 2u))) goto L_8006FA88;"},
    // and the zones of the groups: the team a unit is checked with (s2, team +52), as with four players
    {"GAME", 0x800EC9BCu, nullptr, "if (g_six) c->r[18] = six_zone_team(c->r[18]);"},
    // BATTLE SELECT's list of maps is in: online with 3-6 players Battle Hill too (six.cpp)
    {"MNU", 0x800CE5D8u, nullptr, "six_menu_maps(); maps_table();"},
    {"SYS", 0x8003D25Cu, nullptr, "cd_dat_load(c->r[16]);"},   // 8003C4E0 loads BUDDIES.DAT entry s0 (cdrom.cpp)
    // a weapon set's numbers (weapon_set.cpp): the record a weapon (a0, a1) or a shot (a0, a1, a2) is made from
    {"GAME", 0x801044B4u, nullptr, "weapon_set_weapon(c);"},
    {"GAME", 0x80107588u, nullptr, "weapon_set_shot(c);"},
    {"GAME", 0x8010BA54u, nullptr, "weapon_set_thrown(c);"},   // the number (v0) that says a weapon's shots are thrown
    // the number of the shot whose effect a shot has: as it flies (v1), where it leaves (a0), where it ends (v1)
    {"GAME", 0x8010BE04u, nullptr, "weapon_set_trail(c);"},
    {"ENG", 0x800859BCu, nullptr, "weapon_set_launch_effect(c);"},
    {"GAME", 0x8010C83Cu, nullptr, "weapon_set_end_effect(c);"},
    {"ENG", 0x80073FE4u, nullptr, "weapon_set_toys(c);"},   // TOYS.BIN (a0) with a weapon set's toys
    {"SYS", 0x8004033Cu, nullptr, "weapon_set_sound(c);"},   // the weapon (a3) whose sounds are played
    {"SYS", 0x8003F8A0u, "c->r[2] =", "weapon_set_sound_load(c); c->r[2] ="},   // and loaded for the battle (v1)
    // the map's bases and the teams' first units: copies with a base and a row for every team (also on Battle Hill
    // online with 3 or 4 teams: six_hill, set at the level's objects by six_hill_level)
    {"GAME", 0x800E5424u, nullptr, "if (g_six || six_hill()) six_bases(c);"},   // also in runtime/crates_setup.cpp, pads_of_level
    {"ENG", 0x8007113Cu, nullptr, "if (g_six) six_perm(c);"},
    // online, every battle: the order in which the teams get the bases (six.cpp: bases_online); 8006EC18 is on the way
    // of every battle type, 8006ED48 after the loop over the teams
    {"ENG", 0x80071144u, nullptr, "if (netplay_active() || pack_fixed_starts()) bases_online(c);"},
    {"ENG", 0x80071274u, nullptr, "if (netplay_active()) bases_online_end(c);"},
    // the ground's animation records: room for the pads of 6 added bases (4 records of 16 bytes each)
    {"ENG", 0x800A862Cu, nullptr, "if (g_six || six_hill()) c->r[4] = c->r[4] + 384u;"},
    // the level's objects: a house and a flag pole for every added base
    {"ENG", 0x800A80B4u, nullptr, "if (g_six || six_hill_level()) six_objects(c);"},
    {"ENG", 0x800A81ACu, "c->r[16] =", "if (g_six || six_hill()) six_record(c); c->r[16] ="},
    {"ENG", 0x800A82E8u, "c->r[4] =", "if (g_six || six_hill()) six_records_end(c); c->r[4] ="},
    {"ENG", 0x800A86F0u, nullptr, "if (g_six || six_hill()) six_ground();"},
    {"GAME", 0x800E56E0u, nullptr, "if (g_six || six_hill()) six_house(c);"},   // also in runtime/crates_setup.cpp, with_port_bases
    // the level's crate drop zones: one for every added base, where the map gives each of its own one
    {"GAME", 0x800E44F8u, nullptr, "if (g_six) c->r[18] = six_zones(c->r[2]);"},   // also in runtime/crates_setup.cpp, zones_begin
    // the count of player teams at a battle's start
    {"ENG", 0x800A49B8u, "0x2u", "(g_six ? 0x6u : 0x2u)"},
    {"ENG", 0x800A49D0u, "mem_write32(", "if (!g_six) mem_write32("},
    // loops over players, cameras, views and kill rows
    {"ENG", 0x8009F690u, "0x4u", "(g_six ? 0x6u : 0x4u)"},
    {"ENG", 0x800A0B5Cu, "0x3u", "(g_six ? 0x5u : 0x3u)"},
    {"ENG", 0x800A1C90u, "0x4u", "(g_six ? 0x6u : 0x4u)"},
    {"ENG", 0x800ACCD8u, "0x2Du", "(g_six ? 0x3Fu : 0x2Du)"},
    {"ENG", 0x800A7278u, "0x4u", "(g_six ? 0x6u : 0x4u)"},
    {"ENG", 0x8007A8F4u, "< 4)", "< (g_six ? 6 : 4))"},
    {"ENG", 0x8007A970u, "< 4)", "< (g_six ? 6 : 4))"},
    {"ENG", 0x8007AA6Cu, "< 4)", "< (g_six ? 6 : 4))"},
    {"ENG", 0x8007B348u, "< 4)", "< (g_six ? 6 : 4))"},
    // a kill row holds four victims: teams 5 and 6 as victims have a table of their own
    {"ENG", 0x8007A9A0u, "c->r[2] =", "if (g_six) six_kill(c); c->r[2] ="},
    {"ENG", 0x800A6738u, "(u32)mem_read16(c->r[17])", "(g_six ? six_kills(c) : (u32)mem_read16(c->r[17]))"},
    // the awards: the game's hold four teams, six.cpp's six
    {"ENG", 0x8007AB94u, "c->r[29] = c->r[29] - 224u;", "if (g_six) { six_awards(c->r[4]); return; } c->r[29] = c->r[29] - 224u;"},
    // pads
    {"SYS", 0x800417A4u, "c->r[2] =", "if (g_six) six_pads(); c->r[2] ="},
    // the options of a player (button layout, vibration, cameras): players 5 and 6 have their own copy
    {"SYS", 0x80043708u, "c->r[2] + 12u", "c->r[2] + 12u + (g_six ? six_options(c->r[4]) : 0u)"},
    {"SYS", 0x80043568u, nullptr, "if (g_six) six_options_init();"},
    {"SYS", 0x80043AA0u, "< 0x4u", "< (g_six ? 6u : 4u)"},
    {"SYS", 0x80043AB4u, "c->r[2] + c->r[5]", "c->r[2] + c->r[5] + (g_six ? six_options(c->r[5]) : 0u)"},
    {"SYS", 0x80043AC0u, nullptr, "if (g_six) six_camera_all(c->r[4]);"},
    // a battle's start puts every player's camera back to normal (ENG 800A1FD4 loop): players 5 and 6 too, or
    // they keep the results' end camera (letterbox, no HUD) for the whole next battle
    {"ENG", 0x800A46BCu, "(s32)c->r[17] < 4", "(s32)c->r[17] < (g_six ? 6 : 4)"},
    {"ENG", 0x800A008Cu, "c->r[3] + c->r[2]", "c->r[3] + c->r[2] + (g_six ? six_options(c->r[2] >> 2) : 0u)"},
    {"ENG", 0x800A0AC4u, "c->r[3] + c->r[2]", "c->r[3] + c->r[2] + (g_six ? six_options(c->r[2]) : 0u)"},
    {"ENG", 0x800A0B08u, "c->r[2] + c->r[3]", "c->r[2] + c->r[3] + (g_six ? six_options(c->r[3]) : 0u)"},
    {"ENG", 0x800AF3C4u, "c->r[30] + c->r[2]", "c->r[30] + c->r[2] + (g_six ? six_options(c->r[30]) : 0u)"},
    {"ENG", 0x800AF500u, "c->r[30] + c->r[2]", "c->r[30] + c->r[2] + (g_six ? six_options(c->r[30]) : 0u)"},
    {"ENG", 0x800AF534u, "c->r[2] + c->r[30]", "c->r[2] + c->r[30] + (g_six ? six_options(c->r[30]) : 0u)"},
    {"ENG", 0x800AF55Cu, "c->r[2] + c->r[30]", "c->r[2] + c->r[30] + (g_six ? six_options(c->r[30]) : 0u)"},
    {"ENG", 0x800AFCA4u, "c->r[30] << 2", "(c->r[30] << 2) + (g_six ? six_options(c->r[30]) : 0u)"},
    // the end of a battle and its set-up stop the motors of four pads
    {"GAME", 0x800F0C08u, nullptr, "if (g_six) six_motors_off();"},
    {"ENG", 0x800A4BECu, nullptr, "if (g_six) six_motors_off();"},
    // a crate with a buddy: the battle's most buddies a team, 4 in the game (six.cpp team_room); the places for units (below)
    // are shared by five or six teams
    {"ENG", 0x800738F0u, nullptr, "c->r[3] = team_room(c->r[17], mem_read32(c->r[2] + 84u));"},
    // the strength stars of a team whose buddy is hit: the game has them for four teams
    {"ENG", 0x8005B5A0u, nullptr, "c->r[2] = team_stars(mem_read16(c->r[4] + 52u), c->r[2]);"},
    // how many buddies a team has, as each of them weighs what to do: at 4 they want no more
    {"GAME", 0x800CA498u, nullptr, "c->r[5] = team_known(c->r[5]);"},
    // a team filled up (BOMB-BALL: 3 at the start and after a goal) gets its share of the 24 places at most, and no unit
    // comes out of an object (ENG 80064B18) when no place is left
    {"ENG", 0x80079F7Cu, "c->r[5] + 0u", "(g_six ? six_fill(c) : c->r[5] + 0u)"},
    {"ENG", 0x80067234u, nullptr, "if (g_six && six_full()) goto L_80067280;"},
    {"ENG", 0x80067270u, nullptr, "if (g_six && six_full()) goto L_80067280;"},
    // Four Fords, a 47th map (file 46) in BATTLE SELECT (runtime/cdrom.cpp: built at start from the disc): the map list
    // wraps after it for death match (the other types' lists end at 45 as before), and wherever the menu looks a map
    // up (its levels, whether it is open, its name) file 46 is Quarry's (file 6), death match only; picking it stores
    // file 6 and has Quarry's level read from the built one
    {"MNU", 0x800CB760u, "0x2Du", "extra_last_menu()"},
    {"MNU", 0x800CBDECu, "0x2Du", "extra_last_menu()"},
    {"MNU", 0x800CBE88u, "0x2Du", "extra_last_menu()"},
    {"MNU", 0x800CE680u, "0x2Du", "extra_last(c->r[5])"},   // 800CC158 / 800CC280: the next / previous map of type a1
    {"MNU", 0x800CE75Cu, "0x2Du", "extra_last(c->r[5])"},
    {"MNU", 0x800CE7ACu, "0x2Du", "extra_last(c->r[5])"},
    {"MNU", 0x800CE754u, "0x2Eu", "(extra_last(c->r[5]) + 1u)"},
    {"MNU", 0x800CE878u, "0x2Eu", "(extra_last(c->r[5]) + 1u)"},
    {"MNU", 0x800CE690u, "c->r[7] << 2", "extra_rec(c->r[7]) << 2"},
    {"MNU", 0x800CE7B4u, "c->r[7] << 2", "extra_rec(c->r[7]) << 2"},
    {"MNU", 0x800CE69Cu, "c->r[7] + c->r[17]", "extra_file(c->r[7]) + c->r[17]"},
    {"MNU", 0x800CE7C0u, "c->r[7] + c->r[17]", "extra_file(c->r[7]) + c->r[17]"},
    {"MNU", 0x800CE6E0u, "(u32)mem_read8((c->r[3] + 1u))", "extra_type(c->r[7], (u32)mem_read8((c->r[3] + 1u)))"},
    {"MNU", 0x800CE804u, "(u32)mem_read8((c->r[3] + 1u))", "extra_type(c->r[7], (u32)mem_read8((c->r[3] + 1u)))"},
    {"MNU", 0x800CE5F0u, "c->r[4] << 2", "extra_rec(c->r[4]) << 2"},
    {"MNU", 0x800CB938u, "(u32)mem_read16((c->r[30] + 6278u))", "extra_file((u32)mem_read16((c->r[30] + 6278u)))"},
    {"MNU", 0x800CB9E4u, "mem_write16(", "if (g_extra) extra_pick(c); mem_write16("},
    {"ENG", 0x800702FCu, "c->r[16] = c->r[5] + 0u;", "zones_levels(c); c->r[16] = c->r[5] + 0u;"},   // a custom level's crate zones
    // those drop as often as they are set to (crate_zones.cpp): the most crates of a stream, the ticks to the next. The port has
    // its own version of 800EA0F0 (crates_zones.cpp), which asks zone_wait too
    {"ENG", 0x80070668u, nullptr, "c->r[2] = zone_budget(c->r[2]);"},
    {"GAME", 0x800EA1E0u, nullptr, "c->r[2] = zone_wait(c->r[18], c->r[20], c->r[2]);"},
    // a computer's buddy against something too tall to hop over. The steps aside (count 30 on) were only for a thing that has
    // a box: at a tree, or at a house when its box comes first, it stood there, the count began again and it pushed for ever.
    // And with nothing pressed after them (54 to 65) the count never got to 66, where it gives the goal up: it does at 54
    {"GAME", 0x800D0640u, nullptr, "mem_write32(mem_read32(c->r[18] + 36u) + 44u, 30u);"},
    {"GAME", 0x800D06A8u, "c->r[16] < 0x42u", "c->r[16] < 0x36u"},
    {"GAME", 0x800D06CCu, "0u + 0u", "c->r[3] ? 0u : ai_gave_up(c->r[17])"},
    {"GAME", 0x800D386Cu, nullptr, "if (ai_detour(c->r[20], c->r[21], c->r[22], c->r[29] + 48u)) { c->r[16] = c->r[29] + 48u; c->r[17] = 0u; c->r[6] = c->r[22]; goto L_800D3938; }"},
    {"GAME", 0x800D3954u, nullptr, "if (!c->r[17]) { c->r[4] = c->r[19]; f_GAME_800D354C(c); c->r[5] = ai_passes(c->r[2]); }"},   // that one straight
    // the place a computer walks to along the end of the ground: the game never writes its height, and how long the walk
    // will take (800D490C) was reckoned with what other routines had left on the stack
    {"GAME", 0x800D3AACu, nullptr, "mem_write16(c->r[29] + 50u, 0u);"},
    // the count started again too when a buddy pressed against the thing slowed down so much that it no longer meant to walk
    {"GAME", 0x800D6F50u, "c->r[2] < c->r[16]", "c->r[2] < (c->r[16] < 40u && mem_read32(mem_read32(mem_read32(c->r[18]) + 36u) + 44u) >= 30u ? 40u : c->r[16])"},
    // nor did it count at all while the buddy slid down a slope it can't climb, or stepped aside and back at a house
    {"GAME", 0x800D6FDCu, "mem_write32((c->r[3] + 44u), 0u)", "mem_write32((c->r[3] + 44u), ai_walks(c->r[17], 0u))"},
    {"GAME", 0x800D6FC0u, nullptr, "c->r[3] = ai_walks(c->r[17], c->r[3]);"},
    // On its way to attack (113, 125) a buddy walks until its weapon reaches the goal (128; 210 after 130). The places to pass
    // on the way round something were given the same end: with a long weapon it was there before the first step, and it stood making
    // the same plan over and over. They are to be walked to, as on any other way (98, 122)
    {"GAME", 0x800D352Cu, "0x7Du", "98u"},
    {"GAME", 0x800D3E80u, nullptr, "c->r[5] = ai_passes(c->r[5]);"},
    {"GAME", 0x800D3F50u, nullptr, "c->r[5] = ai_passes(c->r[5]);"},
    // a custom level can have more things than the game has places for models (model_places.cpp)
    {"ENG", 0x800ADA58u, nullptr, "model_places();"},
    // nor for what others may watch: the lists laid out, then each use of the three tables that go with them
    {"ENG", 0x80074C60u, nullptr, "watched_places(); link_places(); ai_detour_reset();"},
    {"ENG", 0x80074CF0u, nullptr, "c->r[3] = watched_table(c->r[3]);"},
    {"ENG", 0x80074D9Cu, nullptr, "c->r[3] = watched_table(c->r[3]);"},
    {"ENG", 0x80074E3Cu, nullptr, "c->r[4] = watched_table(c->r[4]);"},
    {"ENG", 0x80074EB0u, nullptr, "c->r[3] = watched_table(c->r[3]);"},
    {"ENG", 0x80074F00u, nullptr, "c->r[4] = watched_table(c->r[4]);"},
    {"ENG", 0x80074F74u, nullptr, "c->r[3] = watched_table(c->r[3]);"},
    {"ENG", 0x80074FBCu, nullptr, "c->r[3] = watched_table(c->r[3]);"},
    {"ENG", 0x80075094u, nullptr, "c->r[3] = watched_table(c->r[3]);"},
    {"ENG", 0x800750C4u, nullptr, "c->r[20] = watched_table(c->r[20]);"},
    {"ENG", 0x80075364u, nullptr, "c->r[3] = watched_table(c->r[3]);"},
    {"ENG", 0x8007537Cu, nullptr, "c->r[3] = watched_table(c->r[3]);"},
    {"ENG", 0x800753E0u, nullptr, "c->r[3] = watched_table(c->r[3]);"},
    {"ENG", 0x800753F8u, nullptr, "c->r[3] = watched_table(c->r[3]);"},
    // the PND's placed vehicles: one that follows the toys is marked in the game's list, one the level names is put there (placed_tank.cpp)
    {"ENG", 0x800A83B0u, nullptr, "placed_vehicle(mem_read16(c->r[18] - 2u), c->r[5] + 6u, c->r[2]);"},
    // and one more than the vehicles and turrets a battle has room for (18, or 64: battle_lists.cpp) is left out: the game set it up at address 0
    // (GAME 800F2768 gives 0 when all are taken). The loader takes the 0 for a vehicle that is not there, but on map 30
    {"GAME", 0x800F244Cu, nullptr, "if (vehicles_full()) c->r[2] = 0u;"},
    {"ENG", 0x800A8920u, "mem_write16(", "if (c->r[7]) mem_write16("},
    // a hidden crate's toy, by its record (s1) in the PLD's block 8: a custom level's own (hidden_toys.cpp)
    {"ENG", 0x800716E4u, nullptr, "c->r[16] = hidden_toy_place(c->r[17], c->r[16]);"},
    {"ENG", 0x800716F8u, "c->r[4] = mem_read32(c->r[16]);", "c->r[4] = mem_read32(battle_toy(c->r[16]));"},
    {"ENG", 0x80071758u, "c->r[5] = mem_read32(c->r[16]);", "c->r[5] = mem_read32(battle_toy(c->r[16]));"},
    // a placed turret is of the team of the nearest base, but the game leaves out team 1's (t5: its record): one that fires
    // by itself beside player 1's base fired at player 1. On a custom level team 1's base counts as the others do, and a
    // record that names a base (its ninth field: 1 to 6) is of the team that starts there (placed_tank.cpp: placed_team); the
    // base waits over the rotation's 12 bits
    {"ENG", 0x800A8384u, nullptr, "if (pack_on()) mem_write16(c->r[5] + 4u, (u16)(c->r[3] | placed_base(mem_read16(c->r[18] + 16u)) << 12));"},
    {"ENG", 0x800A8838u, nullptr, "if (pack_on()) c->r[2] &= 0xFFFu;"},
    {"ENG", 0x800A8848u, nullptr, "if (pack_on()) c->r[13] = 0u;"},
    {"ENG", 0x800A8900u, nullptr, "if (pack_on()) c->r[4] = placed_team(mem_read16(c->r[16] + 4u) >> 12, c->r[4]);"},
    // a turret that fires by itself looks for the nearest buddy not of its own team (s5): on a custom level not of an ally's either
    {"GAME", 0x800FEDFCu, nullptr, "if (pack_on() && team_ally(c->r[21], c->r[2])) c->r[2] = c->r[21];"},
    // the gun of a vehicle with nobody in it goes back to its rest, at the speed of its weapon (a1), and each step sounds.
    // Vehicle 16, the car on skis, has no weapon there: a speed of 0, a rest never reached and the sound for ever, with
    // the gun still. No step, no sound
    {"GAME", 0x800F4B8Cu, nullptr, "if (!c->r[5]) goto L_800F4BC0;"},
    {"GAME", 0x800F4BB4u, nullptr, "if (!c->r[5]) goto L_800F4BC0;"},
    {"MNU", 0x800CC338u, nullptr, "if (g_extra) extra_label(c);"},
    {"EXE", 0x8001A234u, "mem_write16(", "if (g_extra) extra_off(); mem_write16("},
    {"SYS", 0x800432DCu, "mem_write16(", "if (g_extra) extra_off(); mem_write16("},
    {"MNU", 0x800C5B54u, "mem_write16(", "if (g_extra) extra_off(); mem_write16("},
    {"MNU", 0x800C73CCu, "mem_write16(", "if (g_extra) extra_off(); mem_write16("},
    {"MNU", 0x800CD900u, "mem_write16(", "if (g_extra) extra_off(); mem_write16("},
    {"ROT", 0x800C4BF0u, "mem_write16(", "if (g_extra) extra_off(); mem_write16("},
    {"ROT", 0x800C4C44u, "mem_write16(", "if (g_extra) extra_off(); mem_write16("},
    {"ROT", 0x800C4D20u, "mem_write16(", "if (g_extra) extra_off(); mem_write16("},
    {"ROT", 0x800CAD24u, "mem_write16(", "if (g_extra) extra_off(); mem_write16("},
    // the units (buddies and ghosts): the game has 16 places at 80110058 and no RAM after them, so with g_six they live
    // at SIX_UNITS (runtime/rec.h), 24 places: six teams of four. Every function that finds a unit from its place number
    // (unit = 80110058 + place * 932) gets the new address; the list gets 24 places, the units 8 more colour tables
    // (CLUTs), and the loops that make and unmake them at the start and end of the game run over 24.
    {"ENG", 0x8008BAF0u, "c->r[2] + 9452u", "(units_moved() ? units_at() : c->r[2] + 9452u)"},
    {"ENG", 0x8008C24Cu, "c->r[2] + 9452u", "(units_moved() ? units_at() : c->r[2] + 9452u)"},
    {"GAME", 0x800E3474u, "c->r[2] + 9452u", "(units_moved() ? units_at() : c->r[2] + 9452u)"},
    {"GAME", 0x800E3670u, "c->r[4] + 9452u", "(units_moved() ? units_at() : c->r[4] + 9452u)"},
    {"GAME", 0x800E3920u, "c->r[3] + 9452u", "(units_moved() ? units_at() : c->r[3] + 9452u)"},
    {"GAME", 0x800E39E4u, "c->r[2] + 9452u", "(units_moved() ? units_at() : c->r[2] + 9452u)"},
    {"GAME", 0x800E3DD8u, "c->r[3] + 9452u", "(units_moved() ? units_at() : c->r[3] + 9452u)"},
    {"GAME", 0x800E40BCu, "c->r[2] + 9452u", "(units_moved() ? units_at() : c->r[2] + 9452u)"},
    {"GAME", 0x800E42E0u, "c->r[2] + 9452u", "(units_moved() ? units_at() : c->r[2] + 9452u)"},
    {"GAME", 0x800E4334u, "c->r[2] + 9452u", "(units_moved() ? units_at() : c->r[2] + 9452u)"},
    {"TUTO", 0x8011C340u, "c->r[2] + 9452u", "(units_moved() ? units_at() : c->r[2] + 9452u)"},
    {"TUTO", 0x8011C4ECu, "c->r[2] + 9452u", "(units_moved() ? units_at() : c->r[2] + 9452u)"},
    {"TUTO", 0x8011D35Cu, "c->r[2] + 9452u", "(units_moved() ? units_at() : c->r[2] + 9452u)"},
    {"TUTO", 0x8011D67Cu, "c->r[2] + 9452u", "(units_moved() ? units_at() : c->r[2] + 9452u)"},
    {"GAME", 0x800E3414u, "0x10u", "(units_moved() ? units_places() : 0x10u)"},
    {"GAME", 0x800E3464u, "0x21u", "((units_moved() ? units_places() : 0x10u) + animals_now() + NPC_PLACES)"},   // and the placed units' (below)
    {"GAME", 0x800E346Cu, "0xFu", "(units_moved() ? units_places() - 1u : 0xFu)"},
    {"GAME", 0x800E42E4u, "0xFu", "(units_moved() ? units_places() - 1u : 0xFu)"},
    {"GAME", 0x800E4340u, "14912u", "(units_moved() ? units_places() * 932u : 14912u)"},
    // the mouse aims (battle_mouse.cpp): a buddy that walks almost straight ahead does not look as if he walked backwards
    {"ENG", 0x8005629Cu, nullptr, "c->r[2] = mouse_aim_step(c->r[17], c->r[2]);"},
    // a player goes on to his next buddy (ENG 800A0454, s3 the player): the one whose pod was clicked (buddy_pick.cpp)
    {"ENG", 0x800A04E0u, nullptr, "c->r[16] = buddy_pick_next(c->r[19], c->r[16]);"},
    // the menus the port draws (hd_front.cpp): their frame begins, and is built, before it is sent
    {"MNU", 0x800C5C50u, nullptr, "hd_front_begin();"},
    {"MNU", 0x800C5D54u, nullptr, "hd_front_end();"},
    // a mission's words and GET READY (the same routine in both overlays), the park; the loading pictures' bar
    {"ROT", 0x800CD948u, nullptr, "hd_page_wrap(c);"},
    {"MNU", 0x800C4578u, nullptr, "hd_page_wrap(c);"},
    {"ROT", 0x800CDBA4u, nullptr, "hd_page_briefing(c);"},
    {"ROT", 0x800CE00Cu, nullptr, "hd_page_end();"},
    {"MNU", 0x800C47D4u, nullptr, "hd_page_briefing(c);"},
    {"MNU", 0x800C4C3Cu, nullptr, "hd_page_end();"},
    {"ROT", 0x800C4A80u, nullptr, "hd_page_park(mem_read32(0x800CFC44u));"},
    {"ROT", 0x800C4AF8u, nullptr, "hd_page_end();"},
    {"ROT", 0x800C6718u, nullptr, "hd_page_prompt(c);"},
    {"ROT", 0x800C6E44u, nullptr, "hd_fx_chosen(c->r[29]);"},
    {"ROT", 0x800C8148u, nullptr, "hd_page_turn(c, 1);"},
    {"ROT", 0x800C8158u, nullptr, "hd_page_turn(c, 2);"},
    {"ENG", 0x8008F170u, nullptr, "hd_page_medal_end();"},
    {"SYS", 0x80042BF8u, nullptr, "hd_page_text_end(c->r[9]);"},
    {"ENG", 0x800944DCu, nullptr, "hd_word_number_end();"},
    {"TUTO", 0x8011C828u, nullptr, "hd_word_box(24, (s16)c->r[18] - 8, 616, (int)c->r[20] + (mem_read32(c->r[29] + 120u) ? 32 : 16));"},
    {"TUTO", 0x8011CA14u, nullptr, "hd_word_box_end(c);"},
    {"SYS", 0x8003B1BCu, nullptr, "hd_load_bar((s16)c->r[3]);"},
    // the battle HUD's routines just before they return, and the text a number was formatted into
    // (hud_source.cpp; their entries are in k_entry_hooks)
    {"ENG", 0x8007BF9Cu, nullptr, "hud_src_leave(HUD_SRC_ICON);"},
    {"ENG", 0x8007C5CCu, nullptr, "hud_src_leave(HUD_SRC_PODS);"},
    {"ENG", 0x8008C1E4u, nullptr, "hud_src_leave(HUD_SRC_RADAR);"},
    {"ENG", 0x8008C71Cu, nullptr, "hud_src_leave(HUD_SRC_MAP);"},
    {"ENG", 0x80094DE0u, nullptr, "hud_src_leave(HUD_SRC_SCORES);"},
    {"ENG", 0x800A6E54u, nullptr, "hud_src_leave(HUD_SRC_ZONES);"},
    {"ENG", 0x800A7010u, nullptr, "hud_src_leave(HUD_SRC_ZONES);"},
    {"ENG", 0x800A6780u, nullptr, "hud_src_leave(HUD_SRC_WORD);"},   // the shade behind the results comes after it
    {"ENG", 0x800A683Cu, nullptr, "hud_src_leave(HUD_SRC_WORD);"},
    {"ENG", 0x80095528u, nullptr, "hud_src_leave(HUD_SRC_BARS);"},
    {"ENG", 0x80095734u, nullptr, "hud_src_leave(HUD_SRC_BARS);"},
    {"ENG", 0x80095420u, nullptr, "hud_src_leave(HUD_SRC_BARS);"},
    {"ENG", 0x8009583Cu, nullptr, "hud_src_leave(HUD_SRC_BARS);"},
    {"ENG", 0x80094170u, nullptr, "hud_src_leave(HUD_SRC_STATS);"},
    {"ENG", 0x80094BECu, nullptr, "hud_src_leave(HUD_SRC_STATS_ICON);"},
    {"ENG", 0x8009459Cu, nullptr, "hud_src_leave(HUD_SRC_TIMER);"},
    {"ENG", 0x8009FD64u, nullptr, "hud_src_leave(HUD_SRC_MARK);"},
    {"ENG", 0x800A0A94u, nullptr, "hud_src_leave(HUD_SRC_MARK);"},
    {"ROT", 0x800C6574u, nullptr, "hd_src_park_end();"},
    {"ENG", 0x8009456Cu, nullptr, "hud_src_text(c->r[29] + 24u);"},
    {"ENG", 0x80094444u, nullptr, "hud_src_text(c->r[16] + 40u);"},
    // Placed units (PLD block 6): the pool of buddies, humans and mechs a level places (types 7, 8, 10, 13, 18, 35,
    // 46-48, 51-53, 56, 57; GAME 800E0F5C: 9 places of 904 bytes at 8010E090) has NPC_PLACES at NPC_UNITS (rec.h), in
    // every build, for custom levels with many: its base in the 10 functions that find a unit from its place, the cap
    // the pool is made with, the two loops over every place and the end of a third. Its ids are in the block above.
    {"ENG", 0x8008BC88u, "c->r[2] + 1316u", "NPC_UNITS"},
    {"ENG", 0x8008C3F4u, "c->r[2] + 1316u", "NPC_UNITS"},
    {"ENG", 0x80095684u, "c->r[2] + 1316u", "NPC_UNITS"},
    {"GAME", 0x800E35ACu, "c->r[2] + 1316u", "NPC_UNITS"},
    {"GAME", 0x800E3708u, "c->r[4] + 1316u", "NPC_UNITS"},
    {"GAME", 0x800E3990u, "c->r[3] + 1316u", "NPC_UNITS"},
    {"GAME", 0x800E3B00u, "c->r[2] + 1316u", "NPC_UNITS"},
    {"GAME", 0x800E3EA8u, "c->r[3] + 1316u", "NPC_UNITS"},
    {"GAME", 0x800E42BCu, "c->r[19] + 1316u", "NPC_UNITS"},
    {"GAME", 0x800E437Cu, "c->r[19] + 1316u", "NPC_UNITS"},
    {"GAME", 0x800E3424u, "0x9u", "NPC_PLACES"},
    {"GAME", 0x800E35A4u, "0x8u", "(NPC_PLACES - 1u)"},
    {"GAME", 0x800E42C0u, "0x8u", "(NPC_PLACES - 1u)"},
    {"GAME", 0x800E4384u, "c->r[4] + 8136u", "c->r[4] + NPC_PLACES * 904u"},
    // ... and when a pool is full all the same, the unit is left out (the game would take the full pool's 0x8000 for a
    // place), and a unit type's 9th spawn point is not written past its 8 (into the type's objective list)
    {"ENG", 0x8006F8F4u, "c->r[4] = c->r[6] + 0u;", "if (unit_pools_full(c->r[6])) { c->r[17] = c->r[17] + 8u; goto L_8006FA8C; } c->r[4] = c->r[6] + 0u;"},
    {"ENG", 0x8006F9E8u, "c->r[2] = (u32)mem_read16((c->r[18] + 98u));", "if (mem_read16(c->r[18] + 98u) >= 8u) goto L_8006FA20; c->r[2] = (u32)mem_read16((c->r[18] + 98u));"},
    // GAME 800E06F4, the units a level needs, before it loads: a list of 20 on the stack, one entry per placed unit and
    // no check. The frame is 88 bytes bigger, so the list holds 64 (the saved registers move up).
    {"GAME", 0x800E2BB8u, "- 80u", "- 168u"},
    {"GAME", 0x800E2EB8u, "+ 80u", "+ 168u"},
    {"GAME", 0x800E2DCCu, "c->r[17]", "(c->r[17] = sent_units_list(c->r[18], c->r[17]))"},   // and those that its rules send
    {"GAME", 0x800E2BBCu, "+ 72u", "+ 160u"},
    {"GAME", 0x800E2BC4u, "+ 60u", "+ 148u"},
    {"GAME", 0x800E2BCCu, "+ 64u", "+ 152u"},
    {"GAME", 0x800E2BD4u, "+ 56u", "+ 144u"},
    {"GAME", 0x800E2BE4u, "+ 76u", "+ 164u"},
    {"GAME", 0x800E2BE8u, "+ 68u", "+ 156u"},
    {"GAME", 0x800E2E9Cu, "+ 76u", "+ 164u"},
    {"GAME", 0x800E2EA0u, "+ 72u", "+ 160u"},
    {"GAME", 0x800E2EA4u, "+ 68u", "+ 156u"},
    {"GAME", 0x800E2EA8u, "+ 64u", "+ 152u"},
    {"GAME", 0x800E2EACu, "+ 60u", "+ 148u"},
    {"GAME", 0x800E2EB0u, "+ 56u", "+ 144u"},
    // HOME, the main menu, without its box 1, MULTI: playing with others starts in the launcher (online_menu.cpp)
    {"MNU", 0x800C5F3Cu, "+ 1u", "+ (c->r[4] >> 1)"},   // right: OPTIONS to CONTROL alone
    {"MNU", 0x800C5FB0u, "(u16)c->r[3]", "0u"},   // up: to SINGLE from both
    {"MNU", 0x800C612Cu, "+ 4u", "+ (c->r[18] == 0u ? 8u : 4u)"},   // the boxes drawn: 0, 2, 3 (s2 the box, s1 and s0 its y and x)
    {"MNU", 0x800C6150u, "+ 4u", "+ (c->r[18] == 0u ? 8u : 4u)"},
    {"MNU", 0x800C6154u, "+ 1u", "+ (c->r[18] == 0u ? 2u : 1u)"},
    {"MNU", 0x800C6160u, "+ 4u", "+ (c->r[18] == 2u ? 8u : 4u)"},
    // a turret built from crates (turret_kit.cpp), on this disc only so far: a broken kit opens as a black crate, with
    // its own item in it; a player's turret goes packed in his hands instead of standing on the pad; a kit is drawn as
    // the turret in small; no crate stacks with it. A turret stands on free ground, a computer's never on its pad
    // (the rewrite has the next three and big_pad_item in runtime/crates_open.cpp, crate_open: change both)
    {"GAME", 0x800E6D38u, nullptr, "c->r[2] = turret_kit_open(c->r[17], c->r[2]);"},
    {"GAME", 0x800E6F94u, nullptr, "c->r[4] = turret_kit_item(c->r[17], c->r[4]);"},
    {"GAME", 0x800E6FE0u, nullptr, "if (turret_kit_pack(c, c->r[17], c->r[18], c->r[19])) goto L_800E6FEC; if (!turret_place(c, c->r[17], c->r[18], c->r[19], c->r[16])) goto L_800E6E40;"},
    {"ENG", 0x800998E8u, nullptr, "if (turret_kit_draw(c)) goto L_80099974;"},
    // (the rewrite has the same in runtime/crates_pads.cpp, may_join, join_a_neighbour and toy_inside: change both)
    {"GAME", 0x800E6344u, nullptr, "if (turret_kit(c->r[5]) || turret_kit(c->r[6]) || big_pad_apart(c->r[5], c->r[6], c->r[7] & 255u)) c->r[3] = 0;"},
    // a custom level's pads of 3 x 3 squares (big_pad.cpp): their size and the ground's tiles under them, a crate's square in
    // the hands, on landing and on another crate, the piles that join, what they build
    {"GAME", 0x800E5550u, "c->r[30]", "big_pad_width(c->r[30])"},   // also in runtime/crates_setup.cpp, pad_begin
    {"GAME", 0x800E5558u, "c->r[30]", "big_pad_width(c->r[30])"},   // also there
    {"ENG", 0x800A7B1Cu, nullptr, "c->r[3] = big_pad_tile(c->r[3], c->r[12]);"},
    {"ENG", 0x800A7B24u, "c->r[2] >> 6", "big_pad_tile(c->r[2] / MAP_W, c->r[11])"},
    {"GAME", 0x800E9958u, "+ 256u", "+ big_pad_width(512u) / 2u"},
    {"GAME", 0x800E995Cu, "+ 256u", "+ big_pad_width(512u) / 2u"},
    {"ENG", 0x800ABAA4u, nullptr, "if (big_pad_aim(c)) goto L_800ABC00;"},
    {"ENG", 0x800ABC90u, nullptr, "big_pad_settle(c->r[16], c->r[3], c->r[2]);"},
    // (the rewrite has the next six in runtime/crates_move.cpp, to_middle_of_square and near_middle_of: change both)
    {"GAME", 0x800E76F8u, nullptr, "big_pad_settle(c->r[17] + 8u, c->r[3], c->r[2]);"},
    {"GAME", 0x800E8048u, nullptr, "big_pad_settle(c->r[19] + 8u, c->r[3], c->r[5]);"},
    {"GAME", 0x800E8060u, "- 256u", "- big_pad_reach(c->r[18], 0u)"},
    {"GAME", 0x800E806Cu, "+ 256u", "+ big_pad_reach(c->r[18], 0u)"},
    {"GAME", 0x800E8084u, "- 256u", "- big_pad_reach(c->r[18], 1u)"},
    {"GAME", 0x800E8090u, "+ 256u", "+ big_pad_reach(c->r[18], 1u)"},
    {"GAME", 0x800E6158u, nullptr, "if (big_pad_join(c, c->r[18])) { c->r[2] = 1u; goto L_800E62CC; }"},
    {"GAME", 0x800E6208u, nullptr, "c->r[2] = big_pad_item(c->r[18], c->r[2]);"},
    {"GAME", 0x800E6DFCu, nullptr, "c->r[4] = big_pad_item(c->r[17], c->r[4]);"},
    {"GAME", 0x800E6EB4u, nullptr, "c->r[4] = big_pad_item(c->r[17], c->r[4]);"},
    // and the toys after the 18 places of the battle's list, theirs and the hidden crates' (battle_toys.cpp): read by
    // number, found, loaded
    // (the port has its own version of this routine: crate_toy in runtime/crates_read.cpp must follow a change here)
    {"GAME", 0x800EA498u, "0x13u", "0x13u + battle_toys_more()"},
    {"GAME", 0x800EA4B4u, "c->r[3]", "battle_toy(c->r[3])"},
    // (the port has its own version of this routine: crate_toy_place in runtime/crates_read.cpp must follow a change here)
    {"GAME", 0x800EA534u, "c->r[7]", "battle_toy(c->r[7])"},
    {"GAME", 0x800EA568u, "18", "(s32)(18u + battle_toys_more())"},
    {"ENG", 0x80074200u, "c->r[2]", "battle_toy(c->r[2])"},
    {"ENG", 0x800742ACu, "0x12u", "0x12u + battle_toys_more()"},
    {"ENG", 0x800A41B8u, "c->r[2]", "battle_toy(c->r[2])"},
    {"ENG", 0x800A41FCu, "0x12u", "0x12u + battle_toys_more()"},
    {"ENG", 0x800A42FCu, "c->r[2]", "battle_toy(c->r[2])"},
    {"ENG", 0x800A4350u, "0x12u", "0x12u + battle_toys_more()"},
    {"GAME", 0x800E2CECu, "0x11u", "0x11u + battle_toys_more()"},
    {"GAME", 0x800E2D18u, "c->r[2]", "battle_toy(c->r[2])"},
    {"GAME", 0x800E3F44u, "0x11u", "0x11u + battle_toys_more()"},
    {"GAME", 0x800E3F6Cu, "c->r[2]", "battle_toy(c->r[2])"},
    {"GAME", 0x800F6B8Cu, "0x11u", "0x11u + battle_toys_more()"},
    {"GAME", 0x800F6BB0u, "c->r[2]", "battle_toy(c->r[2])"},
    {"GAME", 0x80103F88u, nullptr, "c->r[16] += battle_toys_more();"},
    {"GAME", 0x80103FC0u, "c->r[2]", "battle_toy(c->r[2])"},
    {"SYS", 0x8003ED9Cu, "0x11u", "0x11u + battle_toys_more()"},
    {"SYS", 0x8003EDBCu, "c->r[2]", "battle_toy(c->r[2])"},
    // a thing of the scenery breaks: its splinters' colours come from its model, not from what is on the screen (scenery_colours.cpp)
    {"ENG", 0x80090934u, nullptr, "splinter_colours_at(c->r[19], c->r[29] + 16u);"},
    // the computer's teams build the big piles (big_pad_ai.cpp): the order the table of states gives, or made blue; the
    // order and a buddy's weapon as its conditions read them; a buddy's joy at the toy
    {"GAME", 0x800D58B4u, "c->r[2]", "big_pad_order(c, c->r[4], c->r[2])"},
    {"GAME", 0x800D58A8u, nullptr, "if (big_pad_red(c->r[3])) c->r[5] = 0;"},
    {"GAME", 0x800CA464u, nullptr, "c->r[5] = big_pad_known(c->r[5]);"},
    {"GAME", 0x800CA688u, nullptr, "c->r[5] = big_pad_weapon(c->r[5]);"},
#include "powerup.inc"
    {"ENG", 0x80055678u, "c->r[2]", "big_pad_toy(c->r[2])"},
    // the map's size in the place of the game's 64 x 64 (runtime/map_size.cpp)
#include "map_size.inc"
#include "battle_lists.inc"
#include "vehicles.inc"
#include "mode_limits.inc"
#include "battle_types.inc"
};
// code run at a function's entry, and after the call (jal) at an address
static Hook k_entry_hooks[] = {
#include "shots.inc"
#include "weapons.inc"
#include "vehicles_ours.inc"
#include "types.inc"
#include "physics.inc"
#include "tutorial.inc"
#include "effects.inc"
#include "ground.inc"
#include "lists.inc"
#include "scenery.inc"
#include "view.inc"
#include "ai.inc"
    // the HD look (hd_source.cpp, hd_effect.cpp), the HUD (hud_views.cpp), the words of a battle (hd_words.cpp) and the marks
    // over things (hd_over.cpp)
    {"ENG", 0x800A59B8u, "hd_src_view(); hud_src_view(c->r[4], c->r[5], c->r[6]); hd_word_place(HD_AT_VIEW, c->r[4]);"},
    {"ENG", 0x80096D90u, "hd_src_part();"},
    {"ENG", 0x8009B0F0u, "hd_src_part();"},
    {"ENG", 0x8009B988u, "hd_src_part();"},
    {"ENG", 0x800B20ECu, "hd_src_mesh(c);"},
    {"ENG", 0x800B24A8u, "hd_src_mesh(c);"},
    {"ENG", 0x800AAE94u, "hd_src_rim();"},
    {"ENG", 0x800AA5D0u, "hd_src_far();"},
    {"ENG", 0x80097458u, "hd_src_sky();"},
    {"ENG", 0x8009725Cu, "hd_src_far();"},
    {"ENG", 0x800891CCu, "hd_src_rim_wave(c);"},
    {"ENG", 0x8008F188u, "hd_fx_sprite(c);"},
    {"ENG", 0x80088398u, "hd_fx_ring(c);"},
    {"ENG", 0x8009F798u, "hd_over_sight(c); hd_fx_sight(c);"},
    {"ENG", 0x800889C4u, "hd_fx_wave(c);"},
    {"ENG", 0x8008E858u, "hd_over_puff(c); hd_fx_puff(c);"},
    {"ENG", 0x8008CC70u, "hd_over_say(c);"},
    {"ENG", 0x800892E0u, "hd_fx_beam(c);"},
    {"ENG", 0x8008A570u, "hd_fx_shard(c);"},
    {"ENG", 0x8009A238u, "hd_fx_dart(c);"},
    {"ENG", 0x8009A820u, "hd_fx_banner(c);"},
    {"GAME", 0x800E75A4u, "hd_fx_landed(c->r[4]);"},   // also called from runtime/crates_move.cpp, fall_or_fly
    // the terrain's parser (a0 = the .PND): the map's size, before anything is laid out by it (map_size.cpp)
    {"ENG", 0x800A7FBCu, "map_size_level(c);"},
    {"ENG", 0x8006C32Cu, "map_size_reset();"},
    {"ENG", 0x8006E238u, "map_ray_reset();"},
    {"ENG", 0x8008E7E8u, "c->r[2] = view_blocks::holds(c->r[4]); return;"},
    // the computer's teams on pads of 3 x 3 squares (big_pad_ai.cpp): an order's sides, is its pile complete, where to
    // put a crate
    {"GAME", 0x800E4C50u, "if (big_pad_shape(c)) return;"},
    {"ENG", 0x80079260u, "if (big_pad_done(c)) return;"},
    {"ENG", 0x80079370u, "if (big_pad_put(c)) return;"},
    // ... and the same on the game's own pads (runtime/ai_pad.cpp)
    {"ENG", 0x80079260u, "if (ours_run(c, OURS_AI, 0x80079260u, ai_empty_square)) return;"},
    {"ENG", 0x80079370u, "if (ours_run(c, OURS_AI, 0x80079370u, ai_choose_square)) return;"},
    {"ENG", 0x8007057Cu, "if (g_six) six_crates(c);"},
    {"ENG", 0x8007075Cu, "if (g_six) six_before_spawn(c);"},
    {"ENG", 0x8007B2A0u, "if (g_six) six_kill_reset();"},
    {"ENG", 0x800A4568u, "if (g_six) six_humans(c);"},
    {"ENG", 0x800A4CECu, "if (g_six) six_pad_index(c);"},
    // the battle's code is in memory: the lists of units are made (a0 1) or unmade (0), here and nowhere else
    {"GAME", 0x800E4230u, "team_max_battle(c->r[4]);"},
    {"GAME", 0x800E3650u, "if (g_six) six_unit();"},
    {"GAME", 0x800F09E0u, "if (g_six && six_not_over(c)) return;"}, // a Death Match ends with one team left
    // online TEAM SELECT: no strength stars (none for all); with 5 or 6 players the screen's panels and
    // arrows make way for the port's six (online_menu.cpp: flow_draw)
    {"MNU", 0x800CB008u, "if (online_no_stars()) return;"},
    {"MNU", 0x800CD06Cu, "if (online_ts_hide(c->r[31])) return; hd_front_picture(c);"},
    {"MNU", 0x800CD9ACu, "if (online_ts_hide(c->r[31])) return; hd_front_text(c);"},
    // the menus the port draws (hd_front.cpp): what a frame of the front end draws (with the two above)
    {"MNU", 0x800CD160u, "hd_front_wide(c);"},
    {"MNU", 0x800C9938u, "hd_front_bar(c);"},
    // TEAM EDIT: the name typed on the keyboard (team_name.cpp)
    {"MNU", 0x800C6B7Cu, "team_name_frame(c);"},
    {"ROT", 0x800CE03Cu, "hd_page_title(c->r[4]);"},
    {"MNU", 0x800C4C6Cu, "hd_page_title(c->r[4]);"},
    {"ROT", 0x800CE708u, "hd_page_picture(c, 0x800CFDFCu);"},
    {"MNU", 0x800C530Cu, "hd_page_picture(c, 0x800CF95Cu);"},
    {"ROT", 0x800C7FE8u, "hd_page_turn(c, 0);"},
    {"SYS", 0x80042490u, "hd_page_text(c); hd_word_text(c, mem_read32(0x800C04B4u));"},
    // a battle's words (hd_words.cpp): who writes them, in a view or on the whole screen
    {"SYS", 0x800422A4u, "hd_word_line(c);"},
    {"ENG", 0x800A2EF0u, "hd_word_place(HD_AT_SCREEN, 0);"},
    {"TUTO", 0x8011C468u, "hd_word_place(HD_AT_SCREEN, 0);"},
    {"ENG", 0x800B04D0u, "{ const u32 q = c->r[4]; hd_word_box((s16)mem_read16(q) - 16, (s16)mem_read16(q + 2) - 8, (s16)mem_read16(q + 4) + 32, (s16)mem_read16(q + 6) + 16); }"},
    {"ENG", 0x80097690u, "hd_word_world(true);"},
    {"ENG", 0x80097720u, "hd_word_world(true);"},
    {"ENG", 0x80094480u, "hd_word_number(c);"},
    {"ENG", 0x8008EF48u, "hd_page_medal(c);"},
    // LOADING; a level's picture (8004D8C8, the level: +6 its map, +28 0 a battle); the bar goes
    {"SYS", 0x8003A6CCu, "hd_load_begin(-1);"},
    {"SYS", 0x8003ABB8u, "hd_load_begin((int)mem_read16(0x8004D8CEu), mem_read32(0x8004D8E4u) != 0);"},
    {"SYS", 0x8003B070u, "hd_load_end(c, 0x800205ACu);"},
    // the battle HUD: the build icon and the pods, a counter (health or ammo) and its icon, a number or the timer
    // (hud_source.cpp: their primitives are found by these, the port draws its own)
    {"ENG", 0x8007BAA4u, "if (ours(OURS_BATTLE)) return; hud_src_enter(HUD_SRC_ICON, c->r[4]);"}, // the port's own box: hud_team.cpp
    {"ENG", 0x8007BFA8u, "hud_src_enter(HUD_SRC_PODS, c->r[4]);"},
    // of every view (hud_views.cpp): the round radar, the map of 3 or 4 views, the teams' scores
    {"ENG", 0x8008B7E0u, "if (hud_radar(c)) return; hud_src_enter(HUD_SRC_RADAR, c->r[4]);"},
    {"ENG", 0x8008C1F0u, "if (hud_map(c)) return; hud_src_enter(HUD_SRC_MAP, 0);"},
    {"ENG", 0x80094C28u, "if (hud_scores(c)) return; hud_src_enter(HUD_SRC_SCORES, c->r[4]);"},
    // Domination's markers at the left: one view, split screen; one marker
    {"ENG", 0x800A6CB4u, "if (hud_zones(c)) return; hud_src_enter(HUD_SRC_ZONES, 0);"},
    {"ENG", 0x800A6E60u, "if (hud_zones_of_view(c)) return; hud_src_enter(HUD_SRC_ZONES, 0);"},
    // the upright health bars of missions 4, 14, 22 and 30, in the pods' place, and the routine that draws one
    {"ENG", 0x800A5EA4u, "if (ours(OURS_BATTLE) && view_big_word(c)) return; hud_src_enter(HUD_SRC_WORD, 0);"},
    {"ENG", 0x8009542Cu, "hud_src_enter(HUD_SRC_BARS, 0);"},
    {"ENG", 0x80095534u, "hud_src_enter(HUD_SRC_BARS, 0);"},
    {"ENG", 0x80095288u, "hud_src_enter(HUD_SRC_BARS, 0);"},
    {"ENG", 0x80095740u, "hud_src_enter(HUD_SRC_BARS, 0);"},
    {"ENG", 0x80094E9Cu, "hud_src_bar(c); if (c->r[31] == 0x800A0A7Cu) hd_over_bar(c, 0x800BCAA8u);"},
    {"ENG", 0x800940D8u, "hud_src_enter(HUD_SRC_STATS, c->r[4]);"},
    {"ENG", 0x800945A8u, "hud_src_enter(HUD_SRC_STATS_ICON, c->r[4]);"},
    {"ENG", 0x800944F4u, "hud_src_enter(HUD_SRC_TIMER, c->r[4]);"},
    // markers over units, drawn as the world's: the target ring, the health bar beside a unit
    {"ENG", 0x8009F798u, "hud_src_enter(HUD_SRC_MARK, c->r[4]);"},
    {"ENG", 0x800A069Cu, "hud_src_enter(HUD_SRC_MARK, c->r[4]);"},
    {"ROT", 0x800C6234u, "hd_src_park();"},
    {"ROT", 0x800CA604u, "hd_src_prop();"},
    {"ROT", 0x800C682Cu, "hd_src_prop();"},
    {"ROT", 0x800C9A0Cu, "hd_src_prop();"},
    // the boot's question about the language: the game asks (LNG) only when it has none yet, 5; a save made before has one,
    // and without a pad it takes English. With a language set (rt_language) it has that one, and does not ask
    {"SYS", 0x8003AD9Cu, "if (rt_language() >= 0) mem_write32(0x8004CEF8u, (u32)rt_language());"},
#include "crates.inc"
#include "units.inc"
#include "teams.inc"
#include "battle_steps.inc"
#include "battle_start.inc"
#include "mode_rules.inc"
#include "sound_steps.inc"
};
static Hook k_call_hooks[] = {
    // a story's save is loaded, over the game's options: the first word is the language it was made in, and the one set
    // (rt_language) takes its place
    {"SYS", 0x8003C4C8u, "if (rt_language() >= 0) mem_write32(0x8004CEF8u, (u32)rt_language());"},
    {"ENG", 0x800707A0u, "if (g_six || six_hill()) six_spawn(c);"},
    // more land (six.cpp, Chocks Wahay! only, g_six or a hidden run's TB_MORE_LAND=1): after the zone map, the cliffs at
    // the map's edge become ground; the heights' bounds and the light are worked out again
    {"ENG", 0x800A7F7Cu, "six_more_land(c);"},
    // the battle's toys are known, the vehicles' models not loaded yet: what the crates of the player's own set build,
    // the placed tanks that follow the toys, the
    // toys a custom level has in its hidden crates
    {"ENG", 0x800A4858u, "weapon_set_crates(); placed_tanks(); hidden_toys(); weapon_set_battle_toys(); big_pad_fit();"},
    // a battle has been laid out: a Buddy pack's animations that count in the rules (buddy_rules.cpp)
    {"ENG", 0x800A4B44u, "buddy_rules_battle();"},
    // the mouse aims (battle_mouse.cpp): a view's camera is set; a player's unit has read its pad; it has
    // moved and its pose is next; the target found for it
    {"ENG", 0x800A5A60u, "mouse_aim_view(c->r[19]);"},
    {"ENG", 0x80055BD8u, "buddy_pick_unit(c->r[17]); mouse_aim_unit(c->r[17]);"},
    {"ENG", 0x80056558u, "c->r[19] &= mouse_aim_pose(c->r[17]);"},
    {"ENG", 0x8005A45Cu, "c->r[2] = mouse_aim_target(c->r[16], c->r[2]);"},
    // a vehicle came out of a crate: a turret gets the team of who broke it (turret_kit.cpp)
    {"ENG", 0x800736FCu, "turret_team(c);"},
    // pads of 3 x 3 squares (big_pad.cpp): the battle's toys were read; a pad is set up, or destroyed
    {"ENG", 0x80083494u, "battle_toys_clear(); big_pad_toys();"},
    {"GAME", 0x800E5534u, "big_pad_tiles(c, c->r[16], 1u);"},   // also in runtime/crates_setup.cpp, mark_tiles
    // (also in runtime/crates_pads.cpp, crate_pad_destroyed)
    {"GAME", 0x800E9940u, "big_pad_tiles(c, c->r[21], 0u);"},
    // the pile a computer's buddy goes to break (big_pad_ai.cpp)
    {"GAME", 0x800D5A5Cu, "c->r[2] = big_pad_break(mem_read32(mem_read32(c->r[16] + 36u) + 8u), c->r[2]);"},
};
// Tables with room for four, moved to free RAM (layout: runtime/six.cpp): in every function that holds one of `at`,
// "register + imm" (the table's address, its upper half in the register) becomes the new address.
static const MoveImm k_move_imm[] = {
    {0, -13224, 0x8000A400u}, {0, -13054, 0x8000A4AAu}, {0, -13204, 0x8000A414u},              // players
    {1, 576, 0x8000AC00u},                                                                    // cameras
    {2, 1308, 0x8000AF00u},                                                                    // views
    {3, -10128, 0x8000B000u}, {3, -10124, 0x8000B004u}, {3, -10120, 0x8000B008u},              // view, camera, player
    {4, -16288, 0x8000B080u}, {4, -16280, 0x8000B088u}, {4, -16268, 0x8000B094u}, {4, -16250, 0x8000B0A6u}, // kill rows
};
static Move k_moves[] = {
    {"ENG", 0, {0x80070240u, 0x80070B2Cu, 0x8007A14Cu, 0x8009F640u, 0x800A014Cu, 0x800A0468u, 0x800A0B58u, 0x800A4DA0u, 0x800A5250u}},
    {"MNU", 0, {0x800CA04Cu, 0x800CB89Cu}},
    {"SYS", 0, {0x8003A9ECu, 0x8003A9F8u, 0x8003AA20u, 0x8003AAFCu}},
    {"TUTO", 0, {0x8011B1D4u, 0x8011B96Cu, 0x8011C480u}},
    {"ENG", 1, {0x800A1C4Cu, 0x800A1CD0u}},
    {"ENG", 2, {0x800ACCD0u, 0x800ACD20u}},
    {"ENG", 3, {0x80063EF8u, 0x80064168u, 0x800723D0u, 0x800728C4u, 0x800A2F80u, 0x800A4B74u, 0x800A4D40u, 0x800A7274u}},
    {"GAME", 3, {0x800F0F94u, 0x800F1184u, 0x800F1580u, 0x800F162Cu}},
    {"SYS", 3, {0x80041C4Cu}},
    {"ENG", 4, {0x8007A908u, 0x8007A97Cu, 0x8007AA84u, 0x8007AAC8u, 0x8007ABECu, 0x8007AC80u, 0x8007AE64u, 0x8007B148u,
                0x8007B184u, 0x8007B2A8u, 0x800A60ECu, 0x800A63B0u, 0x800A6604u, 0x800A66C0u}},
    {"GAME", 4, {0x800F20DCu, 0x800F20F0u, 0x800F2154u, 0x800F2194u}},
};
// ENG code with the same numbers for other tables: must not share a function with a moved one
static const u32 k_move_keep[] = {0x8006F758u, 0x8006FAD0u, 0x8006FB64u, 0x8006FB90u, 0x8006FC04u, 0x80090F7Cu, 0x8009248Cu, 0x8009D08Cu};
