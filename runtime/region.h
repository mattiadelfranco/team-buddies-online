// region.h - the game's RAM and code addresses the runtime names. The port started from the USA disc, so the sources name
// a place by the address it had there; ra() gives the same place on the disc the port runs, SCES-02986 (region_pal.inc).
// A place not named before needs a line there: ra() gives an address it does not find back as it is.
#pragma once
#include "rec.h"

struct RegionAddr { u32 usa, here; };
static constexpr RegionAddr k_region_addrs[] = {
#include "region_pal.inc"
};
// Each line is compared only with those before it that fall in the same bucket: every line with every other is more than
// a compiler does before the program runs, now that they are about a thousand.
constexpr bool region_names_once() {
    constexpr u32 LINES = sizeof k_region_addrs / sizeof k_region_addrs[0], BUCKETS = 1024;
    u32 last_in_bucket[BUCKETS] = {}, one_before[LINES] = {};   // numbers of lines from 1, 0 for none
    for (u32 i = 0; i < LINES; i++) {
        u32& last = last_in_bucket[k_region_addrs[i].usa / 4 % BUCKETS];
        for (u32 other = last; other; other = one_before[other - 1])
            if (k_region_addrs[other - 1].usa == k_region_addrs[i].usa) return false;
        one_before[i] = last;
        last = i + 1;
    }
    return true;
}
static_assert(region_names_once(), "two lines of region_pal.inc have the same first address: ra() would take the first");
constexpr u32 ra(u32 usa) {
    for (const RegionAddr& r : k_region_addrs)
        if (r.usa == usa) return r.here;
    return usa;
}
