// models_clips.cpp - the rewrite, family OURS_MODELS: the clips and gaits of a battle, which its movesets and weapons share.
// Each kind has a list of places (game_list) and its records in one piece of memory.
#include "game/battle/memory/battle_storage.h"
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

u32 with_place(u32 list, u32 records, u32 size, const Field<s16>& place) {
    const u32 taken = lists::take(list), record = mem_read32(records) + taken * size;
    place.set(record, (s16)taken);
    return record;
}

// One that was free; what comes after it is still what it was
u32 any_free_clip() { return with_place(CLIP_LIST, CLIP_RECORDS, clip::SIZE, clip::place); }
u32 any_free_gait() { return with_place(GAIT_LIST, GAIT_RECORDS, gait::SIZE, gait::place); }

} // namespace

u32 take_clip() {
    const u32 made = any_free_clip();
    clip::next.set(made, 0);
    return made;
}

u32 take_gait() {
    const u32 made = any_free_gait();
    gait::next.set(made, 0);
    return made;
}

void forget_lists() {
    lists::forget_rows_of(CLIP_LIST);
    lists::forget_rows_of(GAIT_LIST);
}

void lay_out_lists() {
    lists::lay_out_list(CLIP_LIST, CLIPS);
    lists::lay_out_list(GAIT_LIST, GAITS);
}

void make_room() {
    const u32 clips = battle_storage::take(CLIPS * clip::SIZE);
    for (u32 i = 0; i < CLIPS; i++) clip::next.set(clips + i * clip::SIZE, 0);
    mem_write32(CLIP_RECORDS, clips);
    const u32 gaits = battle_storage::take(GAITS * gait::SIZE);
    for (u32 i = 0; i < GAITS; i++) gait::next.set(gaits + i * gait::SIZE, 0);
    mem_write32(GAIT_RECORDS, gaits);

    constexpr u32 NOT_YET = 0xFFFFFFFF;
    for (const u32 first : {FIRST_UNIT_POSES, OTHER_UNIT_POSES, FIRST_WEAPON_POSES, LAST_POSES}) mem_write32(first, NOT_YET);
    mem_write32(POSE_FILE_COUNT, 0);
    for (u32 i = 0; i < MOST_POSE_FILES; i++) mem_write32(POSE_FILES + i * 4, 0);
}

void free_gait(u32 one) { lists::give_back(GAIT_LIST, (u32)gait::place(one)); }

// ---------------------------------------------------------------- still called by their addresses (recomp/models.inc)
void forget_lists(CPU*) { forget_lists(); }               // ENG 80096754
u32 lay_out_lists(CPU*) { lay_out_lists(); return 1; }    // ENG 800960B4
u32 make_room(CPU*) { make_room(); return 1; }            // ENG 800960EC
u32 new_clip(CPU*) { return any_free_clip(); }                // ENG 800961D4
u32 new_gait(CPU*) { return any_free_gait(); }                // ENG 8009623C
void free_gait(CPU* c) { free_gait(c->r[4]); }            // ENG 80096284

} // namespace models
