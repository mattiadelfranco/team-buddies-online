// picture_places.h - where a battle's pictures lie beside one another: on sheets of 256 x 256 dots, sixteen side by side in a row.
//
// Nothing is drawn from the sheets. They are the console's, whose video memory had them, and two things still go by them: the names
// of the pictures in a level's textures/ (texpack.h) are made of squares of a sheet, in which a small picture has others beside it, and
// a face that goes over its picture's edge shows the next one's dots (thing_pictures::dot). So a level that was made for this place of
// a picture finds it there.
#pragma once
#include "game/data/disc_pictures.h"

class PicturePlaces {
public:
    // Small ones of the usual sizes are put together, several where a large one would go; the others lie where their files say
    disc_pictures::Place place_of(const disc_pictures::Picture& its);

private:
    enum Room : u32 { LARGE, MIDDLE, SMALL, ROOMS };   // 128 x 128 dots, 64 x 64 and 32 x 32: each is four of the next
    u32 take(Room room);
    u32 next_[ROOMS] = {};                             // of a room of that size, counted through all the larger ones
};
