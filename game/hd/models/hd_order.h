// hd_order.h - what is before what of a Buddy and the things it has. The port's drawings of a body, of hands and of what they hold
// are few and whole, and they go into one another: a fist is wider than the grip in it. So which comes first is worked out from their
// shapes, and a weapon that is both before a body or a hand and behind it is drawn in pieces.
#pragma once
#include "game/hd/buddies/hd_buddy.h"
#include "game/hd/ground/hd_world.h"
#include <array>
#include <vector>

namespace hd_order {

struct Thing {
    const HdBuddy* round = nullptr;            // a body, a hand or a boot, with its place filled in; null: a model,
    int model = -1;                            // one of the port's (hd_arm_of), and what of it (turn), seen so:
    HdPacket::Turn turn = HdPacket::WHOLE;
    double m[3][3] = {}, at[3] = {};
    float ox = 0, oy = 0, h = 0, wide = 1;
};
using Cut = std::vector<std::array<float, 3>>; // the piece where a * x + b * y + c >= 0 on the screen, for each
struct Piece { size_t of; Cut cut; };          // which of the things; no cut: all of it

// The pieces in the order to draw them, as near to that of the things as it can be. What has no place in it is left out: a part
// that is not seen, or one too many
std::vector<Piece> of(const std::vector<Thing>& things);
void cut(HdShown& shown, const Cut& lines);    // leaves of it what is within them

}
