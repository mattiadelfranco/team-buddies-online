    // lists.inc - the rewrite, family OURS_LISTS: the routines of the battle's lists, of who watches whom, of what all things
    // have and of the table of toys that the port has its own code for (runtime/lists_*.cpp). Part of k_entry_hooks
    // (region_pal.inc). Not here: what the game would do as its program ends, which it never does (ENG 8007461C, 80074660,
    // 80074848, 80075720, 80075764 and the second half of 800755A4).
#define LISTS(address, mine) {"ENG", address, "if (ours_run(c, OURS_LISTS, " #address ", lists::" #mine ")) return;"}
    // lists of numbered places, and the store their rows are cut from (lists_places.cpp)
    LISTS(0x80074834u, forget_rows),
    LISTS(0x80074870u, store_begin),
    LISTS(0x800748D4u, store_trim),
    LISTS(0x8007490Cu, lay_out),
    LISTS(0x800749C4u, take_place),
    LISTS(0x80074A34u, give_back_place),
    // who watches whom (lists_watch.cpp). ENG 80074690, 80074710, 80074FA0, 80075174, 800753B4, 80075430 and 800754F4 are parts
    // of these; the first two also stand by themselves
    LISTS(0x80074650u, chain_begin),
    LISTS(0x80074690u, chain_put_first),
    LISTS(0x80074710u, chain_take_out),
    LISTS(0x80074AB0u, watcher_begin),
    LISTS(0x80074AD0u, watcher_end),
    LISTS(0x80074B0Cu, watcher_join_anew),
    LISTS(0x80074B30u, watch),
    LISTS(0x80074B50u, unwatch),
    LISTS(0x80074B70u, watcher_has_number),
    LISTS(0x80074BC4u, watch_make_ready),
    LISTS(0x80074CC0u, watcher_join),
    LISTS(0x80074D14u, watcher_leave),
    LISTS(0x80074D70u, watcher_give_back_number),
    LISTS(0x80074DBCu, watcher_leave),
    LISTS(0x80074E18u, unwatch_all),
    LISTS(0x80074EDCu, unwatched_by_all),
    LISTS(0x80074FA0u, tell_watchers),
    LISTS(0x80075084u, watch),
    LISTS(0x80075174u, watch_in_chains),
    LISTS(0x80075338u, unwatch),
    LISTS(0x800753B4u, unwatch_wholly),
    LISTS(0x80075430u, chain_drop_one),
    LISTS(0x800754F4u, chain_drop),
    LISTS(0x80075740u, watch_begin_program),
    // what all things of a battle have (lists_things.cpp)
    LISTS(0x80075788u, set_touched),
    LISTS(0x800757DCu, thing_begin),
    LISTS(0x800758DCu, thing_end),
    LISTS(0x80075964u, thing_leaves),
    // the table of toys (lists_toys.cpp)
    LISTS(0x80073FE4u, toys_read),
    LISTS(0x8007409Cu, toy_numbered),
    LISTS(0x800740BCu, toys_choose_icons),
    LISTS(0x800741A0u, toys_share_icons),
    LISTS(0x800742E8u, toys_read_names),
    LISTS(0x800744E8u, toy_tell_name),
    LISTS(0x80074584u, toy_find),
#undef LISTS
