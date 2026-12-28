// crate_list.h - the battle's list of crates, for the port's own crate routines (crates.h). Where it is and how many it holds
// may differ from one battle to the next, never during one: ask each time, keep no copy and no array of that size.
#pragma once
#include "rec.h"

const u32 CRATE_BYTES = 240;
u32 crate_list();         // the crates, CRATE_BYTES each
u32 crate_places();       // how many there is room for
u32 crate_drop_limit();   // with this many on the map no more fall
