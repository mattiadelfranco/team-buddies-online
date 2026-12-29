// behaviours.cpp - what is done about a record whose type nobody knows (behaviours.h).
#include "game/battle/memory/behaviours.h"
#include "game/console/psx.h"
#include <string>

void mark_is_unknown(const char* family, u32 mark) {
    log_once((family + std::to_string(mark)).c_str(), "types: no type of %s has the mark %08X\n", family, mark);
    rely_on(false, "every record is of a type we know");
}
