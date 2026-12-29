// ground_level.cpp - the rewrite, family OURS_GROUND: a level is read from the disc (ground.h): its pictures, its models, what it says of
// the battle, its ground. The level editor's docs/FORMATS.md describes the files.
#include "game/battle/memory/battle_storage.h"
#include "game/data/disc_files.h"
#include "game/battle/models/figures.h"
#include "game/battle/models/models.h"
#include "game/battle/pictures/thing_pictures.h"
#include "ground_load.h"
#include "level.h"

namespace terrain {
namespace {

// What a level's file holds, in this order
enum Part : u32 { TILES, PICTURES, MODELS, LEVEL, TERRAIN, OUTLINES, KINDS_OF_GROUND };

// That of a row of a file of several parts (parted_file)
thing_pictures::InFile picture_in(u32 file, u32 number) {
    const u32 row = parted_file::row(file, number);
    return {parted_file::part(file, number), parted_file::bytes(row), row};
}

void add_pictures(CPU* c, u32 file) {
    const u32 count = parted_file::count(file);
    for (u32 i = 0; i < count; i++) thing_pictures::add(c, picture_in(file, i), thing_pictures::SeeThrough::AS_IN_FILE);
}

// The big picture that the squares of the ground take theirs from. It has a name and a place of its own -> its number
u32 add_tiles(CPU* c, u32 file) {
    const u32 NAME = ra(0x80054204u), PLACE = ra(0x800541FCu);
    thing_pictures::InFile tiles = picture_in(file, TILES);
    tiles.name_at = NAME;
    return thing_pictures::add(c, tiles, thing_pictures::SeeThrough::EVERY_COLOUR, {false, PLACE});
}

void add_models(CPU* c, u32 models) {
    const u32 WITH_EVERY_MESH = ra(0x800BD970u);       // set: the models that are read keep what they look like in ruins
    mem_write32(WITH_EVERY_MESH, 1);
    const u32 count = parted_file::count(models);
    for (u32 i = 0; i < count; i++) figures::add_model(models::read_model(c, parted_file::part(models, i)));
    mem_write32(WITH_EVERY_MESH, 0);
}

u32 copy_to_stay(u32 file, u32 the_record) {
    const u32 bytes = parted_file::bytes(the_record), copy = battle_storage::take(bytes);
    copy_words(copy, file + parted_file::begins(the_record), (bytes + 3) / 4);
    return copy;
}

} // namespace

void read_level(CPU* c, s32 file_number) {
    const u32 ROUTINE_FIND_PICTURE = ra(0x8004126Cu);  // (its name, 1: it may be lacking) -> it, 0 none
    const u32 NAME_OF_PAD_COLOURS = ra(0x800541F0u);
    const u32 LEVEL_FILE = ra(0x800BE004u);
    mem_write32(FIRST_PALETTE, palette::number(palette_of(c, call_game(c, ROUTINE_FIND_PICTURE, NAME_OF_PAD_COLOURS, 0))));

    const u32 file = load_disc_file((u32)file_number, battle_storage::ABOVE);
    const u32 tiles = add_tiles(c, file);
    add_pictures(c, parted_file::part(file, PICTURES));
    add_models(c, parted_file::part(file, MODELS));
    mem_write32(LEVEL_FILE, copy_to_stay(file, parted_file::row(file, LEVEL)));

    // What was read so far is not needed any more: the records of the rest move up to just before the terrain, and the memory
    // before them is given back
    const u32 record_bytes = parted_file::count(file) * parted_file::ROW_BYTES, terrain_file = parted_file::part(file, TERRAIN);
    const u32 records = terrain_file - record_bytes;
    copy_words(records, parted_file::row(file, TERRAIN), record_bytes / 4);
    battle_storage::begin_last_at(records);
    const auto moved_record = [&](Part part) { return records + (part - TERRAIN) * parted_file::ROW_BYTES; };

    const u32 outlines = copy_to_stay(file, moved_record(OUTLINES));
    load_terrain(c, terrain_file, tiles & 0xFFFF);
    const u32 kinds = moved_record(KINDS_OF_GROUND);
    load_kinds(file + parted_file::begins(kinds), parted_file::bytes(kinds));
    six_more_land(c);
    level::read_outlines(outlines);
}

// ---------------------------------------------------------------- still called by their addresses (recomp/ground.inc)
void read_level(CPU* c) { read_level(c, (s16)c->r[4]); }                                                     // ENG 800A7CEC

} // namespace terrain
