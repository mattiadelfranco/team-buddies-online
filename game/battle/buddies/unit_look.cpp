// unit_look.cpp - a player looks about, the pad turning the view instead of the unit.
#include "game/battle/memory/game_records.h"
#include "game/battle/ai/minds.h"
#include "game/battle/camera/view_camera.h"
#include "units.h"

namespace {

const u32 STANDS_STILL_TO_LOOK = ra(0x8004CF44u);    // not 0: the battle waits while its only player looks about
const u32 BATTLE_WAITS = ra(0x800C0460u);            // 1: it does now
const u32 SETUP = ra(0x8004B394u);                   // how the match was set up (setup)

constexpr u32 ORDERS = 576;                          // where in a unit what it is told to do begins

void next_view(u32 its_camera) { camera::angle.set(its_camera, (camera::angle(its_camera) + 1) % camera::VIEWS); }

void turn_view(u32 buddy, u32 its_camera) {
    view_ours::look_about(its_camera, unit::walk_x(buddy), unit::walk_z(buddy), unit_type::look_distance(unit::type(buddy)));
    unit::walk_z.set(buddy, 0);
    unit::walk_x.set(buddy, 0);
    if (mem_read32(STANDS_STILL_TO_LOOK) && setup::screens(SETUP) == setup::ONE_VIEW) mem_write32(BATTLE_WAITS, 1);
}

void turn_view_back(u32 its_camera) {
    camera::flags.set(its_camera, camera::flags(its_camera) & ~camera::LOOKS_ABOUT);
    mem_write32(BATTLE_WAITS, 0);
}

}  // namespace

// One step of looking about, or of not doing it. pressed, held: buttons, those just pressed and all that are down
void unit_look_about(u32 buddy, u32 its_camera, u32 pressed, u32 held) {
    if (pressed & unit::NEXT_VIEW) next_view(its_camera);
    const u32 state = unit::state_flags(buddy);
    if (state & (unit::JUST_BORN | unit::GONE)) return;
    if (!(pressed & unit::LOOK_ABOUT) && !(state & unit::LOOKS_ABOUT)) return;
    unit::state_flags.set(buddy, state | unit::LOOKS_ABOUT);
    turn_view(buddy, its_camera);
    if (held & unit::LOOK_ABOUT) return;
    unit::state_flags.set(buddy, unit::state_flags(buddy) & ~unit::LOOKS_ABOUT);
    turn_view_back(its_camera);
}

// The same while the battle waits. This is all a unit does then, and only a player's does it
void unit_look_while_waiting(CPU* c, u32 buddy) {
    if (unit::control(buddy) != unit::BY_PLAYER || !unit::view(buddy)) return;
    if (!(unit::state_flags(buddy) & unit::HELPLESS)) ai::think(c, buddy + unit::MIND);
    unit::buttons_pressed.set(buddy, (u16)~unit::buttons_held(buddy));   // those not held before, and below held now
    view_ours::read_controller(c, unit::view(buddy), buddy + ORDERS);
    const u16 held = unit::buttons_held(buddy), pressed = unit::buttons_pressed(buddy) & held;
    unit::buttons_pressed.set(buddy, pressed);
    const u32 its_camera = view::camera(unit::view(buddy));
    if (!its_camera) return;
    if (pressed & unit::NEXT_VIEW) next_view(its_camera);
    if (held & unit::LOOK_ABOUT && !(unit::state_flags(buddy) & unit::GONE)) turn_view(buddy, its_camera);
    else turn_view_back(its_camera);
}

// ---------------------------------------------------------------- as the game called them, with their arguments in the registers (game/tests)
void unit_look_about(CPU* c) { unit_look_about(c->r[4], c->r[5], c->r[6], c->r[7]); }   // ENG 80054F40
void unit_look_while_waiting(CPU* c) { unit_look_while_waiting(c, c->r[4]); }   // ENG 800548AC
