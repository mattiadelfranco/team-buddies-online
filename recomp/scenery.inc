    // scenery.inc - the rewrite, family OURS_SCENERY: the routines of the scenery (houses, trees, the teams' bases) and of the
    // marks that go with a thing that the port has its own code for (game/battle/map/scenery_*.cpp, game/battle/effects/marks.cpp). Part of
    // k_entry_hooks (region_pal.inc). Not here: what only draws, and the routines of the game's own panels, which
    // nothing calls any more (ENG 80093BD4, 80093C4C, 80093C90).
#define SCENERY(address, mine) {"ENG", address, "if (ours_run(c, OURS_SCENERY, " #address ", " #mine ")) return;"}
    // puffs, stars, the mark over a free seat and glows, which go with a thing (marks.cpp)
    SCENERY(0x8008C87Cu, marks::begin_over_head),
    SCENERY(0x8008C7B4u, marks::end_over_head),
    SCENERY(0x8008CAC0u, marks::step_over_head),
    SCENERY(0x8008D1DCu, marks::begin_puff),
    SCENERY(0x8008D320u, marks::end_mark),
    SCENERY(0x8008D374u, marks::step_puff),
    SCENERY(0x8008D454u, marks::end_star),
    SCENERY(0x8008D4ACu, marks::begin_star),
    SCENERY(0x8008D7E8u, marks::step_star),
    SCENERY(0x8008DA6Cu, marks::end_star),
    SCENERY(0x8008DAC0u, marks::begin_star_round_head),
    SCENERY(0x8008DD2Cu, marks::step_star_round_head),
    SCENERY(0x8008DF14u, marks::end_mark),
    SCENERY(0x8008DF68u, marks::begin_seat_mark),
    SCENERY(0x8008E040u, marks::step_seat_mark),
    SCENERY(0x8008E25Cu, marks::end_mark),
    SCENERY(0x8008E2B0u, marks::step_rising_mark),
    SCENERY(0x8008E384u, marks::end_mark),
    SCENERY(0x8008E3D8u, marks::make_glow),
    SCENERY(0x8008E604u, marks::step_glow),
    SCENERY(0x8008E7ACu, marks::end_mark),
    SCENERY(0x8008E7E0u, marks::step_nothing),
    // how it begins and ends, and what it answers (scenery_life.cpp)
    SCENERY(0x8008F8A8u, scenery_ours::make),
    SCENERY(0x8008F954u, scenery_ours::end),
    SCENERY(0x8008F9A0u, scenery_ours::tell_kind),
    SCENERY(0x8008F9A8u, scenery_ours::tell_sort),
    SCENERY(0x8008F9DCu, scenery_ours::leave),
    SCENERY(0x80091DDCu, scenery_ours::tell_warmth_kept),
    SCENERY(0x80091DF0u, scenery_ours::forget),
    SCENERY(0x80092030u, scenery_ours::is_ordered_about),
    // what is made ready as a level loads (scenery_load.cpp)
    SCENERY(0x800907FCu, scenery_ours::begin_level),
    SCENERY(0x80093A44u, scenery_ours::read_types),
    SCENERY(0x8008FA7Cu, scenery_ours::set_type),
    SCENERY(0x8008FC98u, scenery_ours::measure),
    SCENERY(0x80092CB4u, scenery_ours::ruin_bases),
    SCENERY(0x80092D58u, scenery_ours::set_up_goals),
    SCENERY(0x800935D0u, scenery_ours::choose_gifts),
    // its step (scenery_step.cpp)
    SCENERY(0x80091A50u, scenery_ours::moves),
    SCENERY(0x80091AA8u, scenery_ours::moves_no_more),
    SCENERY(0x80091B0Cu, scenery_ours::step_all),
    SCENERY(0x8008FF44u, scenery_ours::step_one),
    SCENERY(0x800938B4u, scenery_ours::swing_one),
    SCENERY(0x80093840u, scenery_ours::spring_one),
    // something hits it (scenery_hit.cpp)
    SCENERY(0x80091130u, scenery_ours::is_hit),
    // its life is over (scenery_break.cpp)
    SCENERY(0x80090820u, scenery_ours::breaks),
    SCENERY(0x80091E38u, scenery_ours::lets_crates_out),
    SCENERY(0x80093720u, scenery_ours::charger_gone),
    SCENERY(0x8009355Cu, scenery_ours::chargers_warned),
    // the hangar, and a unit beside a beacon (scenery_hangar.cpp)
    SCENERY(0x80092150u, scenery_ours::becomes_hangar),
    SCENERY(0x8009226Cu, scenery_ours::mount_turrets),
    SCENERY(0x80092978u, scenery_ours::leave_hole),
    SCENERY(0x80092418u, scenery_ours::hangar_steps),
    SCENERY(0x800929D4u, scenery_ours::holes_step),
    SCENERY(0x800931C8u, scenery_ours::bring_beside),
    // what is asked about it (scenery_find.cpp)
    SCENERY(0x80091FC4u, scenery_ours::comes_in),
    SCENERY(0x80091FECu, scenery_ours::goes_out),
    SCENERY(0x80093038u, scenery_ours::find_with),
    SCENERY(0x80093158u, scenery_ours::count_with),
    SCENERY(0x80091C64u, scenery_ours::first_met),
    SCENERY(0x8009205Cu, scenery_ours::push_off),
#undef SCENERY
