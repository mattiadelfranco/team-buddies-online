// turret_kit.h - a turret built from crates comes out packed, as a crate that is carried and placed by hand (turret_kit.cpp)
#pragma once
#include "game/battle/weapons/shots.h"
#include <optional>

namespace turret_kits {

bool is_turret(u32 a_toy);
bool has_room(u32 a_team);                      // may a computer's team build one more?

// ---- a crate is opened
bool is_kit(u32 a_crate);
void open_as_black(u32 a_kit);                  // from now on it is a black crate, which opens wherever it is
u32 pile_of(u32 a_kit);                         // the kind of pile its turret is the toy of, for crates::toy_of_pile
// ---- ... and a turret comes out
// false: it is to stand. That is so for a computer's Buddies, out of a kit, and when the hands of who built it are not free
bool pack(CPU* c, u32 a_crate, u32 pile_kind, u32 who);
std::optional<shots::Vector> free_place(u32 a_crate, u32 who);   // where it stands. Nothing: a computer's, and there is no place left
void fights_for(u32 a_vehicle, u32 who);        // what came out, if it is a turret, is of the team of who opened the crate; 0 either

} // namespace turret_kits
