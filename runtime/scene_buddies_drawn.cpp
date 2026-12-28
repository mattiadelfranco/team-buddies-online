// scene_buddies_drawn.cpp - draws the Buddies of a view (scene_buddies.h): their own parts as hd_buddy.h has them, what they hold
// and wear as the port draws such things, and the shadows under them.
#include "buddy_pose.h"
#include "game_records.h"
#include "hd_world.h"
#include "region.h"
#include "scene_buddies.h"
#include "scene_port_model.h"
#include "scene_shadow.h"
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
    return piece.of == BuddyPiece::ITS_OWN ? hd_buddy_part_of(hd_mesh_hash(mesh_part::polygons(piece.part))) : HdBuddy::NONE;
}

// The light on a part of it. Only its body flashes, all of it in one colour
void light_part(HdBuddy& look, u32 buddy, u32 part) {
    const u32 COLOURS_OF_FLASHES = ra(0x800BCB74u);   // one for each thing::flash but 0, as mesh_part::plain_colour
    constexpr u32 ITS_COLOURS = 0xFFFFFF;
    const u32 flash = look.part == HdBuddy::BODY ? unit::flashes(buddy) : 0;
    const u32 light = flash ? mem_read32(COLOURS_OF_FLASHES + (flash - 1) * 4) : mesh_part::plain_colour(part);
    hd_buddy_lit(look, light & ITS_COLOURS, flash != 0);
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

// All of a Buddy but its shadow
class OneBuddy {
public:
    OneBuddy(Drawing& drawing, u32 buddy) : drawing_(drawing), buddy_(buddy), look_(hd_buddy_of(buddy)), pieces_(pieces_of_buddy(buddy)) {}

    void draw() {
        const auto body = std::find_if(pieces_.begin(), pieces_.end(), [](const BuddyPiece& piece) { return own_part_of(piece) == HdBuddy::BODY; });
        if (body != pieces_.end()) {             // before the others: the hands lean with it, and a pack's feet need its pose
            look_.part = HdBuddy::BODY;
            body_ = posed(look_, body->place);
        }
        for (const BuddyPiece& piece : pieces_) add(piece);
    }
private:
    void add(const BuddyPiece& piece) {
        constexpr u32 PARTS_OF_A_MODEL = 32;     // at most, so that no two pieces have one number
        const HdBuddy::Part part = look_.unit ? own_part_of(piece) : HdBuddy::NONE;
        if (part == HdBuddy::HIDDEN) return;     // another part's drawing has it in it
        if (part == HdBuddy::NONE) {
            // What the port has no drawing of is not drawn yet
            add_port_model(drawing_, {buddy_, piece.of * PARTS_OF_A_MODEL + piece.number}, piece.part, piece.place, buddy_);
            return;
        }
        look_.part = part;
        light_part(look_, buddy_, piece.part);
        drawing_.buddy_part(part == HdBuddy::BODY ? *body_ : posed(look_, piece.place), body_, look_);
    }

    Drawing& drawing_;
    u32 buddy_;
    HdBuddy look_;
    std::vector<BuddyPiece> pieces_;
    std::optional<Place> body_;
};

void add_buddy(const Scene& scene, u32 buddy, Drawing& drawing) {
    if (!is_half_seen(buddy)) return OneBuddy(drawing, buddy).draw();
    Drawing whole(scene.camera);
    OneBuddy(whole, buddy).draw();
    drawing.half_seen({(float)unit::x(buddy), (float)unit::y(buddy), (float)unit::z(buddy)}, std::move(whole));
}

} // namespace

void add_buddies(const Scene& scene, Drawing& drawing) {
    constexpr float WIDTH_OF_UNSEEN = 250;
    for (const Thing& thing : scene.things) {
        if (thing.kind != KIND_UNIT || !is_buddy(thing.at)) continue;
        const shots::Vector at = shots::vector_at(thing.at + thing::POSITION);
        if (thing.is_only_shadow) {
            add_shadow(drawing, {thing.at}, at, WIDTH_OF_UNSEEN, Shade::FAINT);
            continue;
        }
        add_shadow(drawing, {thing.at}, at, shadow_of_buddy(thing.at));
        add_buddy(scene, thing.at, drawing);
    }
}

} // namespace scene
