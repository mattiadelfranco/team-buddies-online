// physics_meet.cpp - the rewrite, family OURS_PHYSICS: which things a body or a place meets. The game looks in the sector of
// the body and in those next to it, and there in the lists of the kinds it is asked for.
// Each routine here stands for one of the game's (recomp/physics.inc) and leaves the same memory, the game's mistakes
// included: online play and the recorded results depend on what is found and in which order. As the port does in the game's
// own routines (recomp/battle_lists.inc), no list gets longer than TOUCHES_MOST: that is the room their callers have.
#include "physics.h"
#include "region.h"
#include <utility>

namespace physics {
namespace {

using shots::vector_at;

// What was met, written one after the other for the game's routine that asked
class Met {
public:
    explicit Met(u32 list) : list_(list) {}
    bool is_full() const { return count_ >= TOUCHES_MOST; }
    void add(u32 what) { if (!is_full()) mem_write32(list_ + count_++ * 4, what); }
    u32 count() const { return count_; }

private:
    u32 list_, count_ = 0;
};

// Gives `look` each thing of these kinds near a body, in the game's order. For a body off the map there is none: the game
// then reads what lies beside its table of sectors
template <class Look> void for_each_near(u32 the_body, u32 kinds, Look look) {
    const u32 its_sector = sector_at(middle_of(the_body));
    if (!its_sector) return;
    const Sectors around = sectors_around(its_sector);
    for (u32 i = around.count; i > 0; i--) for_each_in(around.at[i - 1], kinds, look);
}

// The bodies of a thing that count: its parts, or the whole when it has none
u32 first_part(u32 the_body) {
    const u32 part = body::next(the_body);
    return part ? part : the_body;
}

bool is_ghost(CPU* c, u32 one) {
    return shots::kind_of_thing(c, one) == KIND_UNIT && unit_type::number(unit::type(one)) == unit_type::BUDDY_GHOST;
}

}  // namespace

bool bodies_touch(CPU* c, u32 one, u32 other) {
    const auto shape_is = [](u32 the_body, u32 shape) { return body::shape(the_body) == shape; };
    if (body::shape(one) >= body::NONE || body::shape(other) >= body::NONE) return false;
    if (shape_is(other, body::LINE)) std::swap(one, other);
    if (shape_is(one, body::LINE)) return line_touches(c, line_of(one), other);
    if (shape_is(one, body::BOX) && shape_is(other, body::BOX)) return box_touches_box(one, other);
    if (shape_is(other, body::BALL) || shape_is(one, body::BOX)) std::swap(one, other);
    // now a ball comes before a pillar, and either before a box
    if (shape_is(one, body::BALL)) {
        if (shape_is(other, body::BALL)) return ball_touches_ball(one, other);
        return shape_is(other, body::PILLAR) ? ball_touches_pillar(one, other) : ball_touches_box(one, other);
    }
    return shape_is(other, body::PILLAR) ? pillar_touches_pillar(one, other) : pillar_touches_box(one, other);
}

// ---------------------------------------------------------------- the game's routines
// ENG 8006CA58 (kinds, body, where to list them): -> how many things touch the body. Any part of theirs will do
u32 things_touched(CPU* c) {
    const u32 kinds = c->r[4], the_body = c->r[5];
    Met met(c->r[6]);
    if (body::shape(the_body) == body::NONE) return 0;
    for_each_near(the_body, kinds, [&](u32 one) {
        for (u32 part = one + thing::BODY; part && part != the_body; part = body::next(part)) {
            if (!bodies_touch(c, the_body, part)) continue;
            met.add(one);
            return;
        }
    });
    return met.count();
}

// ENG 8006CD34 (kinds, body, where to list them, whether to look at parts): -> how many bodies touch it, those of its own
// thing left out: of a thing with parts each part that does, or else only the whole. A ghost touches nothing
u32 bodies_touched(CPU* c) {
    const u32 kinds = c->r[4], the_body = c->r[5];
    const bool look_at_parts = c->r[7];
    Met met(c->r[6]);
    if (body::shape(the_body) == body::NONE) return 0;
    const u32 own_thing = body::thing(the_body);
    if (is_ghost(c, own_thing)) return 0;
    for_each_near(the_body, kinds, [&](u32 one) {
        if (one == own_thing) return;
        const u32 whole = one + thing::BODY;
        if (look_at_parts && body::next(whole)) {
            for (u32 part = body::next(whole); part; part = body::next(part))
                if (bodies_touch(c, the_body, part)) met.add(part);
        } else if (bodies_touch(c, the_body, whole)) {
            met.add(whole);
        }
    });
    return met.count();
}

// ENG 8006D21C (kinds, body, where to list its parts, where to list those they touch, 3): -> how many pairs. The game does
// nothing for another number than 3
u32 pairs_touched(CPU* c) {
    constexpr u32 PARTS_OF_BOTH = 3, FIFTH = 4;                  // the fifth argument is on the stack
    const u32 kinds = c->r[4], the_body = c->r[5];
    const u32 how = mem_read32(c->r[29] + 4 * FIFTH);
    Met own(c->r[6]), others(c->r[7]);
    if (body::shape(the_body) == body::NONE || how != PARTS_OF_BOTH) return 0;
    for_each_near(the_body, kinds, [&](u32 one) {
        if (one == body::thing(the_body)) return;
        for (u32 part = first_part(the_body); part; part = body::next(part))
            for (u32 other = first_part(one + thing::BODY); other; other = body::next(other)) {
                if (!bodies_touch(c, part, other)) continue;
                own.add(part);
                others.add(other);
            }
    });
    return own.count();
}

// ENG 8006DAAC (kinds, -> a place, where to list them, a thing to leave out or 0): -> how many things have the place inside.
// Only those of its own sector are looked at
u32 things_at_place(CPU* c) {
    const u32 kinds = c->r[4], place = c->r[5], left_out = c->r[7];
    Met met(c->r[6]);
    const u32 its_sector = sector_at(vector_at(place));
    if (!its_sector) return 0;
    for_each_in(its_sector, kinds, [&](u32 one) {
        if (one != left_out && what_holds(one + thing::BODY, place, true, 0) == INSIDE) met.add(one);
    });
    return met.count();
}

}  // namespace physics
