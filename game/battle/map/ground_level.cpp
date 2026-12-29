// ground_level.cpp - a level is read from the disc (ground.h): its pictures, its models, what it says of
// the battle, its ground. The level editor's docs/FORMATS.md describes the files.
#include "game/battle/memory/battle_storage.h"
#include "game/data/disc_files.h"
#include "game/data/ground_pictures.h"
#include "game/battle/models/figures.h"
#include "game/battle/models/models.h"
#include "game/battle/pictures/thing_pictures.h"
#include "ground_load.h"
#include "ground_look.h"
#include "level.h"
#include <algorithm>

namespace terrain {
namespace {

// What a level's file holds, in this order
enum Part : u32 { TILES, PICTURES, MODELS, LEVEL, TERRAIN, OUTLINES, KINDS_OF_GROUND };

// That of a row of a file of several parts (parted_file)
thing_pictures::InFile picture_in(u32 file, u32 number) {
    const u32 row = parted_file::row(file, number);
    return {parted_file::part(file, number), parted_file::bytes(row), row};
}

void add_pictures(u32 file) {
    const u32 count = parted_file::count(file);
    for (u32 i = 0; i < count; i++) thing_pictures::add(picture_in(file, i), thing_pictures::SeeThrough::AS_IN_FILE);
}

ground_pictures::Known s_known;                        // that the ground shows; empty: the level has pictures of its own

// What the squares of the ground take their pictures from (ground_pictures.h). It has a name and a place of its own
void add_tiles(u32 file) {
    constexpr disc_pictures::Place BELOW_THE_OTHERS = {2560, 256};
    const u32 NAME = ra(0x80054204u);
    thing_pictures::InFile tiles = picture_in(file, TILES);
    s_known = ground_pictures::read(g_ram + (tiles.at & RAM_MASK), std::min(tiles.bytes, RAM_BYTES - (tiles.at & RAM_MASK)));
    tiles.name_at = NAME;
    thing_pictures::add(tiles, thing_pictures::SeeThrough::EVERY_COLOUR, BELOW_THE_OTHERS);
}

void add_models(u32 models) {
    const u32 WITH_EVERY_MESH = ra(0x800BD970u);       // set: the models that are read keep what they look like in ruins
    mem_write32(WITH_EVERY_MESH, 1);
    const u32 count = parted_file::count(models);
    for (u32 i = 0; i < count; i++) figures::add_model(models::read_model(parted_file::part(models, i)));
    mem_write32(WITH_EVERY_MESH, 0);
}

u32 copy_to_stay(u32 file, u32 the_record) {
    const u32 bytes = parted_file::bytes(the_record), copy = battle_storage::take(bytes);
    copy_words(copy, file + parted_file::begins(the_record), (bytes + 3) / 4);
    return copy;
}

} // namespace

const ground::KnownTile* known_picture(u32 place) { return place < s_known.size() ? s_known[place] : nullptr; }

void read_level(CPU* c, s32 file_number) {
    const u32 LEVEL_FILE = ra(0x800BE004u);
    const u32 file = load_disc_file((u32)file_number, battle_storage::ABOVE);
    add_tiles(file);
    add_pictures(parted_file::part(file, PICTURES));
    add_models(parted_file::part(file, MODELS));
    mem_write32(LEVEL_FILE, copy_to_stay(file, parted_file::row(file, LEVEL)));

    // What was read so far is not needed any more: the records of the rest move up to just before the terrain, and the memory
    // before them is given back
    const u32 record_bytes = parted_file::count(file) * parted_file::ROW_BYTES, terrain_file = parted_file::part(file, TERRAIN);
    const u32 records = terrain_file - record_bytes;
    copy_words(records, parted_file::row(file, TERRAIN), record_bytes / 4);
    battle_storage::begin_last_at(records);
    const auto moved_record = [&](Part part) { return records + (part - TERRAIN) * parted_file::ROW_BYTES; };

    const u32 outlines = copy_to_stay(file, moved_record(OUTLINES));
    load_terrain(c, terrain_file);
    const u32 kinds = moved_record(KINDS_OF_GROUND);
    load_kinds(file + parted_file::begins(kinds), parted_file::bytes(kinds));
    six_more_land();
    level::read_outlines(outlines);
}

// ---------------------------------------------------------------- as the game called them, with their arguments in the registers (game/tests)
void read_level(CPU* c) { read_level(c, (s16)c->r[4]); }                                                     // ENG 800A7CEC

} // namespace terrain
