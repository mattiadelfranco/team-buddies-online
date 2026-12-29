// picture_part.h - a part of the picture of one of a battle's things (thing_pictures.h), as a picture of the port's (HdPicture)
#pragma once
#include "game/battle/pictures/thing_pictures.h"
#include "hd_textured.h"
#include <memory>

struct PicturePart {
    thing_pictures::Number picture = thing_pictures::NONE;
    u32 colours = 0;                                // the number of the row of colours it is seen in
    int left = 0, top = 0, right = 0, bottom = 0;   // its first and last dots across and down, from the picture's first. It can go
};                                                  // over the picture's edge: thing_pictures::dot says what is there

// Which of its dots. Those of a colour that lets what is behind be seen (thing_pictures::SeeThrough) are mixed with it where the thing
// that wears the picture is one to be seen through
enum class Dots { ALL, WHOLLY_THERE, HALF_SEEN };

// Where a colour of the row is no colour at all it is see-through. A picture that the level, or the folder textures/, has in
// its place (texpack.h) comes instead, at the size it has. null: it has no such dots
std::shared_ptr<HdPicture> cut_out(const PicturePart& which, Dots dots = Dots::ALL);
// The same one each time, for what is drawn anew in every frame. It is kept as long as the pictures are the battle's
std::shared_ptr<const HdPicture> kept_cut_out(const PicturePart& which, Dots dots = Dots::ALL);
bool has_picture_instead(const PicturePart& which);   // the level, or that folder, has one
bool blends_with_ground(const PicturePart& which);    // it has, and the level says that it blends with the ground beside
// Of all that decides how it looks: another number for another battle, another picture, another part of it or other colours
u64 hash_of_picture_part(const PicturePart& which);
