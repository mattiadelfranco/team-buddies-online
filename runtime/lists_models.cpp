// lists_models.cpp - the rewrite, family OURS_LISTS: the models of a battle. As a battle is loaded they come from the disc one
// after the other, each with a name, and are numbered as they come. Things do not know those numbers: for each kind of thing
// (weapons, crates, vehicles ...) a row says which model belongs to the first of that kind, to the second and so on, filled
// by the models' names.
//
// Each routine here stands for one of the game's (recomp/lists.inc) and leaves the same memory.
#include "lists.h"
#include "region.h"
#include <string>

namespace lists {
namespace {

const u32 MODEL_COUNT = ra(0x800C05D4u);           // u16
const u32 MODELS = ra(0x800BE0E4u);                // -> each model, by its number; 0 none
const u32 MODEL_ROWS = ra(0x800BE56Cu);            // for each kind of thing -> its row of numbers of models, s16; 0 none
constexpr s16 NO_MODEL = -1;

const u32 ROUTINE_READ_FILE = ra(0x8003D234u);     // (which of the disc's files, at which end of the memory) -> where it will be
const u32 ROUTINE_END_LOADING = ra(0x8003D084u);   // (): waits until it is there
const u32 ROUTINE_FREE_MEMORY = ra(0x8003D5C4u);   // (what was taken last at an end of the memory, which end)
const u32 ROUTINE_TAKE_MEMORY = ra(0x8003D44Cu);   // (bytes, at which end, its name) -> where it is
constexpr u32 FOR_BATTLE = 0, FOR_NOW = 1;         // the two ends of the memory
const u32 NAME_OF_COPY = ra(0x8005428Cu), NAME_OF_ROW = ra(0x800542A4u);   // texts, by which the game calls what it takes
const u32 ROUTINE_MAKE_MODEL = ra(0x8009EA9Cu);    // (a model as the disc has it, nothing, 0) -> the model
const u32 ROUTINE_COLOURS = ra(0x800413A4u);       // (a named_picture) -> its colour_table, 0 none

s16 number_of_model(u32 kind, u32 which) {
    const u32 row = mem_read32(MODEL_ROWS + kind * 4);
    return row ? (s16)mem_read16(row + which * 2) : NO_MODEL;
}

s16 add_model(u32 a_model) {
    const u32 number = mem_read16(MODEL_COUNT);
    mem_write16(MODEL_COUNT, (u16)(number + 1));
    mem_write32(MODELS + (u32)(s16)number * 4, a_model);
    return (s16)number;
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

s16 find_model(u32 name) {
    const std::string wanted = in_capitals(name_at(name));
    for (u32 number = 0; number < mem_read16(MODEL_COUNT); number++) {
        const u32 a_model = mem_read32(MODELS + number * 4);
        if (a_model && name_at(a_model + model::NAME) == wanted) return (s16)number;
    }
    return NO_MODEL;
}

u32 model_numbered(s16 number) { return number == NO_MODEL ? 0 : mem_read32(MODELS + (u32)number * 4); }

void copy_words(u32 to, u32 from, u32 bytes) {
    for (u32 i = 0; i < bytes; i += 4) mem_write32(to + i, mem_read32(from + i));
}

// ---------------------------------------------------------------- the pictures on a model
// Where a picture begins in its page, in its own dots
u16 place_in_page(u32 picture) {
    constexpr u32 PAGE_DOTS = 64;                  // a page is as wide, in dots of 16 bits
    const u32 across = named_picture::across(picture), in_page = across % PAGE_DOTS;
    switch (named_picture::depth(picture) & named_picture::DEPTH_BITS) {
        case 0: return (u16)(in_page * 4);
        case 1: return (u16)(in_page * 2);
        case 2: return (u16)in_page;
        default: return (u16)across;
    }
}

void put_picture_on_part(u32 part, u32 picture, u32 colours) {
    mesh_part::picture_palette.set(part, picture && colours ? colour_table::code(colours) : 0);
    mesh_part::picture_page.set(part, picture ? named_picture::page(picture) : 0);
    mesh_part::picture_place.set(part, picture ? (u16)((place_in_page(picture) & 0xFF) | named_picture::down(picture) << 8) : 0);
}

// ---------------------------------------------------------------- a copy of a model
u32 bytes_of_parts(u32 a_mesh) { return (u32)(u16)mesh::part_count(a_mesh) * mesh_part::SIZE; }

u32 bytes_of_model(u32 a_model) {
    const u32 meshes = model::mesh_count(a_model);
    u32 bytes = model::HEAD + meshes * 4;
    for (u32 i = 0; i < meshes; i++) bytes += mesh::SIZE + bytes_of_parts(model::mesh_at(a_model, i));
    return bytes;
}

// The shapes of the parts stay those of the first; only what is said of each part is there twice
void copy_model(u32 copy, u32 a_model) {
    const u32 meshes = model::mesh_count(a_model);
    copy_words(copy, a_model, model::HEAD + meshes * 4);
    u32 next = copy + model::HEAD + meshes * 4;
    for (u32 i = 0; i < meshes; i++) {
        const u32 from = model::mesh_at(a_model, i), a_mesh = next, parts = a_mesh + mesh::SIZE;
        mem_write32(model::mesh.at(copy) + i * 4, a_mesh);
        copy_words(a_mesh, from, mesh::SIZE);
        mesh::parts.set(a_mesh, parts);
        copy_words(parts, mesh::parts(from), bytes_of_parts(from));
        next = parts + bytes_of_parts(from);
    }
}

void put_picture_on_model(CPU* c, u32 a_model, u32 picture) {
    for (u32 i = 0; i < model::mesh_count(a_model); i++) {
        const u32 a_mesh = model::mesh_at(a_model, i);
        for (u32 number = 0; number < (u16)mesh::part_count(a_mesh); number++)
            put_picture_on_part(mesh::parts(a_mesh) + number * mesh_part::SIZE, picture, picture ? call_game(c, ROUTINE_COLOURS, picture) : 0);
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

} // namespace

u32 model_of(u32 kind, u32 which) { return model_numbered(number_of_model(kind, which)); }

// ENG 800AD75C (a model) -> the number it has from now on
u32 model_add(CPU* c) { return (u32)(s32)add_model(c->r[4]); }

// ENG 800AD424 (which of the disc's files) -> the number of its last model: reads the model that is in it, or all of them
u32 models_read(CPU* c) {
    const u32 file = call_game(c, ROUTINE_READ_FILE, (u32)(s16)c->r[4], FOR_NOW);
    call_game(c, ROUTINE_END_LOADING);
    if (parted_file::mark(file) == parted_file::MARK) {
        for (u32 number = 0; number < parted_file::count(file); number++)
            add_model(call_game(c, ROUTINE_MAKE_MODEL, parted_file::part(file, number)));
    } else {
        add_model(call_game(c, ROUTINE_MAKE_MODEL, file));
    }
    call_game(c, ROUTINE_FREE_MEMORY, file, FOR_NOW);
    return (u32)(s32)(s16)(mem_read16(MODEL_COUNT) - 1);
}

// ENG 800AD51C (the number of a model, a named_picture or 0) -> the number of its copy, which has that picture on all its parts
// and goes by the picture's name; with 0 it has none, and the name of the first
u32 model_copy(CPU* c) {
    const u32 a_model = mem_read32(MODELS + (u32)(s16)c->r[4] * 4), picture = c->r[5];
    const u32 copy = call_game(c, ROUTINE_TAKE_MEMORY, bytes_of_model(a_model), FOR_BATTLE, NAME_OF_COPY);
    copy_model(copy, a_model);
    put_picture_on_model(c, copy, picture);
    if (picture) {
        copy_words(copy + model::NAME, picture, named_picture::NAME_BYTES);
        mem_write8(copy + model::NAME + named_picture::NAME_BYTES, 0);
    }
    return (u32)(s32)add_model(copy);
}

// ENG 800AD790 (a name, where to write the number of the model that has it, NO_MODEL none does) -> that model, 0 none
u32 model_find(CPU* c) {
    const u32 answer = c->r[5];
    const s16 number = find_model(c->r[4]);
    mem_write16(answer, (u16)number);
    return model_numbered(number);
}

// ENG 800AD874 (a name) -> the model that has it, 0 none
u32 model_named(CPU* c) { return model_numbered(find_model(c->r[4])); }

// ENG 800AD894 (a name) -> the number of the model that has it, NO_MODEL none does
u32 model_number_named(CPU* c) { return (u32)(s32)find_model(c->r[4]); }

// ENG 800AD8B8 (a kind of thing, how many of that kind there are): its row, with no model for any of them yet
void models_make_row(CPU* c) {
    const u32 kind = c->r[4], count = (u16)c->r[5];
    const u32 row = call_game(c, ROUTINE_TAKE_MEMORY, count * 2, FOR_BATTLE, NAME_OF_ROW);
    for (u32 which = 0; which < count; which++) mem_write16(row + which * 2, (u16)NO_MODEL);
    mem_write32(MODEL_ROWS + kind * 4, row);
}

// ENG 800AD934 (a kind of thing, which of them, a name): it is drawn as the model of that name
void models_fill_row(CPU* c) {
    const u32 row = mem_read32(MODEL_ROWS + c->r[4] * 4), which = (u32)(s16)c->r[5];
    mem_write16(row + which * 2, (u16)find_model(c->r[6]));
}

// ENG 800AD988 (a kind of thing, which of them, how many colour tables further on): its model has those colours from now on
void model_change_colours(CPU* c) {
    const u32 a_model = model_of(c->r[4], (u16)c->r[5]);
    const s16 tables = (s16)c->r[6];
    for (u32 i = 0; a_model && i < model::mesh_count(a_model); i++) change_colours(model::mesh_at(a_model, i), tables);
}

// ENG 8009F584 (a mesh, how many colour tables further on)
void mesh_change_colours(CPU* c) { change_colours(c->r[4], (s16)c->r[5]); }

} // namespace lists
