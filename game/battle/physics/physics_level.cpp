// physics_level.cpp - the rewrite, family OURS_PHYSICS: the bodies that the level's things have beyond their own. Whoever made a
// house gave some parts of its mesh a name that says for what shape they stand: each becomes a part of the house's body.
// Each routine here stands for one of the game's (recomp/physics.inc) and leaves the same memory, the game's mistakes
// included: online play and the recorded results depend on every number.
#include "physics.h"
#include "game/recompiled/region.h"
#include <algorithm>
#include <cstdlib>

namespace physics {
namespace {

using shots::call_game;
using shots::vector_at;

constexpr u32 LONGEST_NAME = 32;
constexpr u32 LAST_OF_LEVEL = 1;                                 // body_end's bit: the body goes back to those of the level

const u32 ROUTINE_MEMORY = ra(0x8003D44Cu);                      // (bytes, 0, -> a name): memory for this battle
const u32 ROUTINE_SHRINK_MEMORY = ra(0x8003D68Cu);               // (the last memory given, bytes): it keeps no more than those
const u32 NAME_OF_MEMORY = ra(0x8005370Cu);

const u32 BODIES_USED = ra(0x800BFEC4u);                         // how many of the level's bodies are taken
const u32 BODIES = ra(0x800BFEC8u);                              // -> the first. The game looks nowhere whether one is left
constexpr u32 BODIES_MOST = 290;
constexpr u32 BEFORE_BODIES = 8;                                 // bytes, of which the first four say how many there are

// What the name of a part of a mesh has in it for each shape, in the order in which the game looks
struct NamedShape { u32 name, shape; };
const NamedShape NAMED_SHAPES[] = {
    {ra(0x80053720u), body::BOX},
    {ra(0x80053728u), body::PILLAR},
    {ra(0x80053730u), body::BALL},
};

u32 take_body() {
    const u32 used = mem_read32(BODIES_USED);
    mem_write32(BODIES_USED, used + 1);
    return mem_read32(BODIES) + used * body::SIZE;
}

void give_back(u32 the_body) {
    const u32 used = mem_read32(BODIES_USED);
    const u32 last = mem_read32(BODIES) + (used - 1) * body::SIZE;
    if (the_body == last) mem_write32(BODIES_USED, used - 1);
}

// A mistake of the game's, kept: a letter that does not fit is not tried again as the first, so AAB is not found in AAAB
bool has_within(u32 longer, u32 name) {
    u32 fitting = 0;                                             // letters of the name found so far, one after the other
    for (u32 i = 0; i < LONGEST_NAME; i++) {
        const bool fits = mem_read8(name + fitting) == mem_read8(longer + i);
        fitting = fits ? fitting + 1 : 0;
        if (fits && !mem_read8(name + fitting)) return true;
    }
    return false;
}

// How far something goes along x, y and z
struct Bounds {
    Vector low_corner, high_corner;
    Vector size() const { return {abs(high_corner.x - low_corner.x), abs(high_corner.y - low_corner.y), abs(high_corner.z - low_corner.z)}; }
    Vector middle() const {
        return {(low_corner.x + high_corner.x) / 2, (low_corner.y + high_corner.y) / 2, (low_corner.z + high_corner.z) / 2};
    }
};

void set_radius(u32 the_body, s32 radius) {
    body::radius.set(the_body, (u16)radius);
    body::radius_squared.set(the_body, (u32)(u16)radius * (u16)radius);
}

void set_shape(CPU* c, u32 the_body, u32 shape, const Bounds& bounds) {
    const Vector size = bounds.size();
    body::shape.set(the_body, shape);
    if (shape == body::BOX) {
        set_box(c, the_body, (u32)size.x, (u32)size.y, (u32)size.z);
    } else if (shape == body::PILLAR) {
        set_radius(the_body, std::max(size.x / 2, size.z / 2));
        body::pillar_height.set(the_body, (u16)size.y);
    } else {
        // a mistake of the game's, kept: right only for a ball around the middle of the whole mesh
        set_radius(the_body, std::min(abs(bounds.low_corner.x), abs(bounds.low_corner.z)));
    }
    shots::write_vector(the_body + body::OFFSET, bounds.middle());
    mem_write16(the_body + body::OFFSET + position::half_6.offset, 0);   // the game copies two bytes there that it never filled
}

// The shape a part of a mesh stands for, NONE when it does not
u32 shape_of_part(u32 part) {
    if (!mesh_part::half_50(part)) return body::NONE;
    for (const NamedShape& named : NAMED_SHAPES)
        if (has_within(part + mesh_part::NAME, named.name)) return named.shape;
    return body::NONE;
}

}  // namespace

// ENG 80081480 (): makes room for the level's bodies. -> 1
u32 level_bodies_begin(CPU* c) {
    mem_write32(BODIES_USED, 0);
    const u32 memory = call_game(c, ROUTINE_MEMORY, BEFORE_BODIES + BODIES_MOST * body::SIZE, 0, NAME_OF_MEMORY);
    mem_write32(memory, BODIES_MOST);
    const u32 first = memory + BEFORE_BODIES;
    for (u32 i = 0; i < BODIES_MOST; i++) make_new(first + i * body::SIZE);
    mem_write32(BODIES, first);
    return 1;
}

// ENG 8008152C (): the level is there: of that room only what is taken stays, and one more
void level_bodies_shrink(CPU* c) {
    const u32 kept = mem_read32(BODIES_USED) + 1;
    call_game(c, ROUTINE_SHRINK_MEMORY, mem_read32(BODIES) - BEFORE_BODIES, BEFORE_BODIES + kept * body::SIZE);
}

// ENG 80081508 (): -> a body from those kept for the level's things
u32 body_of_level(CPU*) { return take_body(); }

// ENG 8007CBDC (body, bits): the end of a body. With LAST_OF_LEVEL its place is free again, if it was the last one taken
void body_end(CPU* c) {
    if (c->r[5] & LAST_OF_LEVEL) give_back(c->r[4]);
}

// ENG 80081598 (-> a name, -> a longer one of at most 32 letters): -> 1 if the longer one has the name in it
u32 name_within(CPU* c) { return has_within(c->r[5], c->r[4]); }

// ENG 800815E8 (thing, which mesh of its model): makes its body from the parts of the mesh that stand for a shape. -> 1 if there
// are any. One alone is the whole body; of more the body is a box around the whole mesh, and they are its parts
u32 body_of_mesh(CPU* c) {
    const u32 one = c->r[4], which = c->r[5];
    const u32 whole = one + thing::BODY;
    const u32 its_model = figure::model(thing::skeleton(one));
    const u32 its_mesh = model::mesh_at(its_model, which);
    const auto bounds_at = [](const Fields<s16>& most, const Fields<s16>& least, u32 at) {
        return Bounds{shots::get(most, at), shots::get(least, at)};
    };

    u32 made = 0, last = whole;
    for (s32 i = 0; i < mesh::part_count(its_mesh); i++) {
        const u32 part = mesh::parts(its_mesh) + (u32)i * mesh_part::SIZE;
        const u32 shape = shape_of_part(part);
        if (shape == body::NONE) continue;
        const u32 added = take_body();
        make_new(added);
        body::next.set(last, added);
        set_shape(c, added, shape, bounds_at(mesh_part::low_corner, mesh_part::high_corner, part));
        body::thing.set(added, one);
        last = added;
        made++;
    }
    body::next.set(last, 0);
    if (!made) return 0;
    if (made == 1) {
        for (u32 i = 0; i < body::SIZE; i += 4) mem_write32(whole + i, mem_read32(last + i));
        give_back(last);
        return 1;
    }
    set_shape(c, whole, body::BOX, bounds_at(mesh::low_corner, mesh::high_corner, its_mesh));
    body::thing.set(whole, one);
    return 1;
}

}  // namespace physics
