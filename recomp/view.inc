    // view.inc - the rewrite, family OURS_VIEW: the routines of a view and its camera that the port has its own code for
    // (game/battle/camera/view_*.cpp). Part of k_entry_hooks (region_pal.inc).
#define VIEW_OF(overlay, address, mine) {overlay, address, "if (ours_run(c, OURS_VIEW, " #address ", view_ours::" #mine ")) return;"}
#define VIEW(address, mine) VIEW_OF("ENG", address, mine)
    VIEW(0x800A1CDCu, set_matrices),
    VIEW(0x800AD180u, share_out_screen),
    VIEW(0x800ACE5Cu, set_picture),
    VIEW(0x800ACD2Cu, cut_to_screen),
    VIEW(0x800ACF08u, set_sides),
    VIEW(0x800B17E8u, ball_outside),
    VIEW(0x800A75ECu, find_blocks_in_view),
    VIEW(0x800A1F9Cu, set_camera_mode),
    VIEW(0x800A2098u, step_camera),
    VIEW(0x800A2AD8u, aim_at_face),
    VIEW(0x800AB6B0u, ground_height),
    VIEW(0x800ABCBCu, is_on_map),
    VIEW(0x800AC7B8u, is_ground_between),
    VIEW(0x800ACABCu, is_in_ground),
    VIEW(0x800ACCC4u, clear_parts_of_screen),
    VIEW(0x800ACCF8u, take_part_of_screen),
    VIEW(0x8009F62Cu, begin_first_view),
    VIEW(0x800A0C18u, clear_views),
    VIEW(0x800A1C48u, set_cameras_back),
    VIEW(0x800A1CA8u, take_camera),
    VIEW(0x800A0AA0u, set_mode_of_player),
    VIEW(0x800A29B8u, look_about),
    VIEW(0x800A5898u, step_view),
    VIEW(0x8009FDC8u, read_controller),
    VIEW(0x800A0078u, step_motors),
    VIEW_OF("TUTO", 0x8011ABACu, keep_to_lesson),
#undef VIEW
#undef VIEW_OF
