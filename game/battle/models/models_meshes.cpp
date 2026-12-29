// models_meshes.cpp - the rewrite, family OURS_MODELS: a model from its file (mesh_file). A file has a mesh for each
// distance it is seen from, the finest first, and the game keeps only one of them; the scenery keeps two, whole and wrecked.
#include "game/battle/memory/battle_storage.h"
#include "game/battle/pictures/thing_pictures.h"
#include "figures.h"
#include "models.h"
#include "game/battle/maths/calculations.h"
#include "game/battle/buddies/units.h"
#include "game/recompiled/game_call.h"
#include <algorithm>

namespace models {
namespace {

const u32 WITH_EVERY_MESH = ra(0x800BD970u);       // not 0: what is read now are the models of the scenery (ground_level.cpp)
const u32 MATCH_SETUP = ra(0x8004B394u);           // namespace setup

u32 length(u32 marked) { return marked & ~1u; }

// ---------------------------------------------------------------- how far it goes
// A box by two of its corners, as a mesh and its parts keep it: up is negative, so the foot has the larger y
struct Box {
    Vector foot{32767, -32768, 32767}, top{-32768, 32767, -32768};

    void take_in(const Vector& one_foot, const Vector& one_top) {
        foot = {std::min(foot.x, one_foot.x), std::max(foot.y, one_foot.y), std::min(foot.z, one_foot.z)};
        top = {std::max(top.x, one_top.x), std::min(top.y, one_top.y), std::max(top.z, one_top.z)};
    }
    Vector middle() const { return {(foot.x + top.x) / 2, (foot.y + top.y) / 2, (foot.z + top.z) / 2}; }
};

// The box round a box that is turned and moved as the part is at rest
Box as_at_rest(u32 part, const Vector& foot, const Vector& top) {
    const u32 at_rest = part + mesh_part::AT_REST;
    const Vector middle = shots::get(mesh_part::middle, part);
    Box box;
    for (const s32 x : {foot.x, top.x})
        for (const s32 y : {foot.y, top.y})
            for (const s32 z : {foot.z, top.z}) {
                const auto along = [&](u32 row, s32 moved) {
                    const s32 turned = bone::turn(at_rest, row) * x + bone::turn(at_rest, row + 1) * y
                                     + bone::turn(at_rest, row + 2) * z;
                    return clamp_16(moved + (turned >> 12));
                };
                const Vector corner = {along(0, middle.x), along(3, middle.y), along(6, middle.z)};
                box.take_in(corner, corner);
            }
    return box;
}

void keep(const Box& box, u32 low_corner, u32 high_corner) {
    constexpr u32 AFTER_THREE = 6;                 // two bytes that are always 0
    shots::write_vector(low_corner, box.foot);
    mem_write16(low_corner + AFTER_THREE, 0);
    shots::write_vector(high_corner, box.top);
    mem_write16(high_corner + AFTER_THREE, 0);
}

// ---------------------------------------------------------------- a part
void set_picture(u32 part) {
    const u32 name = part + mesh_part::NAME;       // the name of its bone comes there afterwards
    mem_write8(name + mesh_part_file::PICTURE_BYTES, 0);
    put_picture(part, thing_pictures::find(thing_pictures::name_at(name)));
}

void set_place_at_rest(u32 part, u32 data) {
    using mesh_part_file::packed_place;
    const maths::BoneRest rest = figures::pose_of_file(packed_place(data, 0), packed_place(data, 1));
    shots::write_vector(mesh_part::angles.at(part, 0), rest.angles);
    shots::write_vector(mesh_part::middle.at(part, 0), rest.place);
    mesh_part::angles.set(part, 3, 0);
    mesh_part::middle.set(part, 3, 0);
    figures::lay_bone(part + mesh_part::AT_REST, rest);
}

void read_part(u32 part, u32 data) {
    set_place_at_rest(part, data);
    mesh_part::plain_colour.set(part, mesh_part_file::plain_colour(data));
    const Box box = as_at_rest(part, shots::get(mesh_part_file::low_corner, data), shots::get(mesh_part_file::high_corner, data));
    keep(box, mesh_part::low_corner.at(part, 0), mesh_part::high_corner.at(part, 0));

    copy_words(part + mesh_part::NAME, data + mesh_part_file::PICTURE, mesh_part_file::PICTURE_BYTES);
    set_picture(part);
    copy_words(part + mesh_part::NAME, data + mesh_part_file::NAME, mesh_part::NAME_BYTES);
    mesh_part::tint.set(part, 0);
    mesh_part::half_50.set(part, 1);
}

// ---------------------------------------------------------------- a mesh
void set_middle(u32 its_mesh, const Box& box) {
    const Vector middle = box.middle();
    const auto reach = [](s32 from, s32 one, s32 other) { return (u32)std::max(abs(from - one), abs(from - other)); };
    const u32 x = reach(middle.x, box.foot.x, box.top.x), y = reach(middle.y, box.foot.y, box.top.y),
              z = reach(middle.z, box.foot.z, box.top.z);
    shots::write_vector(its_mesh + mesh::MIDDLE, middle);
    mesh::radius.set(its_mesh, (u16)maths::square_root(x * x + y * y + z * z));
}

struct Read { u32 after_mesh, after_data; };       // -> behind what it wrote, and behind what it read

// A mesh from its data: its head, its parts, then what is drawn of each
Read read_mesh(u32 its_mesh, u32 data) {
    for (u32 at = its_mesh; at < its_mesh + mesh::HEAD; at += 4) mem_write32(at, 0);
    copy_words(its_mesh + mesh::NAME, data + mesh_file::NAME, mesh::NAME_BYTES);
    mesh::half_0.set(its_mesh, mesh_file::half_4(data));
    mesh::part_count.set(its_mesh, (s16)mesh_file::part_count(data));
    const u32 parts = its_mesh + mesh::HEAD, count = mesh_file::part_count(data);
    mesh::parts.set(its_mesh, parts);

    Box whole;
    u32 to = parts + count * mesh_part::SIZE, from = data + length(mesh_file::head_bytes(data));
    for (u32 number = 0; number < count; number++) {
        const u32 part = parts + number * mesh_part::SIZE;
        read_part(part, from);
        from += length(mesh_part_file::head_bytes(from));
        const u32 marked = mem_read32(from), kept = marked & ~3u;
        from += 4;
        copy_words(to, from, kept);
        mesh_part::polygons.set(part, to);
        if (mem_read32(to)) whole.take_in(shots::get(mesh_part::low_corner, part), shots::get(mesh_part::high_corner, part));
        to += kept;
        from += length(marked);
    }
    keep(whole, mesh::low_corner.at(its_mesh, 0), mesh::high_corner.at(its_mesh, 0));
    set_middle(its_mesh, whole);
    return {to, from};
}

// Which of a file's meshes a battle keeps, both counted in
struct Kept { u32 first, last; };

Kept kept_of(u32 count) {
    constexpr u32 VIEWS_WITH_THE_FINEST = 2;       // with more views each is so small that the second one will do
    Kept kept{0, 1};
    if (!mem_read32(WITH_EVERY_MESH)) kept.first = kept.last = setup::views(MATCH_SETUP) <= VIEWS_WITH_THE_FINEST ? 0 : 1;
    return {std::min(kept.first, count - 1), std::min(kept.last, count - 1)};
}

} // namespace

void put_picture(u32 part, thing_pictures::Number picture) {
    const u32 first_row = thing_pictures::picture(picture).first_row;
    mesh_part::picture.set(part, (u16)(first_row == thing_pictures::NO_ROW ? thing_pictures::NONE : picture));
    mesh_part::picture_colours.set(part, (u16)first_row);
}

u32 read_model(u32 file) {
    const u32 count = model::mesh_count(file);
    const u32 made = battle_storage::take_all_below();
    const Kept kept = kept_of(count);
    model::mesh_count.set(file, (u16)(kept.last - kept.first + 1));
    if (!mesh_file::has_meshes(file)) {
        battle_storage::keep_of_last(0);
        return 0;
    }

    copy_words(made, file, mesh_file::MESHES);
    u32 to = made + mesh_file::MESHES + count * 4, data = file + mesh_file::MESHES, place = made + model::mesh.offset;
    for (u32 number = 0; number < count; number++) {
        const Read read = read_mesh(to, data);
        data = read.after_data;
        if (number < kept.first || number > kept.last) continue;   // the next one is written over it
        mem_write32(place, to);
        place += 4;
        to = read.after_mesh;
    }
    battle_storage::keep_of_last(to - made);
    return made;
}

// ---------------------------------------------------------------- still called by their addresses (recomp/models.inc)
u32 read_model(CPU* c) { return read_model(c->r[4]); }                                // ENG 8009EA9C

} // namespace models
