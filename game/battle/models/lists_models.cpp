// lists_models.cpp - the rewrite, family OURS_LISTS: the models of a battle. As a battle is loaded they come from the disc one
// after the other, each with a name, and are numbered as they come. Things do not know those numbers: for each kind of thing
// (weapons, crates, vehicles ...) a row says which model belongs to the first of that kind, to the second and so on, filled
// by the models' names.
//
// Each routine here stands for one of the game's (recomp/lists.inc) and leaves the same memory.
#include "game/battle/memory/battle_storage.h"
#include "game/battle/memory/lists.h"
#include "figures.h"
#include "models.h"
#include "game/recompiled/region.h"
#include <string>

namespace figures {

using lists::call_game;

namespace {

const u32 MODEL_COUNT = ra(0x800C05D4u);           // u16
const u32 MODELS = ra(0x800BE0E4u);                // -> each model, by its number; 0 none
const u32 MODEL_ROWS = ra(0x800BE56Cu);            // for each kind of thing -> its row of numbers of models, s16; 0 none

const u32 ROUTINE_READ_FILE = ra(0x8003D234u);     // (which of the disc's files, at which end of the memory) -> where it will be
const u32 ROUTINE_END_LOADING = ra(0x8003D084u);   // (): waits until it is there
const u32 ROUTINE_MAKE_MODEL = ra(0x8009EA9Cu);    // (a model as the disc has it, nothing, 0) -> the model
const u32 ROUTINE_COLOURS = ra(0x800413A4u);       // (a named_picture) -> its colour_table, 0 none

s16 number_of_model(u32 kind, u32 which) {
    const u32 row = mem_read32(MODEL_ROWS + kind * 4);
    return row ? (s16)mem_read16(row + which * 2) : NO_MODEL;
}

// A name as the models have theirs, in capital letters
std::string name_at(u32 address) {
    std::string name;
    while (name.size() < model::NAME_BYTES) {
        const char letter = (char)mem_read8(address + (u32)name.size());
        if (!letter) break;
        name += letter;
    }
    return name;
}

std::string in_capitals(std::string name) {
    for (char& letter : name)
        if (letter >= 'a' && letter <= 'z') letter = (char)(letter - 'a' + 'A');
    return name;
}

// ---------------------------------------------------------------- a copy of a model
u32 bytes_of_parts(u32 a_mesh) { return (u32)(u16)mesh::part_count(a_mesh) * mesh_part::SIZE; }

u32 bytes_of_model(u32 a_model) {
    const u32 meshes = model::mesh_count(a_model);
    u32 bytes = model::HEAD + meshes * 4;
    for (u32 i = 0; i < meshes; i++) bytes += mesh::HEAD + bytes_of_parts(model::mesh_at(a_model, i));
    return bytes;
}

// The shapes of the parts stay those of the first; only what is said of each part is there twice
void copy_model(u32 copy, u32 a_model) {
    const u32 meshes = model::mesh_count(a_model);
    models::copy_words(copy, a_model, model::HEAD + meshes * 4);
    u32 next = copy + model::HEAD + meshes * 4;
    for (u32 i = 0; i < meshes; i++) {
        const u32 from = model::mesh_at(a_model, i), a_mesh = next, parts = a_mesh + mesh::HEAD;
        mem_write32(model::mesh.at(copy) + i * 4, a_mesh);
        models::copy_words(a_mesh, from, mesh::HEAD);
        mesh::parts.set(a_mesh, parts);
        models::copy_words(parts, mesh::parts(from), bytes_of_parts(from));
        next = parts + bytes_of_parts(from);
    }
}

void put_picture_on_model(CPU* c, u32 a_model, u32 picture) {
    for (u32 i = 0; i < model::mesh_count(a_model); i++) {
        const u32 a_mesh = model::mesh_at(a_model, i);
        for (u32 number = 0; number < (u16)mesh::part_count(a_mesh); number++)
            models::put_picture(mesh::parts(a_mesh) + number * mesh_part::SIZE, picture, picture ? call_game(c, ROUTINE_COLOURS, picture) : 0);
    }
}

// The colour tables of the video memory lie one over the other: so many further down are other colours of the same picture
void change_colours(u32 a_mesh, s16 tables) {
    constexpr u32 NEXT_TABLE = 64;                 // in colour_table::code
    for (u32 number = 0; number < (u16)mesh::part_count(a_mesh); number++) {
        const u32 part = mesh::parts(a_mesh) + number * mesh_part::SIZE;
        if (mesh_part::half_50(part)) mesh_part::picture_palette.set(part, (u16)(mesh_part::picture_palette(part) + (u32)tables * NEXT_TABLE));
    }
}

// The game's routine tells both the number, which it writes, and the model
u32 find_model_and_tell(u32 name, u32 number_at) {
    const s16 number = find_model(name);
    mem_write16(number_at, (u16)number);
    return model_numbered(number);
}

} // namespace

s16 add_model(u32 a_model) {
    const u32 number = mem_read16(MODEL_COUNT);
    mem_write16(MODEL_COUNT, (u16)(number + 1));
    mem_write32(MODELS + (u32)(s16)number * 4, a_model);
    return (s16)number;
}

s16 find_model(u32 name) {
    const std::string wanted = in_capitals(name_at(name));
    for (u32 number = 0; number < mem_read16(MODEL_COUNT); number++) {
        const u32 a_model = mem_read32(MODELS + number * 4);
        if (a_model && name_at(a_model + model::NAME) == wanted) return (s16)number;
    }
    return NO_MODEL;
}

u32 model_numbered(s16 number) { return number == NO_MODEL ? 0 : mem_read32(MODELS + (u32)number * 4); }

u32 model_of(u32 kind, u32 which) { return model_numbered(number_of_model(kind, which)); }

s16 read_models(CPU* c, s16 which_file) {
    const u32 file = call_game(c, ROUTINE_READ_FILE, (u32)(s32)which_file, battle_storage::ABOVE);
    call_game(c, ROUTINE_END_LOADING);
    if (parted_file::mark(file) == parted_file::MARK) {
        for (u32 number = 0; number < parted_file::count(file); number++)
            add_model(call_game(c, ROUTINE_MAKE_MODEL, parted_file::part(file, number)));
    } else {
        add_model(call_game(c, ROUTINE_MAKE_MODEL, file));
    }
    battle_storage::give_back(file, battle_storage::ABOVE);
    return (s16)(mem_read16(MODEL_COUNT) - 1);
}

s16 add_copy(CPU* c, s16 number, u32 picture) {
    const u32 a_model = mem_read32(MODELS + (u32)(s32)number * 4);
    const u32 copy = battle_storage::take(bytes_of_model(a_model));
    copy_model(copy, a_model);
    put_picture_on_model(c, copy, picture);
    if (picture) {
        models::copy_words(copy + model::NAME, picture, mesh_part_file::PICTURE_BYTES);
        mem_write8(copy + model::NAME + mesh_part_file::PICTURE_BYTES, 0);
    }
    return add_model(copy);
}

void make_row(u32 kind, u16 count) {
    const u32 row = battle_storage::take(count * 2);
    for (u32 which = 0; which < count; which++) mem_write16(row + which * 2, (u16)NO_MODEL);
    mem_write32(MODEL_ROWS + kind * 4, row);
}

void fill_row(u32 kind, s16 which, u32 name) {
    const u32 row = mem_read32(MODEL_ROWS + kind * 4);
    mem_write16(row + (u32)(s32)which * 2, (u16)find_model(name));
}

void change_colours_of(u32 kind, u16 which, s16 tables) {
    const u32 a_model = model_of(kind, which);
    for (u32 i = 0; a_model && i < model::mesh_count(a_model); i++) change_colours(model::mesh_at(a_model, i), tables);
}

} // namespace figures

