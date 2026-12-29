// level_of_ours.h - a level that somebody made with nothing of the game's disc in it, so that it can be given to anybody. One made with
// the disc's files has the disc's pictures and models. In their place come what the port itself has: a small drawing of ours for each
// picture of the ground (ground/tile_drawing.h), by which the game knows it again, and the measures of the models (measures.h). It
// plays and looks the same. What its author made stays as it is.
#pragma once
#include "tbmap.h"
#include <map>
#include <string>
#include <vector>

namespace level_of_ours {

using Pictures = std::vector<std::pair<uint64_t, std::vector<uint8_t>>>;      // as tbmap::Map::textures

struct Made {
    std::vector<uint8_t> level;
    // The author's pictures. One that is drawn in the place of a picture of the disc's is called after that: here it has the name of the
    // drawing that stands there now
    Pictures pictures;
    int left_out = 0;                                  // of those, how many were for a thing's picture of the disc's, which is not there now
};

// level: one that passed tbmap::check_level. What is made of a level already so is the same again. False with err set: it has something
// that is neither the disc's nor its author's by any sign
bool of(const std::vector<uint8_t>& level, const Pictures& pictures, Made& made, std::string& err);

} // namespace level_of_ours
