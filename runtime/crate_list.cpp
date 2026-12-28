// crate_list.cpp - where the battle's crates are and how many there can be (crate_list.h): the game's own list.
#include "crate_list.h"
#include "region.h"

u32 crate_list() { return ra(0x80113BC0u); }
u32 crate_places() { return 45; }
u32 crate_drop_limit() { return 40; }
