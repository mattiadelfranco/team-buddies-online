// scenery_find.cpp - the rewrite, family OURS_SCENERY: what is asked about the scenery: which is nearest, what a line meets, and
// how something that swings pushes off who stands on it.
#include "scenery.h"

namespace scenery_ours {

u32 find(u32 place, u32 flags, u32 but_not, Which which) {
    const Vector from = shots::vector_at(place);
    const bool nearest = which == Which::NEAREST;
    u32 found = 0, best = nearest ? ~0u : 0;
    for_each([&](u32 one) {
        if (watcher::number(one) == watcher::NO_NUMBER || one == but_not || !has(one, flags)) return;
        const u32 distance = physics::squared(physics::way_between(shots::vector_at(one + thing::POSITION), from));
        if (nearest ? distance >= best : distance <= best) return;
        found = one;
        best = distance;
    });
    return found;
}

// ENG 80093038 (-> a place, any of these flags, one that does not count, 1: the nearest; 0: the furthest) -> it, 0 none
u32 find_with(CPU* c) { return find(c->r[4], c->r[5], c->r[6], c->r[7] ? Which::NEAREST : Which::FURTHEST); }

// ENG 80091C64 (what was met so far or 0, -> from, -> to, -> the square of how far that is, and on the stack: one that does not
// count, how high over each the line goes) -> what the line meets first now. Only what has a body of a shape of its own is asked
u32 first_met(CPU* c) {
    const u32 from = c->r[5], to = c->r[6], distance_at = c->r[7];
    const u32 but_not = mem_read32(c->r[29] + 16), height = mem_read32(c->r[29] + 20);
    u32 met = c->r[4];
    const StackRoom room(c, 2 * position::SIZE);
    const u32 line_from = room.address(), line_to = room.at(position::SIZE);
    copy_place(line_from, from);
    copy_place(line_to, to);
    for (u32 i = 0; i < mem_read32(SPECIAL_COUNT); i++) {
        const u32 one = mem_read32(SPECIAL + 4 * i), its_body = one + thing::BODY;
        if (one == but_not || one == met) continue;
        const s16 level = (s16)((u32)thing::y(one) + height);
        position::y.set(line_from, level);
        position::y.set(line_to, level);
        const physics::Line line = physics::line_between(c, shots::vector_at(line_from), shots::vector_at(line_to));
        if (!physics::line_touches(c, line, its_body)) continue;
        const u32 distance = physics::squared(physics::way_between(shots::vector_at(from), physics::middle_of(its_body)));
        if (distance >= mem_read32(distance_at)) continue;
        mem_write32(distance_at, distance);
        met = one;
    }
    return met;
}

// ENG 8009205C (it, -> where someone stands on it, -> their push, -> the way they go): something that swings pushes them, the
// more the higher they are, unless they go against it
void push_off(CPU* c) {
    const u32 one = c->r[4], push = c->r[6];
    const Vector place = shots::vector_at(c->r[5]), going = shots::vector_at(c->r[7]);
    const s32 up = shots::apart(place.y, thing::y(one));
    const auto pushed = [&](const Field<s16>& side, u32 axis, s32 way) {
        const s32 more = (s16)(scenery::lean(one, axis) * up >> 6);
        const bool against = (more < 0 && way > 0) || (more > 0 && way < 0);
        if (!against) side.set(push, (s16)(side(push) + more));
    };
    pushed(position::x, 0, going.x);
    pushed(position::z, 1, going.z);
}

// ENG 80093158 (any of these flags) -> how many have one. The computer's units ask for beacons with it
u32 count_with(CPU* c) {
    const u32 flags = c->r[4] & 0xFFFF;
    u32 number = 0;
    for_each([&](u32 one) { number += watcher::number(one) != watcher::NO_NUMBER && has(one, flags); });
    return number;
}

} // namespace scenery_ours
