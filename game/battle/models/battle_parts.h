// battle_parts.h - the parts of a file that is made of several (parted_file), as the files of a battle's pictures and models are:
// what a part is for is said by the last letters of its name, like PARTS.LOD (battle_models.cpp, battle_pictures.cpp).
#pragma once
#include "game/battle/memory/battle_storage.h"
#include "game/data/disc_files.h"
#include "game/battle/memory/game_records.h"
#include "game/battle/pictures/thing_pictures.h"
#include "game/recompiled/region.h"
#include "game/battle/weapons/shots.h"
#include "figures.h"
#include "models.h"
#include <string>

namespace battle_files {

const u32 MATCH_SETUP = ra(0x8004B394u);         // namespace setup

struct FilePart {
    std::string name;
    u32 name_at, at, bytes;                          // where its name is, where it is itself and how long
    std::string sort() const { return name.substr(name.size() < 3 ? 0 : name.size() - 3); }   // "LOD", "TIM" ...
};

inline FilePart part_of_file(u32 file, u32 number) {
    const u32 row = parted_file::row(file, number);
    FilePart part{"", row, file + parted_file::begins(row), parted_file::bytes(row)};
    for (u32 i = 0; i < parted_file::NAME_BYTES && mem_read8(row + i); i++) part.name += (char)mem_read8(row + i);
    return part;
}

// Reads one of the disc's files, gives each of its parts to `look`, one after the other, and forgets the file. One that is not
// made of parts has none: where the pistol's look would be (weapon 0) the disc has just the words "NoToyAtAll"
template <class Look> void each_part_on_disc(u32 file_number, Look look) {
    const u32 file = load_disc_file(file_number, battle_storage::ABOVE);
    const u32 count = parted_file::mark(file) == parted_file::MARK ? parted_file::count(file) : 0;
    for (u32 number = 0; number < count; number++) look(part_of_file(file, number));
    battle_storage::give_back(file, battle_storage::ABOVE);
}

// A picture as the disc has it becomes one of the battle's
inline thing_pictures::Number add_picture(const FilePart& part) {
    return thing_pictures::add({part.at, part.bytes, thing_pictures::name_at(part.name_at)}, thing_pictures::SeeThrough::ALL_BUT_BLACK);
}
// The one that stands for a toy (toy::icon)
inline void add_icon(u32 the_toy, const FilePart& part) { toy::icon.set(the_toy, (u16)thing_pictures::place_of(add_picture(part))); }

// A model as the disc has it becomes one of the battle's -> its number among them
inline s16 add_model(const FilePart& part) { return figures::add_model(models::read_model(part.at)); }

// ---- as a battle is loaded
void read_pictures(u32 file);                    // what every battle has on its screen, from that one of the disc's files (battle_pictures.cpp)
void read_models(CPU* c);                        // what its things look like (battle_models.cpp)

} // namespace battle_files
