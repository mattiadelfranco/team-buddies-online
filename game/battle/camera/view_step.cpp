// view_step.cpp - the rewrite, family OURS_VIEW: a view goes on by one picture.
#include "game/battle/teams/teams.h"
#include "game/battle/buddies/units.h"
#include "view_camera.h"
#include "view_frame.h"

namespace view_ours {
namespace {

// A unit in a vehicle goes where that goes
bool comes_down(u32 followed) {
    const u32 vehicle = unit::vehicle(followed);
    return unit::body_flags(vehicle ? vehicle : followed) & unit::COMES_DOWN;
}

bool is_paused() {
    const u32 MATCH_STATE = ra(0x800C0480u);
    constexpr u32 PAUSED = 2;
    return mem_read32(MATCH_STATE) == PAUSED;
}

} // namespace

// A unit that plays has its pad read in its own step (ENG 80055600), and the pad's motors run then. Here they do when no
// unit sees to it: the view follows none, or the battle is paused.
void go_on(CPU* c, u32 part_of_screen, u32 its_camera, u32 view, Picture picture) {
    const u32 followed = view::unit(view), mode = camera::mode(its_camera);
    if (mode == camera::FROM_AFAR || mode == camera::AT_THE_GROUND) {
        if (followed) set_mode(its_camera, comes_down(followed) ? camera::AT_THE_GROUND : camera::FROM_AFAR);
        else run_motors(view);
    }
    if (followed && is_paused() && unit::control(followed) == unit::BY_PLAYER) run_motors(view);
    move_camera(c, its_camera, followed, picture);
    make_ready(c, part_of_screen);
}

// ---------------------------------------------------------------- still called by their addresses (recomp/view.inc)
void step_view(CPU* c) { go_on(c, c->r[4], c->r[5], c->r[6], IS_DRAWN); }      // ENG 800A5898

} // namespace view_ours
