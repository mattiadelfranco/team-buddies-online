// ground_level.cpp - the rewrite, family OURS_GROUND: a level is read from the disc (ground.h): its pictures, its models, what it says of
// the battle, its ground. The level editor's docs/FORMATS.md describes the files.
#include "ground_load.h"

namespace terrain {
namespace {

// What a level's file holds, in this order
enum Part : u32 { TILES, PICTURES, MODELS, LEVEL, TERRAIN, OUTLINES, KINDS_OF_GROUND };

const u32 ROUTINE_ADD_PICTURE = ra(0x80040BE4u);       // (-> its file, its name, how, -> where it must be in the video memory, 1: whole) -> its number
u32 add_picture(CPU* c, u32 file, u32 name, u32 how, u32 where, u32 whole) {
    return shots::call_game(c, ROUTINE_ADD_PICTURE, {file, name, how, where, whole});
}

// Read again until it is right: the disc can fail
u32 read_level_file(CPU* c, u32 number) {
    const u32 ROUTINE_READ_FILE = ra(0x8003D0CCu);     // (which of the disc's files, at which end of the memory) -> where it is
    const u32 ROUTINE_END_LOADING = ra(0x8003D084u);   // (): waits until it is there
    const u32 ROUTINE_GIVE_BACK = ra(0x8003D5C4u);     // (memory, which end)
    for (;;) {
        const u32 file = shots::call_game(c, ROUTINE_READ_FILE, number, FOR_LOADING);
        shots::call_game(c, ROUTINE_END_LOADING);
        if (parted_file::mark(parted_file::part(file, PICTURES)) == parted_file::MARK && parted_file::mark(parted_file::part(file, MODELS)) == parted_file::MARK) return file;
        shots::call_game(c, ROUTINE_GIVE_BACK, file, FOR_LOADING);
    }
}

void add_pictures(CPU* c, u32 pictures) {
    constexpr u32 HOW = 2;                             // small ones are put together, several where a large one would go
    const u32 count = parted_file::count(pictures);
    for (u32 i = 0; i < count; i++) add_picture(c, parted_file::part(pictures, i), parted_file::row(pictures, i), HOW, 0, 0);
}

void add_models(CPU* c, u32 models) {
    const u32 ROUTINE_READ_MODEL = ra(0x8009EA9Cu);    // (-> its file, 0, 0) -> it
    const u32 ROUTINE_ADD_MODEL = ra(0x800AD75Cu);     // (a model): it can be found by its name
    const u32 WITH_EVERY_MESH = ra(0x800BD970u);       // set: the models that are read keep what they look like in ruins
    mem_write32(WITH_EVERY_MESH, 1);
    const u32 count = parted_file::count(models);
    for (u32 i = 0; i < count; i++) shots::call_game(c, ROUTINE_ADD_MODEL, shots::call_game(c, ROUTINE_READ_MODEL, parted_file::part(models, i), 0, 0));
    mem_write32(WITH_EVERY_MESH, 0);
}

u32 copy_to_stay(CPU* c, u32 file, u32 the_record) {
    const u32 bytes = parted_file::bytes(the_record), copy = take(c, bytes, TO_STAY);
    copy_words(copy, file + parted_file::begins(the_record), (bytes + 3) / 4);
    return copy;
}

} // namespace

// ENG 800A7CEC (which of the disc's files): the level of a battle
void read_level(CPU* c) {
    const u32 ROUTINE_FIND_PICTURE = ra(0x8004126Cu);  // (its name, 1: it may be lacking) -> it, 0 none
    const u32 NAME_OF_PAD_COLOURS = ra(0x800541F0u), NAME_OF_TILES = ra(0x80054204u), WHERE_TILES_GO = ra(0x800541FCu);
    const u32 LEVEL_FILE = ra(0x800BE004u);
    const u32 number = (u32)(s32)(s16)c->r[4];
    mem_write32(FIRST_PALETTE, palette::number(palette_of(c, shots::call_game(c, ROUTINE_FIND_PICTURE, NAME_OF_PAD_COLOURS, 0))));

    const u32 file = read_level_file(c, number);
    const u32 tiles = add_picture(c, parted_file::part(file, TILES), NAME_OF_TILES, 0, WHERE_TILES_GO, 1);
    add_pictures(c, parted_file::part(file, PICTURES));
    add_models(c, parted_file::part(file, MODELS));
    mem_write32(LEVEL_FILE, copy_to_stay(c, file, parted_file::row(file, LEVEL)));

    // What was read so far is not needed any more: the records of the rest move up to just before the terrain, and the memory
    // before them is given back
    const u32 ROUTINE_GIVE_BACK_START = ra(0x8003D6FCu);    // (memory taken for loading, where it begins from now on)
    const u32 record_bytes = parted_file::count(file) * parted_file::ROW_BYTES, terrain_file = parted_file::part(file, TERRAIN);
    const u32 records = terrain_file - record_bytes;
    copy_words(records, parted_file::row(file, TERRAIN), record_bytes / 4);
    shots::call_game(c, ROUTINE_GIVE_BACK_START, file, records);
    const auto moved_record = [&](Part part) { return records + (part - TERRAIN) * parted_file::ROW_BYTES; };

    const u32 outlines = copy_to_stay(c, file, moved_record(OUTLINES));
    load_terrain(c, terrain_file, tiles & 0xFFFF);
    const u32 kinds = moved_record(KINDS_OF_GROUND);
    load_kinds(c, file + parted_file::begins(kinds), parted_file::bytes(kinds));
    six_more_land(c);
    const u32 ROUTINE_READ_OUTLINES = ra(0x80081DDCu); // (-> the file of the outlines), level_ways.cpp
    shots::call_game(c, ROUTINE_READ_OUTLINES, outlines);
}

} // namespace terrain
