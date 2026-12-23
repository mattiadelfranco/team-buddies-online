// region.h - the game's RAM and code addresses the runtime names. The port started from the USA disc, so the sources name
// a place by the address it had there; ra() gives the same place on the disc the port runs, SCES-02986 (region_pal.inc).
// A place not named before needs a line there: ra() gives an address it does not find back as it is.
#pragma once
#include "rec.h"

struct RegionAddr { u32 usa, here; };
static constexpr RegionAddr k_region_addrs[] = {
#include "region_pal.inc"
};
constexpr bool region_names_once() {
    for (const RegionAddr& a : k_region_addrs)
        for (const RegionAddr& b : k_region_addrs)
            if (&a != &b && a.usa == b.usa) return false;
    return true;
}
static_assert(region_names_once(), "two lines of region_pal.inc have the same first address: ra() would take the first");
constexpr u32 ra(u32 usa) {
    for (const RegionAddr& r : k_region_addrs)
        if (r.usa == usa) return r.here;
    return usa;
}
