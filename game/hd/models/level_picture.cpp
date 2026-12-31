// level_picture.cpp - see level_picture.h
#include "level_picture.h"
#include "game/renderer/texpack.h"

bool has_level_picture(LevelPictureName name) { return texpack::active() && texpack::find(name); }

std::shared_ptr<HdPicture> level_picture(LevelPictureName name) {
    if (!has_level_picture(name)) return nullptr;
    const texpack::Image& image = *texpack::find(name);
    return std::make_shared<HdPicture>(HdPicture{(int)image.w, (int)image.h, image.rgba});
}