// ---------------------------------------------------------------- still called by their addresses (recomp/lists.inc)
namespace lists {

using namespace figures;

u32 models_read(CPU* c) { return (u32)(s32)read_models(c, (s16)c->r[4]); }   // ENG 800AD424
u32 model_copy(CPU* c) { return (u32)(s32)add_copy(c, (s16)c->r[4], c->r[5]); }   // ENG 800AD51C
u32 model_add(CPU* c) { return (u32)(s32)add_model(c->r[4]); }     // ENG 800AD75C
u32 model_find(CPU* c) { return find_model_and_tell(c->r[4], c->r[5]); }   // ENG 800AD790
u32 model_named(CPU* c) { return model_numbered(find_model(c->r[4])); }   // ENG 800AD874
u32 model_number_named(CPU* c) { return (u32)(s32)find_model(c->r[4]); }   // ENG 800AD894
void models_make_row(CPU* c) { make_row(c->r[4], (u16)c->r[5]); }  // ENG 800AD8B8
void models_fill_row(CPU* c) { fill_row(c->r[4], (s16)c->r[5], c->r[6]); }   // ENG 800AD934
void model_change_colours(CPU* c) { change_colours_of(c->r[4], (u16)c->r[5], (s16)c->r[6]); }   // ENG 800AD988
void mesh_change_colours(CPU* c) { change_colours(c->r[4], (s16)c->r[5]); }   // ENG 8009F584

} // namespace lists
