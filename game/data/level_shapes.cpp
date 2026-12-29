// level_shapes.cpp - see level_shapes.h
#include "level_shapes.h"
#include "converter/measures.h"
#include "game/console/psx.h"
#include <map>

namespace level_shapes {
namespace {

std::map<u32, std::vector<u32>> s_shapes;             // by their numbers, which stand for the same shape in every level

bool is_model(const measures::Part& part) { return part.ends_with(".LOD"); }

bool has_models(const measures::Bytes& file) {
    if (!measures::is_bind(file)) return false;
    for (const measures::Part& part : measures::parts_of(file))
        if (is_model(part) || has_models(part.bytes)) return true;
    return false;
}

} // namespace

std::vector<u8> measured(std::vector<u8> file) {
    try {
        if (!has_models(file)) return file;
        return measures::with_parts_changed(file, [](measures::Part& part) {
            if (is_model(part)) part.bytes = measures::of_model(part.bytes, [](const measures::Shape& shape) { s_shapes[shape.number] = shape.words; });
        });
    } catch (const measures::NotAsExpected& error) {
        plog("level shapes: %s\n", error.what());     // models::read_model takes none of its models then
        return file;
    }
}

const std::vector<u32>* words_of(u32 number) {
    const auto shape = s_shapes.find(number);
    return shape == s_shapes.end() ? nullptr : &shape->second;
}

} // namespace level_shapes
