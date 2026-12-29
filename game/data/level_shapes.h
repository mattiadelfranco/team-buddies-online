// level_shapes.h - the shapes of the models that a level somebody made brings along. The battle's memory has the measures of a model
// alone (converter/measures.h), and the port has drawings for the disc's. A level can bring others, or have pictures of its own for the
// disc's: then what is drawn of them are these shapes, in the level's pictures.
#pragma once
#include "game/recompiled/rec.h"
#include <vector>

namespace level_shapes {

// A file that takes the place of one of the disc's -> the same with the measures of its models in place of them. Their shapes are kept
std::vector<u8> measured(std::vector<u8> file);

const std::vector<u32>* words_of(u32 number);         // of a shape (mesh_part::shape), as measures::Shape has them; nullptr: no level brought it

} // namespace level_shapes
