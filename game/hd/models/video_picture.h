// video_picture.h - a part of a picture in the console's video memory, as a picture of the port's (HdPicture)
#pragma once
#include "hd_textured.h"
#include <memory>

struct VideoPicture {
    u16 page = 0, palette = 0;                 // where in the video memory, as the game's packets say it
    int left = 0, top = 0, right = 0, bottom = 0;   // its first and last dots across and down, counted from the page's corner
};

// Where a colour of the palette is no colour at all it is see-through. A picture that the level, or the folder textures/, has in
// its place (texpack.h) comes instead, at the size it has
std::shared_ptr<HdPicture> video_picture(const VideoPicture& which);
bool has_picture_instead(const VideoPicture& which);   // the level, or that folder, has one
// Of all that it is made of, the palette too: the same as long as the picture is
u64 video_picture_hash(const VideoPicture& which);
