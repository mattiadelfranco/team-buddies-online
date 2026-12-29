// thing_measures.h - of the models and the pictures of a battle's things the game's data has the measures alone (measures.h)
#pragma once
#include "measures.h"

namespace converter {

// entry: any file of BUDDIES.DAT -> the same, with the measures of its models and pictures in place of them
measures::Bytes with_measures(const measures::Bytes& entry);

// entry: a file of BUDDIES.DAT that is nothing but a model. It does not say so itself
measures::Bytes measures_of_model(const measures::Bytes& entry);

} // namespace converter
