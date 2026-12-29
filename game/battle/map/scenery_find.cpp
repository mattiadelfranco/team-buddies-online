// scenery_find.cpp - the rewrite, family OURS_SCENERY: what is asked about the scenery: which is nearest, what a line meets, and
// how something that swings pushes off who stands on it.
#include "scenery.h"

namespace scenery_ours {

u32 find(const Vector& place, u32 flags, u32 but_not, Which which) {
    const bool nearest = which == Which::NEAREST;
    u32 found = 0, best = nearest ? ~0u : 0;
    for_each([&](u32 one) {
        if (watcher::number(one) == watcher::NO_NUMBER || one == but_not || !has(one, flags)) return;
        const u32 distance = physics::squared(physics::way_between(place_of(one), place));
        if (nearest ? distance >= best : distance <= best) return;
        found = one;
        best = distance;
    });
    return found;
}

physics::Nearest first_met(physics::Nearest so_far, const Vector& from, const Vector& to, u32 but_not, u32 height) {
    physics::Nearest met = so_far;
    for (u32 i = 0; i < mem_read32(SPECIAL_COUNT); i++) {
        const u32 one = mem_read32(SPECIAL + 4 * i), its_body = one + thing::BODY;
        if (one == but_not || one == met.thing) continue;
        const s16 level = (s16)((u32)thing::y(one) + height);
        if (!physics::line_touches(physics::line_between({from.x, level, from.z}, {to.x, level, to.z}), its_body)) continue;
        const u32 distance = physics::squared(physics::way_between(from, physics::middle_of(its_body)));
        if (distance < met.distance_squared) met = {one, distance};
    }
    return met;
}

Vector pushed_off(u32 one, const Vector& place, const Vector& push, const Vector& going) {
    const s32 up = shots::apart(place.y, thing::y(one));
    const auto pushed = [&](s32 before, u32 axis, s32 way) {
        const s32 more = (s16)(scenery::lean(one, axis) * up >> 6);
        const bool against = (more < 0 && way > 0) || (more > 0 && way < 0);
        return against ? before : (s16)(before + more);
    };
    return {pushed(push.x, 0, going.x), push.y, pushed(push.z, 1, going.z)};
}

u32 count_with(u32 flags) {
    u32 number = 0;
    for_each([&](u32 one) { number += watcher::number(one) != watcher::NO_NUMBER && has(one, flags); });
    return number;
}

// ---------------------------------------------------------------- still called by their addresses (recomp/scenery.inc)
u32 find_with(CPU* c) {                                                                                      // ENG 80093038
    return find(shots::vector_at(c->r[4]), c->r[5], c->r[6], c->r[7] ? Which::NEAREST : Which::FURTHEST);
}
u32 count_with(CPU* c) { return count_with(c->r[4] & 0xFFFF); }                                             // ENG 80093158
u32 first_met(CPU* c) {                                                                                      // ENG 80091C64
    const u32 distance_at = c->r[7];
    const physics::Nearest met = first_met({c->r[4], mem_read32(distance_at)}, shots::vector_at(c->r[5]), shots::vector_at(c->r[6]),
                                           physics::argument_on_stack(c, 4), physics::argument_on_stack(c, 5));
    mem_write32(distance_at, met.distance_squared);
    return met.thing;
}
void push_off(CPU* c) {                                                                                      // ENG 8009205C
    const u32 push = c->r[6];
    write_vector(push, pushed_off(c->r[4], shots::vector_at(c->r[5]), shots::vector_at(push), shots::vector_at(c->r[7])));
}

} // namespace scenery_ours
