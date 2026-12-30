// scene_buddies_drawn.cpp - draws the Buddies of a view (scene_buddies.h): their own parts as hd_buddy.h has them, what they hold
// and wear as the port draws such things, the shadows under them and the lights round them.
#include "game/hd/buddies/buddy_pose.h"
#include "game/battle/memory/game_records.h"
#include "game/hd/ground/hd_world.h"
#include "game/platform/platform_common.h"
#include "scene_buddies.h"
#include "scene_face_look.h"
#include "scene_mesh_look.h"
#include "scene_model_drawing.h"
#include "scene_shadow.h"
#include "scene_unit_lights.h"
#include <algorithm>
#include <iterator>

namespace scene {
namespace {

// One that sneaks is half seen through a little before nobody else sees it any more
bool is_half_seen(u32 buddy) {
    constexpr u16 SOON_INVISIBLE = 118;
    return unit::effect_flags(buddy) & unit::OUT_OF_SIGHT || unit::unseen_steps(buddy) >= SOON_INVISIBLE;
}

HdBuddy::Part own_part_of(const BuddyPiece& piece) {
    return piece.of == BuddyPiece::ITS_OWN ? hd_buddy_part_of(mesh_part::shape(mesh_part::of(piece.its_mesh, piece.number))) : HdBuddy::NONE;
}

// Where a part is when an animation of the player's pack may move it
Place posed(const HdBuddy& look, const Place& place) {
    constexpr u32 AXES = 3, MOVE = 3;
    double turn[AXES][AXES], at[AXES];
    for (u32 row = 0; row < AXES; row++) {
        std::copy(place.m[row], place.m[row] + AXES, turn[row]);
        at[row] = place.m[row][MOVE];
    }
    buddy_pose(look, turn, at);
    Place moved;
    for (u32 row = 0; row < AXES; row++) {
        std::copy(turn[row], turn[row] + AXES, moved.m[row]);
        moved.m[row][MOVE] = at[row];
    }
    return moved;
}

Tint tint_of(const PlacedPart& part) {
    Tint tint;
    tint.is_white = part.look.is_hit;
    return tint;
}

// All of a Buddy but its shadow and its lights
class OneBuddy {
public:
    // viewer: -> the one whose view it is drawn in, where a Buddy an order of the pointer's goes to is pointed out (order_pointer.cpp)
    OneBuddy(u32 viewer, u32 buddy) : buddy_(buddy), look_(hd_buddy_of(buddy)) { look_.pointed = order_pointer_marks(viewer, buddy); }

    void add_to(const std::vector<BuddyPiece>& pieces, Drawing& drawing) {
        for (const BuddyPiece& piece : pieces)
            if (own_part_of(piece) == HdBuddy::BODY) note_body(piece.place);
        for (const BuddyPiece& piece : pieces) add(piece, drawing);
        drawing.buddy(std::move(drawn_));
    }
    void add_body_to(const PlacedPart& body, Drawing& drawing) {
        note_body(body.place);
        add_own(HdBuddy::BODY, body, false);
        drawing.buddy(std::move(drawn_));
    }
private:
    // Before the other parts: the hands lean with it, and a pack's feet need its pose
    void note_body(const Place& place) {
        look_.part = HdBuddy::BODY;
        drawn_.body = posed(look_, place);
    }
    void add_own(HdBuddy::Part part, const PlacedPart& placed, bool flashes) {
        look_.part = part;
        hd_buddy_lit(look_, placed.look.plain_colour, flashes);
        drawn_.parts.push_back({part == HdBuddy::BODY ? *drawn_.body : posed(look_, placed.place), look_});
    }
    void add(const BuddyPiece& piece, Drawing& drawing) {
        constexpr u32 PARTS_OF_A_MODEL = 32;     // at most, so that no two pieces have one number
        const HdBuddy::Part part = look_.unit ? own_part_of(piece) : HdBuddy::NONE;
        if (part == HdBuddy::HIDDEN) return;     // another part's drawing has it in it
        Dress dress;                             // its body flashes, a Buddy's own or another's such as a ghost's
        if (piece.of == BuddyPiece::ITS_OWN && piece.number == BODY_BONE) dress.flash = unit::flashes(buddy_);
        const PlacedPart placed = placed_part({buddy_, piece.of * PARTS_OF_A_MODEL + piece.number}, piece.its_mesh, piece.number, piece.place, dress);
        if (part != HdBuddy::NONE) return add_own(part, placed, dress.flash != 0);
        const PortModel model = port_model_of(placed, NO_WEAPON);
        if (model.number != PortModel::NONE) drawn_.things.push_back({placed.who, placed.place, model.number, tint_of(placed)});
        else add_mesh(drawing, placed, {});
    }

    u32 buddy_;
    HdBuddy look_;
    Buddy drawn_;
};

void add_buddy(const Scene& scene, u32 buddy, const std::vector<BuddyPiece>& pieces, Drawing& drawing) {
    if (!is_half_seen(buddy)) return OneBuddy(scene.unit, buddy).add_to(pieces, drawing);
    Drawing whole(scene.camera);
    OneBuddy(scene.unit, buddy).add_to(pieces, whole);
    drawing.half_seen({(float)unit::x(buddy), (float)unit::y(buddy), (float)unit::z(buddy)}, std::move(whole));
}

} // namespace

void add_buddies(const Scene& scene, Drawing& drawing) {
    constexpr u32 ITS_SHADOW = 900;                // a number that none of its parts has
    const effect_shapes::Watcher watcher(scene.camera);
    for (const Thing& thing : scene.things) {
        if (thing.kind != KIND_UNIT || !is_buddy(thing.at)) continue;
        const shots::Vector at = shots::vector_at(thing.at + thing::POSITION);
        const Who shadow = {thing.at, ITS_SHADOW};
        if (thing.is_only_shadow) {
            add_shadow(shadow, at, WIDTH_OF_UNSEEN_UNIT, watcher, drawing, Shade::FAINT);
            continue;
        }
        if (const float width = shadow_of_buddy(thing.at); width > 0) add_shadow(shadow, at, width, watcher, drawing);
        const std::vector<BuddyPiece> pieces = pieces_of_buddy(thing.at);
        add_buddy(scene, thing.at, pieces, drawing);
        add_lights_of_buddy(thing.at, pieces, watcher, drawing);
    }
}

void add_body_of(const Scene& scene, u32 buddy, const PlacedPart& body, Drawing& drawing) {
    OneBuddy(scene.unit, buddy).add_body_to(body, drawing);
    add_lights_of_body(buddy, body.place, effect_shapes::Watcher(scene.camera), drawing);
}

} // namespace scene
