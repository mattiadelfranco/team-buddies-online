// level_things.cpp - see level_things.h
#include "level_things.h"
#include "disc_image.h"
#include "measures.h"
#include <string>

namespace converter {

std::vector<uint8_t> level_things(const std::vector<uint8_t>& level) {
    constexpr size_t FILES = 7, PICTURES = 1, MODELS = 2;  // the first is the ground's big picture
    try {
        const std::vector<measures::Part> files = measures::is_bind(level) ? measures::parts_of(level) : std::vector<measures::Part>();
        if (files.size() != FILES) throw DiscError("a level is not as it has to be");
        return measures::together({files[PICTURES], files[MODELS]});
    } catch (const measures::NotAsExpected& error) {
        throw DiscError(std::string("a level is not as it has to be: ") + error.what());
    }
}

} // namespace converter
