// parts.h - the parts of the conversion, in the order they run (convert_disc.cpp). Each reads what it needs from the disc and adds
// its files. What a part writes depends on the disc alone, in whole numbers: it must be the same on every system.
#pragma once
#include "buddies_dat.h"
#include "disc_image.h"
#include "game_files.h"

namespace converter {

void copy_entries(BuddiesDat& archive, GameFiles& files);   // copied_entries.cpp
void convert_sounds(BuddiesDat& archive, GameFiles& files);   // converted_sounds.cpp
void convert_music(DiscImage& disc, GameFiles& files);      // converted_music.cpp
void convert_program_tables(DiscImage& disc, GameFiles& files);   // program_tables.cpp

} // namespace converter
