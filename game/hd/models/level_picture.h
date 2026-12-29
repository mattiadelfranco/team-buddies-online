// level_picture.h - the pictures that a level, or the folder textures/, brings for things the port has a drawing of (texpack.h):
// they are shown in place of it. Such a picture is named by the hash of the one of the game's that it was made for, so whoever has
// a drawing keeps that name, and never needs the game's picture.
#pragma once
#include "hd_textured.h"
#include <memory>

using LevelPictureName = u64;

bool has_level_picture(LevelPictureName name);
std::shared_ptr<HdPicture> level_picture(LevelPictureName name);   // a copy of it, at the size it has. null: there is none
