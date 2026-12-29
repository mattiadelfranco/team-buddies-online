// physics_sight.cpp - the rewrite, family OURS_PHYSICS: what a player looks at, the thing nearest to the middle of the picture
// among those near a place. The lessons of the tutorial ask for it, and so does the drawing of what binoculars show.
#include "physics.h"
#include "game/recompiled/region.h"
#include "game/battle/camera/view_frame.h"
#include "game/battle/map/ground.h"
#include "game/battle/rules/rules.h"
#include <optional>

namespace physics {
namespace {

using shots::vector_at;

const u32 PLACE_IN_SIGHT = ra(0x800C0238u);                      // position: of a zone it found, with HIGH_UP as its fourth number
constexpr s32 IN_THE_MIDDLE = 96 * 96;                           // the squared distance on the screen within which something counts
constexpr s16 HIGH_UP = -1330;

u32 squared_on_picture(s32 x, s32 y) { return (u32)(x * x + 2 * y * y); }   // a dot is about twice as high as it is wide

// How far from the middle of a view's picture a place is seen, squared. The middle is that of what is on the screen, whose sizes
// the game takes one larger here
struct FromMiddleOf {
    view_ours::Picture picture;
    s32 middle_x, middle_y;
    explicit FromMiddleOf(u32 part)
        : picture(part), middle_x((view_picture::shown_wide(part) + 1) / 2), middle_y((view_picture::shown_high(part) + 1) / 2) {}
    u32 operator()(u32 place) const {
        const view_ours::Dot seen = picture.shows(vector_at(place));
        return squared_on_picture(seen.x - middle_x, seen.y - middle_y);
    }
};

bool can_be_seen(u32 kind, u32 one) {
    switch (kind) {
    case KIND_UNIT:    return !(unit::effect_flags(one) & unit::OUT_OF_SIGHT) && unit::body_flags(one) & unit::SHOWN;
    case KIND_CRATE:   return !crate::holder(one);
    case KIND_VEHICLE: return !(vehicle::effect_flags(one) & unit::OUT_OF_SIGHT);
    case KIND_SCENERY: return !(scenery::flags(one) & scenery::NO_TARGET);
    default:           return true;
    }
}

struct Seen { InSight what; u32 distance; };

// Of the things of these kinds near the place the one nearest to the middle, however far that is
template <class Distance> Seen nearest_to_middle(u32 kinds, const Vector& near_place, const Distance& distance_of) {
    constexpr s32 REACH = 1024, MOST_SECTORS = 4;
    Seen seen = {{}, 0x7FFFFFFF};
    const std::vector<u32> sectors = sectors_within(near_place, REACH, MOST_SECTORS);
    for (size_t i = sectors.size(); i > 0; i--)
        for (u32 kind = 0; kind < sector::KINDS; kind++)
            for_each_in(sectors[i - 1], kinds & 1u << kind, [&](u32 one) {
                if (!can_be_seen(kind, one)) return;
                const u32 distance = distance_of(one + thing::BODY + body::POSITION);
                if (distance < seen.distance) seen = {{one, (ThingKind)kind}, distance};
            });
    return seen;
}

// With no thing in sight: notes the place of the nearest zone that a team can take, if it is in the middle of the picture
void note_zone_in_sight(CPU* c, u32 near_place, const Seen& seen, const FromMiddleOf& distance_from_middle) {
    constexpr u32 ANY = ~0u;
    const u32 zone = rules::nearest_zone_of(near_place, sensor::ZONE_TO_TAKE, ANY, ANY);
    if (!zone) return;
    const shots::StackRoom place(c, position::SIZE);
    const s32 x = sensor::middle_x(zone), z = sensor::middle_z(zone);
    shots::write_vector(place.address(), {x, terrain::height_at(x, z), z});
    const u32 distance = distance_from_middle(place.address());
    if (distance >= seen.distance || distance >= IN_THE_MIDDLE) return;
    shots::copy_place(PLACE_IN_SIGHT, place.address());
    position::half_6.set(PLACE_IN_SIGHT, (u16)HIGH_UP);
}

}  // namespace

InSight thing_in_middle(u32 kinds, const Vector& near_place, const SeenAt& seen_at) {
    const Seen seen = nearest_to_middle(kinds, near_place, [&](u32 place) {
        const FromMiddle at = seen_at(vector_at(place));
        return at.is_ahead ? squared_on_picture(at.x, at.y) : ~0u;
    });
    return seen.distance < (u32)IN_THE_MIDDLE ? seen.what : InSight{};
}

bool a_zone_was_in_sight() { return (s16)position::half_6(PLACE_IN_SIGHT) == HIGH_UP; }

u32 thing_looked_at(CPU* c, u32 the_view, u32 kinds, u32 near_place) {
    if (!the_view) return 0;
    view_ours::find_matrices(view::camera(the_view));
    const FromMiddleOf distance_from_middle(view::picture(the_view));
    const Seen seen = nearest_to_middle(kinds, vector_at(near_place), distance_from_middle);
    if (!seen.what.thing) note_zone_in_sight(c, near_place, seen, distance_from_middle);
    return seen.distance < IN_THE_MIDDLE ? seen.what.thing : 0;
}

// ---------------------------------------------------------------- still called by its address (recomp/physics.inc)
u32 thing_in_sight(CPU* c) { return thing_looked_at(c, c->r[4], c->r[5], c->r[6]); }   // ENG 8006DBBC

}  // namespace physics
