    // view.inc - the rewrite, family OURS_VIEW: the routines of what a view takes in that the port has its own code for
    // (runtime/view_*.cpp). Part of k_entry_hooks (region_pal.inc).
#define VIEW(address, mine) {"ENG", address, "if (ours_run(c, OURS_VIEW, " #address ", view_ours::" #mine ")) return;"}
    VIEW(0x800A1CDCu, set_matrices),
    VIEW(0x800ACE5Cu, set_picture),
    VIEW(0x800ACD2Cu, cut_to_screen),
    VIEW(0x800ACF08u, set_sides),
    VIEW(0x800B17E8u, ball_outside),
    VIEW(0x800A75ECu, find_blocks_in_view),
#undef VIEW
