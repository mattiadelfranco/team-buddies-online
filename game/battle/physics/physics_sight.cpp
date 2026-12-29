// physics_sight.cpp - the rewrite, family OURS_PHYSICS: what a player looks at, the thing nearest to the middle of the picture
// among those near a place. The lessons of the tutorial ask for it, and so does the drawing of what binoculars show.
#include "physics.h"
#include "game/recompiled/region.h"
#include <optional>

namespace physics {
namespace {

using shots::vector_at;

const u32 ROUTINE_SET_CAMERA = ra(0x800A1CDCu);                  // (camera): works out the matrices of its picture
const u32 ROUTINE_GROUND_HEIGHT = ra(0x800AB6B0u);               // (-> a place)
const u32 ROUTINE_NEAREST_ZONE = ra(0x800EBF5Cu);                // (-> a place, sensor::Mode, -1: any team's, -1): -> sensor, 0 none

const u32 PLACE_IN_SIGHT = ra(0x800C0238u);                      // position: of a zone it found, with HIGH_UP as its fourth number
constexpr u32 WORLD_TO_PICTURE = 0x1F800384u;                    // in the console's fast memory, for its geometry unit
constexpr u32 PICTURE_WIDE = 0x1F8003F4u, PICTURE_HIGH = 0x1F8003F6u;

constexpr s32 IN_THE_MIDDLE = 96 * 96;                           // the squared distance on the screen within which something counts
constexpr s16 HIGH_UP = -1330;

void load_matrix() {
    constexpr u32 MATRIX_WORDS = 8;
    for (u32 i = 0; i < MATRIX_WORDS; i++) gte_write_ctrl(i, mem_read32(WORLD_TO_PICTURE + i * 4));
}

u32 squared_on_picture(s32 x, s32 y) { return (u32)(x * x + 2 * y * y); }   // a dot is about twice as high as it is wide

// How far from the middle of the picture a place is seen, squared, as the console works it out with the matrix loaded
u32 distance_from_middle(u32 place) {
    constexpr u32 SEE_ONE_PLACE = 0x0180001, LAST_PLACE_SEEN = 14;
    gte_write_data(0, position::first_half(place));
    gte_write_data(1, position::second_half(place));
    gte_command(SEE_ONE_PLACE);
    const u32 seen = gte_read_data(LAST_PLACE_SEEN);
    const s32 x = (s16)(seen - (s16)mem_read16(PICTURE_WIDE) / 2);
    const s32 y = (s16)((seen >> 16) - (s16)mem_read16(PICTURE_HIGH) / 2);
    return squared_on_picture(x, y);
}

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

// With no thing in sight, the nearest zone that a team can take: whether it is nearer to the middle than `seen`
bool sees_zone(CPU* c, u32 near_place, const Seen& seen) {
    constexpr u32 ANY = ~0u;
    const u32 zone = shots::call_game(c, ROUTINE_NEAREST_ZONE, near_place, sensor::ZONE_TO_TAKE, ANY, ANY);
    if (!zone) return false;
    const shots::StackRoom place(c, position::SIZE);
    position::x.set(place.address(), sensor::middle_x(zone));
    position::z.set(place.address(), sensor::middle_z(zone));
    position::y.set(place.address(), (s16)shots::call_game(c, ROUTINE_GROUND_HEIGHT, place.address()));
    const u32 distance = distance_from_middle(place.address());
    if (distance >= seen.distance || distance >= IN_THE_MIDDLE) return false;
    shots::copy_place(PLACE_IN_SIGHT, place.address());
    position::half_6.set(PLACE_IN_SIGHT, (u16)HIGH_UP);
    return true;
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

// ENG 8006DBBC (view, kinds, -> a place): -> the thing of these kinds nearest to the middle of the picture, of those near the
// place, 0 none there. When there is none at all but the place of a zone is in the middle, that is noted
u32 thing_in_sight(CPU* c) {
    const u32 the_view = c->r[4], kinds = c->r[5], near_place = c->r[6];
    if (!the_view) return 0;
    shots::call_game(c, ROUTINE_SET_CAMERA, view::camera(the_view));
    load_matrix();
    const Seen seen = nearest_to_middle(kinds, vector_at(near_place), distance_from_middle);
    if (!seen.what.thing) return sees_zone(c, near_place, seen), 0;
    return seen.distance < IN_THE_MIDDLE ? seen.what.thing : 0;
}

}  // namespace physics
