// battle_mouse.cpp - what the mouse does in a battle besides the pad buttons it is bound to.
//
// A double click of the lock-on button (R1's, the right one) breaks the crate the player's buddy faces: the second press
// is Circle too, as the crate's own key is. Not the fire button's: its first click lifts the crate at once, and a crate in
// the hands does not break. The first click only holds the buddy's facing while it is down, so it does no harm and the
// double click adds no wait to anything. Circle does other things too (a taunt; out of a vehicle), so it is pressed only
// when the buddy is on foot with empty hands and the game has a crate in his reach. All of it is this machine's own pad
// input, before netplay_sync: online the game gets it as any other press.
#include "platform_common.h"
#include "keys.h"
#include "rec.h"
#include "region.h"
#include "settings.h"
#include <cmath>

namespace {

const u32 BATTLE_STATE = ra(0x800BDF8Cu); // 1: running
// a unit: +18 facing (0 along +z, 1024 along +x, 4096 a turn), +80 flags, +108 / +112 its place, +572 what it carries,
// +792 team, +808 the vehicle it is in
const u32 UNIT_FACING = 18, UNIT_FLAGS = 80, UNIT_CARRIES = 572, UNIT_TEAM = 792, UNIT_VEHICLE = 808;
// the crates, 45 of 240 bytes (GAME 800E2E1C): +80 flags, +108 / +112 place, +184 state, +192 kind (21 a crate, 0 a free
// place), +196 the stacking pad it is on (FACEFACE: none), +232 what holds it. The pads: 328 bytes each; team +216 its own
const u32 CRATES = ra(0x80113BC0u), PADS = ra(0x801166A0u), NO_PAD = 0xFACEFACEu;
const int DOUBLE_CLICK_FRAMES = 20, PRESS_FRAMES = 4; // from press to press (a third of a second); how long Circle is held

int s_since = DOUBLE_CLICK_FRAMES + 1, s_press; // frames since the button's last press; Circle's frames left
bool s_prev;

// would Circle break a crate now? The game's own test (ENG 8005ED54, 80057F64), read only: a call of the game's from one
// machine alone could put it out of step with the others
bool crate_in_reach() {
    const u32 u = unit_of_player(netplay_active() ? netplay_local_slot() : 0);
    if (!u || mem_read32(u + UNIT_VEHICLE) || mem_read32(u + UNIT_CARRIES) || (mem_read32(u + UNIT_FLAGS) & 5)) return false;
    const double a = (s16)mem_read16(u + UNIT_FACING) * (3.14159265358979 / 2048), sx = std::sin(a), sz = std::cos(a);
    const double x = (s16)mem_read16(u + 108) - 128 * sx, z = (s16)mem_read16(u + 112) - 128 * sz; // from a step behind
    const u32 team = mem_read32(u + UNIT_TEAM), own_pad = team ? mem_read32(team + 216) : 0;
    for (u32 c = CRATES; c < CRATES + 45 * 240; c += 240) {
        if (!mem_read16(c + 192) || mem_read32(c + 232) || (mem_read32(c + 80) & 0x1004) || (mem_read32(c + 184) & 0x108)) continue;
        const u32 pad = mem_read32(c + 196);
        if (pad != NO_PAD && PADS + 328 * pad != own_pad) continue; // on another team's pad
        const double dx = (s16)mem_read16(c + 108) - x, dz = (s16)mem_read16(c + 112) - z;
        const double ahead = dx * sx + dz * sz, aside = std::fabs(dx * sz - dz * sx);
        if (dx * dx + dz * dz <= 640 * 640 && ahead > 0 && aside <= ahead * 5.2) return true; // 79 degrees either side
    }
    return false;
}

} // namespace

void battle_mouse_input() {
    const bool battle = mem_read32(BATTLE_STATE) == 1 && rec_loaded_overlays().find("GAME") != std::string::npos &&
                        !netplay_warping() && !online_pause_open();
    const bool held = battle && plat_focused() && bind_mouse_held(BA_R1), pressed = held && !s_prev;
    s_prev = held;
    if (s_since <= DOUBLE_CLICK_FRAMES) s_since++;
    if (!battle) s_press = 0;
    if (pressed) {
        const bool twice = s_since <= DOUBLE_CLICK_FRAMES;
        s_since = twice ? DOUBLE_CLICK_FRAMES + 1 : 0; // a third click begins a new pair
        if (twice && crate_in_reach()) s_press = PRESS_FRAMES;
    }
    if (s_press > 0) {
        s_press--;
        g_pads[0].buttons |= PAD_CIRCLE;
    }
}
