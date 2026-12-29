// region_pal.inc - the recompiler's patch tables for SCES-02986: what the port changes in the console's libraries (SYS), which with the
// executable's are all that is still translated. The addresses are this disc's (recomp --dis shows the code).

// More than four players (game/battle/teams/six.cpp, switch g_six): the libraries' tables hold four. With g_six off every
// patched statement computes what the game's own code does.
// A patch changes the C emitted for one instruction: `from` (once in it) becomes `to`; without `from`, `to` runs
// after the instruction.
static Patch k_patches[] = {
    // the options of a player (button layout, vibration, cameras): players 5 and 6 have their own copy
    {"SYS", 0x80043AA0u, "< 0x4u", "< (g_six ? 6u : 4u)"},
    {"SYS", 0x80043AB4u, "c->r[2] + c->r[5]", "c->r[2] + c->r[5] + (g_six ? six_options(c->r[5]) : 0u)"},
    {"SYS", 0x80043AC0u, nullptr, "if (g_six) six_camera_all(c->r[4]);"},
    {"SYS", 0x800432DCu, "mem_write16(", "extra_off(); mem_write16("},
};
// code run at a function's entry: the port's own, in the place of the function's
static Hook k_entry_hooks[] = {
    // the memory for what is loaded is the port's to give (game/battle/memory/battle_storage.cpp)
    {"SYS", 0x8003D3B4u, "storage_begin(c); return;"},
    {"SYS", 0x8003D44Cu, "storage_take(c); return;"},
    {"SYS", 0x8003D5C4u, "storage_give_back(c); return;"},
    {"SYS", 0x8003D754u, "storage_mark(c); return;"},
    {"SYS", 0x8003D7B4u, "storage_back_to_mark(c); return;"},
    // the game's files come from game_data/ (game/data/disc_files.cpp), never from the disc
    {"SYS", 0x8003D234u, "game_file_load(c); return;"},
};
// Tables with room for four, moved to free RAM (layout: game/battle/teams/six.cpp): in every function that holds one of `at`,
// "register + imm" (the table's address, its upper half in the register) becomes the new address.
static const MoveImm k_move_imm[] = {
    {0, -13224, 0x8000A400u}, {0, -13054, 0x8000A4AAu}, {0, -13204, 0x8000A414u},              // players
};
static Move k_moves[] = {
    {"SYS", 0, {0x8003A9ECu, 0x8003A9F8u, 0x8003AA20u, 0x8003AAFCu}},
};
