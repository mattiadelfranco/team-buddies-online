// model_texts.h - our texts of what the battles' things measure (models/), beside the program: where the parts of a model lie, how large
// they are and what they are called, how large its pictures are, and which models and pictures a thing has. The rules go by that. How
// the things look is in none of it: a shape and a picture are a number, by which the port's drawings are found.
// With the texts the files of the disc's archive that a battle reads for its things are whole, as measures.h describes them.
#pragma once
#include "game/recompiled/rec.h"
#include <vector>

namespace model_texts {

void open();                                          // reads all of the texts; one that is missing or wrong ends the program
u64 hash();                                           // of all that they say, without the remarks: online, every player has to have the same

// A file of the disc's archive by its number: whether its things come from the texts, and the whole of it from what was converted
bool are_in(u32 number);
std::vector<u8> whole_file(u32 number, const std::vector<u8>& converted);

} // namespace model_texts
