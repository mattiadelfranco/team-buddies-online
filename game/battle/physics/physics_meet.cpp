// physics_meet.cpp - the rewrite, family OURS_PHYSICS: which things a body or a place meets. The game looks in the sector of
// the body and in those next to it, and there in the lists of the kinds it is asked for.
// All of it leaves the same memory as the game's own routines did, the game's mistakes
// included: online play and the recorded results depend on what is found and in which order. Unlike in the
// game, no list gets longer than TOUCHES_MOST: that is the room their callers have.
#include "physics.h"
#include "game/recompiled/region.h"
#include <utility>

namespace physics {
namespace {

using shots::vector_at;

// The game's routines had no more room than that for what was met
template <class Met> void add_to(std::vector<Met>& found, const Met& what) {
    if (found.size() < TOUCHES_MOST) found.push_back(what);
}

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

bool bodies_touch(u32 one, u32 other) {
    const auto shape_is = [](u32 the_body, u32 shape) { return body::shape(the_body) == shape; };
    if (body::shape(one) >= body::NONE || body::shape(other) >= body::NONE) return false;
    if (shape_is(other, body::LINE)) std::swap(one, other);
    if (shape_is(one, body::LINE)) return line_touches(line_of(one), other);
    if (shape_is(one, body::BOX) && shape_is(other, body::BOX)) return box_touches_box(one, other);
    if (shape_is(other, body::BALL) || shape_is(one, body::BOX)) std::swap(one, other);
    // now a ball comes before a pillar, and either before a box
    if (shape_is(one, body::BALL)) {
        if (shape_is(other, body::BALL)) return ball_touches_ball(one, other);
        return shape_is(other, body::PILLAR) ? ball_touches_pillar(one, other) : ball_touches_box(one, other);
    }
    return shape_is(other, body::PILLAR) ? pillar_touches_pillar(one, other) : pillar_touches_box(one, other);
}

std::vector<u32> things_touching(u32 kinds, u32 the_body) {
    std::vector<u32> found;
    if (body::shape(the_body) == body::NONE) return found;
    for_each_near(the_body, kinds, [&](u32 one) {
        for (u32 part = one + thing::BODY; part && part != the_body; part = body::next(part)) {
            if (!bodies_touch(the_body, part)) continue;
            add_to(found, one);
            return;
        }
    });
    return found;
}

std::vector<u32> bodies_touching(CPU* c, u32 kinds, u32 the_body, bool look_at_parts) {
    std::vector<u32> found;
    if (body::shape(the_body) == body::NONE) return found;
    const u32 own_thing = body::thing(the_body);
    if (is_ghost(c, own_thing)) return found;
    for_each_near(the_body, kinds, [&](u32 one) {
        if (one == own_thing) return;
        const u32 whole = one + thing::BODY;
        if (look_at_parts && body::next(whole)) {
            for (u32 part = body::next(whole); part; part = body::next(part))
                if (bodies_touch(the_body, part)) add_to(found, part);
        } else if (bodies_touch(the_body, whole)) {
            add_to(found, whole);
        }
    });
    return found;
}

std::vector<TouchingParts> parts_touching(u32 kinds, u32 the_body) {
    std::vector<TouchingParts> found;
    if (body::shape(the_body) == body::NONE) return found;
    for_each_near(the_body, kinds, [&](u32 one) {
        if (one == body::thing(the_body)) return;
        for (u32 part = first_part(the_body); part; part = body::next(part))
            for (u32 other = first_part(one + thing::BODY); other; other = body::next(other))
                if (bodies_touch(part, other)) add_to(found, TouchingParts{part, other});
    });
    return found;
}

std::vector<u32> things_at(u32 kinds, u32 place, u32 left_out) {
    std::vector<u32> found;
    const u32 its_sector = sector_at(vector_at(place));
    if (!its_sector) return found;
    for_each_in(its_sector, kinds, [&](u32 one) {
        if (one != left_out && what_holds(one + thing::BODY, place, true, 0) == INSIDE) add_to(found, one);
    });
    return found;
}

// ---------------------------------------------------------------- still called by their addresses (recomp/physics.inc)
namespace {

u32 write_pairs(u32 own, u32 others, const std::vector<TouchingParts>& pairs) {
    for (u32 i = 0; i < pairs.size(); i++) {
        mem_write32(own + i * 4, pairs[i].own);
        mem_write32(others + i * 4, pairs[i].other);
    }
    return (u32)pairs.size();
}

}  // namespace

u32 things_touched(CPU* c) { return write_list(c->r[6], things_touching(c->r[4], c->r[5])); }                      // ENG 8006CA58
u32 bodies_touched(CPU* c) { return write_list(c->r[6], bodies_touching(c, c->r[4], c->r[5], c->r[7] != 0)); }     // ENG 8006CD34
u32 pairs_touched(CPU* c) {                                                                                        // ENG 8006D21C
    constexpr u32 PARTS_OF_BOTH = 3;                             // with another number the game does nothing; none is ever given
    return argument_on_stack(c, 4) == PARTS_OF_BOTH ? write_pairs(c->r[6], c->r[7], parts_touching(c->r[4], c->r[5])) : 0;
}
u32 things_at_place(CPU* c) { return write_list(c->r[6], things_at(c->r[4], c->r[5], c->r[7])); }                  // ENG 8006DAAC

}  // namespace physics
