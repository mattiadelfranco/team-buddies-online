// models_clips.cpp - the rewrite, family OURS_MODELS: the clips and gaits of a battle, which its movesets and weapons share.
// Each kind has a list of places (game_list) and its records in one piece of memory.
#include "models.h"
#include "game/battle/memory/lists.h"

namespace models {
namespace {

constexpr u32 CLIPS = 250, GAITS = 45;
const u32 CLIP_LIST = ra(0x800BCAECu), GAIT_LIST = ra(0x800BCB04u);        // game_list
const u32 CLIP_RECORDS = ra(0x800BFFE4u), GAIT_RECORDS = ra(0x800BFFE8u);  // -> the first

const u32 OTHER_UNIT_POSES = ra(0x800BCB20u), LAST_POSES = ra(0x800BCB28u);   // as FIRST_UNIT_POSES
const u32 POSE_FILE_COUNT = ra(0x800BE728u), POSE_FILES = ra(0x800BFFECu);    // -> each of them
constexpr u32 MOST_POSE_FILES = 55;

const u32 ROUTINE_TAKE_MEMORY = ra(0x8003D44Cu);   // (bytes, which end of it, a name) -> memory until the battle ends
const u32 ROUTINE_FORGET_ROWS = ra(0x80074834u);   // (a list): it has no rows yet

u32 with_place(u32 list, u32 records, u32 size, const Field<s16>& place) {
    const u32 taken = lists::take(list), record = mem_read32(records) + taken * size;
    place.set(record, (s16)taken);
    return record;
}

} // namespace

u32 take_clip() {
    const u32 made = with_place(CLIP_LIST, CLIP_RECORDS, clip::SIZE, clip::place);
    clip::next.set(made, 0);
    return made;
}

u32 take_gait() {
    const u32 made = with_place(GAIT_LIST, GAIT_RECORDS, gait::SIZE, gait::place);
    gait::next.set(made, 0);
    return made;
}

// ENG 80096754 (), as the game's code comes into memory
void forget_lists(CPU* c) {
    shots::call_game(c, ROUTINE_FORGET_ROWS, CLIP_LIST);
    shots::call_game(c, ROUTINE_FORGET_ROWS, GAIT_LIST);
}

// ENG 800960B4 () -> 1
u32 lay_out_lists(CPU*) {
    lists::lay_out_list(CLIP_LIST, CLIPS);
    lists::lay_out_list(GAIT_LIST, GAITS);
    return 1;
}

// ENG 800960EC () -> 1: memory for them, and no pose file is there yet
u32 make_room(CPU* c) {
    const u32 clips = shots::call_game(c, ROUTINE_TAKE_MEMORY, CLIPS * clip::SIZE);
    for (u32 i = 0; i < CLIPS; i++) clip::next.set(clips + i * clip::SIZE, 0);
    mem_write32(CLIP_RECORDS, clips);
    const u32 gaits = shots::call_game(c, ROUTINE_TAKE_MEMORY, GAITS * gait::SIZE);
    for (u32 i = 0; i < GAITS; i++) gait::next.set(gaits + i * gait::SIZE, 0);
    mem_write32(GAIT_RECORDS, gaits);

    constexpr u32 NOT_YET = 0xFFFFFFFF;
    for (const u32 first : {FIRST_UNIT_POSES, OTHER_UNIT_POSES, FIRST_WEAPON_POSES, LAST_POSES}) mem_write32(first, NOT_YET);
    mem_write32(POSE_FILE_COUNT, 0);
    for (u32 i = 0; i < MOST_POSE_FILES; i++) mem_write32(POSE_FILES + i * 4, 0);
    return 1;
}

// ENG 800961D4 () and 8009623C () -> one that was free; what comes after it is still what it was
u32 new_clip(CPU*) { return with_place(CLIP_LIST, CLIP_RECORDS, clip::SIZE, clip::place); }
u32 new_gait(CPU*) { return with_place(GAIT_LIST, GAIT_RECORDS, gait::SIZE, gait::place); }

// ENG 80096284 (a gait)
void free_gait(CPU* c) { lists::give_back(GAIT_LIST, (u32)gait::place(c->r[4])); }

} // namespace models
