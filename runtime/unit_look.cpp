// unit_look.cpp - the rewrite's units family: a player looks about, the pad turning the view instead of the unit.
#include "game_records.h"
#include "units.h"

namespace {

const u32 ROUTINE_TURN_VIEW = ra(0x800A29B8u);       // (a camera, the pad's two directions, how far it can look)
const u32 ROUTINE_THINK = ra(0x800CCACCu);           // (a mind, -> what its unit is told to do)
const u32 ROUTINE_READ_PAD = ra(0x8009FDC8u);        // (a view, -> where to): the pad of its player, as what its unit is told to do
const u32 STANDS_STILL_TO_LOOK = ra(0x8004CF44u);    // not 0: the battle waits while its only player looks about
const u32 BATTLE_WAITS = ra(0x800C0460u);            // 1: it does now
const u32 SETUP = ra(0x8004B394u);                   // how the match was set up (setup)

constexpr u32 ORDERS = 576;                          // where in a unit what it is told to do begins

void next_view(u32 its_camera) { camera::angle.set(its_camera, (camera::angle(its_camera) + 1) % camera::VIEWS); }

void turn_view(CPU* c, u32 buddy, u32 its_camera) {
    c->r[6] = (u32)(s32)unit::walk_z(buddy);
    c->r[7] = unit_type::look_distance(unit::type(buddy));
    call_game(c, ROUTINE_TURN_VIEW, its_camera, (u32)(s32)unit::walk_x(buddy));
    unit::walk_z.set(buddy, 0);
    unit::walk_x.set(buddy, 0);
    if (mem_read32(STANDS_STILL_TO_LOOK) && setup::screens(SETUP) == setup::ONE_VIEW) mem_write32(BATTLE_WAITS, 1);
}

void turn_view_back(u32 its_camera) {
    camera::flags.set(its_camera, camera::flags(its_camera) & ~camera::LOOKS_ABOUT);
    mem_write32(BATTLE_WAITS, 0);
}

}  // namespace

// ---------------------------------------------------------------- the routines
// ENG 80054F40 (unit, its camera, buttons just pressed, buttons held): one step of looking about, or of not doing it
bool unit_look_about(CPU* c) {
    const u32 buddy = c->r[4], its_camera = c->r[5], pressed = c->r[6], held = c->r[7];
    if (pressed & unit::NEXT_VIEW) next_view(its_camera);
    const u32 state = unit::state_flags(buddy);
    if (state & (unit::JUST_BORN | unit::GONE)) return true;
    if (!(pressed & unit::LOOK_ABOUT) && !(state & unit::LOOKS_ABOUT)) return true;
    unit::state_flags.set(buddy, state | unit::LOOKS_ABOUT);
    turn_view(c, buddy, its_camera);
    if (held & unit::LOOK_ABOUT) return true;
    unit::state_flags.set(buddy, unit::state_flags(buddy) & ~unit::LOOKS_ABOUT);
    turn_view_back(its_camera);
    return true;
}

// ENG 800548AC (unit): the same while the battle waits. This is all a unit does then, and only a player's does it
bool unit_look_while_waiting(CPU* c) {
    const u32 buddy = c->r[4];
    if (unit::control(buddy) != unit::BY_PLAYER || !unit::view(buddy)) return true;
    if (!(unit::state_flags(buddy) & unit::HELPLESS)) call_game(c, ROUTINE_THINK, buddy + unit::MIND, buddy + ORDERS);
    unit::buttons_pressed.set(buddy, (u16)~unit::buttons_held(buddy));   // those not held before, and below held now
    call_game(c, ROUTINE_READ_PAD, unit::view(buddy), buddy + ORDERS);
    const u16 held = unit::buttons_held(buddy), pressed = unit::buttons_pressed(buddy) & held;
    unit::buttons_pressed.set(buddy, pressed);
    const u32 its_camera = view::camera(unit::view(buddy));
    if (!its_camera) return true;
    if (pressed & unit::NEXT_VIEW) next_view(its_camera);
    if (held & unit::LOOK_ABOUT && !(unit::state_flags(buddy) & unit::GONE)) turn_view(c, buddy, its_camera);
    else turn_view_back(its_camera);
    return true;
}
